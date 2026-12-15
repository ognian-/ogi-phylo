#include "topology_certify_widen.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen {
namespace {

constexpr size_t max_width = 16;
constexpr double epsilon = 1e-6;

uint64_t mix(uint64_t a) noexcept {
  a = (a ^ (a >> 30)) * 0xbf58476d1ce4e5b9ull;
  a = (a ^ (a >> 27)) * 0x94d049bb133111ebull;
  return a ^ (a >> 31);
}

// Hashes only choose a bucket. Both projections and observed tuples use
// full equality before collapsing a duplicate.
struct group {
  size_t count{}, blocks[max_width]{};
  bool has(size_t id) const noexcept {
    for (size_t j = 0; j < count; ++j)
      if (blocks[j] == id) return true;
    return false;
  }
  bool add(size_t id, size_t width) noexcept {
    if (has(id)) return true;
    if (count == width) return false;
    size_t i = count++;
    while (i && blocks[i - 1] > id) {
      blocks[i] = blocks[i - 1];
      --i;
    }
    blocks[i] = id;
    return true;
  }
  bool same(const group& other) const noexcept {
    if (count != other.count) return false;
    for (size_t i = 0; i < count; ++i)
      if (blocks[i] != other.blocks[i]) return false;
    return true;
  }
  uint64_t hash() const noexcept {
    uint64_t h = count;
    for (size_t i = 0; i < count; ++i) h = mix(h + blocks[i] + 1);
    return h;
  }
};

struct block_info {
  size_t first{}, projection{SIZE_MAX};
  uint64_t degree{};
};
struct variable {
  hybrid_label label{};
  double price{};
  size_t pivot{}, count{}, seen{};
  bool selected{};
};
struct circuit {
  size_t first{}, count{};
  double price{};
  bool removed{};
};

bool charge(void* raw, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(raw)->take();
}

struct separator {
  topology_bound_input input;
  const topology_structure_bank& bank;
  const double* prices;
  widen_limits cap;
  memory_budget& memory;
  topology_bound_meter& work;
  widen_batch& out;
  error& err;
  size_t tips{};
  buffer<block_info> blocks{memory, true};
  buffer<uint64_t> priority{memory, true}, projection{memory, true}, order{memory, true};
  buffer<size_t> tips_to_label{memory, true}, representatives{memory, true}, table{memory, true};
  buffer<group> groups{memory, true};
  buffer<size_t> visited{memory, true};
  buffer<variable> vars{memory, true};
  buffer<size_t> tuples{memory, true}, labels{memory, true};
  buffer<double> cost{memory, true};
  buffer<uint64_t> matrix{memory, true};
  buffer<circuit> deps{memory, true};
  size_t lanes{};

  bool prepare(size_t columns) noexcept {
    if (!input.columns || !input.sites || input.leaves >= (SIZE_MAX - 1) / 2 || !bank.available)
      return fail(err, errc::malformed, 0, "invalid widening premise");
    tips = size_t(input.leaves) + 1;
    const auto n = bank.blocks.size();
    if (!work.take(n) || !blocks.resize(n, err) || !work.take(n) || !priority.resize(n, err)) return false;
    size_t distinct{};
    for (size_t i = 0; i < n; ++i) {
      if (!work.take()) return false;
      const auto& b = bank.blocks[i];
      if (!b.block.count || b.block.count > topology_projected_block::capacity || !b.distinct ||
          b.distinct > tips || b.distinct > SIZE_MAX - distinct)
        return fail(err, errc::malformed, i, "invalid widening block");
      blocks[i].first = distinct;
      distinct += size_t(b.distinct);
      priority[i] = i;
    }
    if (prices && (columns < input.sites || columns - input.sites < distinct))
      return fail(err, errc::malformed, columns, "short widening price vector");
    if (!work.take(distinct) || !representatives.resize(distinct, err)) return false;
    for (const auto& pair : bank.ranks) {
      if (!work.take()) return false;
      if (pair.left >= n || pair.right >= n || pair.left == pair.right)
        return fail(err, errc::malformed, pair.left, "invalid widening rank");
      auto& a = blocks[pair.left].degree;
      auto& b = blocks[pair.right].degree;
      if (!checked_add(a, pair.rank, a) || !checked_add(b, pair.rank, b))
        return fail(err, errc::overflow, pair.left, "widening degree overflow");
    }
    const auto compare = [](void* raw, uint64_t i, uint64_t j, int& cmp) noexcept {
      auto& s = *static_cast<separator*>(raw);
      if (!s.work.take()) return false;
      const auto a = s.blocks[i].degree, b = s.blocks[j].degree;
      const auto x = s.bank.blocks[i].distinct, y = s.bank.blocks[j].distinct;
      if (a != b)
        cmp = a > b ? -1 : 1;
      else if (x != y)
        cmp = x > y ? -1 : 1;
      else
        cmp = i < j ? -1 : i != j;
      return true;
    };
    return n < 2 || ogi::controlled_fallible_sort_u64(priority.data(), n, compare, this, {&work, charge});
  }

  // First named occurrence, then UA, exactly as in build_hybrid_rows.
  bool project(size_t id) noexcept {
    auto& block = blocks[id];
    if (block.projection != SIZE_MAX) return true;
    const auto& row = bank.blocks[id];
    const auto slots = size_t(row.distinct) * 2 + 1;
    projection.clear();
    table.clear();
    if (!work.take(tips) || !projection.resize(tips, err) || !work.take(slots) || !table.resize(slots, err))
      return false;
    for (size_t k = 0; k < row.block.count; ++k) {
      if (!work.take()) return false;
      const auto site = row.block.sites[k];
      if (!site || site > input.sites) return fail(err, errc::malformed, site, "foreign widening site");
      const auto& col = input.columns[site - 1];
      const auto valid = [](unsigned m) noexcept { return m && m <= 8 && !(m & (m - 1)); };
      if (!valid(col.reference_mask) || (col.size && !col.deviations))
        return fail(err, errc::malformed, site, "invalid widening column");
      const auto ref = __builtin_ctz(unsigned(col.reference_mask));
      for (size_t j = 0; j < col.size; ++j) {
        if (!work.take()) return false;
        const auto [tip, mask] = col.deviations[j];
        if (!valid(mask) || tip >= input.leaves || (j && tip <= col.deviations[j - 1].leaf))
          return fail(err, errc::malformed, tip, "invalid widening observation");
        projection[tip] |= uint64_t(ref ^ __builtin_ctz(unsigned(mask))) << (2 * k);
      }
    }
    size_t count{};
    block.projection = tips_to_label.size();
    for (size_t t = 0; t < tips; ++t) {
      if (!work.take()) return false;
      size_t p = mix(projection[t]) % slots;
      while (table[p] && projection[table[p] - 1] != projection[t]) {
        if (!work.take()) return false;
        if (++p == slots) p = 0;
      }
      size_t label{};
      if (table[p])
        label = tips_to_label[block.projection + table[p] - 1];
      else {
        if (count >= row.distinct) return fail(err, errc::malformed, id, "extra widening genotype");
        table[p] = t + 1;
        label = count++;
        representatives[block.first + label] = t;
      }
      if (!tips_to_label.push(label, err)) return false;
    }
    return count == row.distinct || fail(err, errc::malformed, id, "missing widening genotype");
  }

  // Deduplicate *before* sorting and elimination. This makes the comparison
  // sort scale with observed tuples rather than with all of the named tips.
  bool observations(const group& g) noexcept {
    lanes = g.count;
    vars.clear();
    size_t offsets[max_width]{}, starts[max_width]{};
    for (size_t k = 0; k < lanes; ++k) {
      const auto id = g.blocks[k];
      if (!project(id)) return false;
      const auto& b = blocks[id];
      offsets[k] = b.projection;
      starts[k] = vars.size();
      for (size_t j = 0; j < bank.blocks[id].distinct; ++j) {
        if (!work.take()) return false;
        double v = prices ? prices[input.sites + b.first + j] : 0;
        if (!__builtin_isfinite(v)) return fail(err, errc::malformed, id, "nonfinite widening price");
        if (v < 0) v = 0;
        if (v > double(tips)) v = double(tips);
        if (!vars.push({{id, representatives[b.first + j]}, v}, err)) return false;
      }
    }
    size_t cells{};
    if (!checked_mul(tips, lanes, cells)) return fail(err, errc::overflow, 0, "widening tuple overflow");
    table.clear();
    order.clear();
    const auto slots = 2 * tips + 1;
    if (!work.take(slots) || !table.resize(slots, err) || !work.take(cells) || !tuples.resize(cells, err) ||
        !work.take(tips) || !cost.resize(tips, err))
      return false;
    for (size_t t = 0; t < tips; ++t) {
      uint64_t hash{};
      double price{};
      auto* key = tuples.data() + lanes * t;
      for (size_t k = 0; k < lanes; ++k) {
        const auto j = starts[k] + tips_to_label[offsets[k] + t];
        key[k] = j;
        hash = mix(hash + j + 1);
        price += vars[j].price;
      }
      size_t p = hash % slots;
      while (table[p]) {
        if (!work.take(lanes)) return false;
        const auto* other = tuples.data() + lanes * (table[p] - 1);
        size_t k{};
        while (k < lanes && key[k] == other[k]) ++k;
        if (k == lanes) break;
        if (++p == slots) p = 0;
      }
      if (!table[p]) {
        table[p] = t + 1;
        cost[t] = price;
        if (!order.push(t, err)) return false;
      }
    }
    const auto compare = [](void* raw, uint64_t a, uint64_t b, int& cmp) noexcept {
      auto& s = *static_cast<separator*>(raw);
      if (!s.work.take()) return false;
      if (s.cost[a] != s.cost[b]) {
        cmp = s.cost[a] < s.cost[b] ? -1 : 1;
        return true;
      }
      for (size_t j = 0; j < s.lanes; ++j) {
        if (!s.work.take()) return false;
        const auto x = s.tuples[a * s.lanes + j], y = s.tuples[b * s.lanes + j];
        if (x != y) {
          cmp = x < y ? -1 : 1;
          return true;
        }
      }
      cmp = 0;
      return true;
    };
    return order.size() < 4 ||
           ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, this, {&work, charge});
  }

  // Right-hand unit vectors retain the actual columns in each fundamental
  // circuit. Each circuit has a fresh dependent column. Any subfamily is
  // independent even after restricting to the union of its observed labels.
  bool eliminate() noexcept {
    const auto n = order.size();
    const auto left = (vars.size() - 1) / 64 + 1, right = (n - 1) / 64 + 1;
    const auto stride = left + right;
    size_t cells{};
    if (!checked_mul(n, stride, cells)) return fail(err, errc::overflow, 0, "widening basis overflow");
    matrix.clear();
    deps.clear();
    labels.clear();
    if (!work.take(cells) || !matrix.resize(cells, err)) return false;
    for (size_t i = 0; i < n; ++i) {
      if (!work.take(lanes)) return false;
      auto* row = matrix.data() + i * stride;
      for (size_t k = 0; k < lanes; ++k) {
        const auto j = tuples[order[i] * lanes + k];
        row[j / 64] |= uint64_t{1} << (j % 64);
      }
      row[left + i / 64] = uint64_t{1} << (i % 64);
      size_t w = left;
      while (w) {
        if (!work.take()) return false;
        if (!row[w - 1]) {
          --w;
          continue;
        }
        auto& piv = vars[64 * (w - 1) + 63 - unsigned(__builtin_clzll(row[w - 1]))].pivot;
        if (!piv) {
          piv = i + 1;
          break;
        }
        const auto* base = matrix.data() + (piv - 1) * stride;
        const auto used = i / 64 + 1;
        if (!work.take(w + used)) return false;
        for (size_t j = 0; j < w; ++j) row[j] ^= base[j];
        for (size_t j = 0; j < used; ++j) row[left + j] ^= base[left + j];
      }
      if (w) continue;
      ++out.circuits;
      circuit c{labels.size()};
      if (!work.take(i / 64 + 1)) return false;
      for (size_t j = 0; j <= i / 64; ++j) {
        for (auto bits = row[left + j]; bits; bits &= bits - 1) {
          if (!work.take(lanes)) return false;
          const auto t = order[64 * j + unsigned(__builtin_ctzll(bits))];
          for (size_t k = 0; k < lanes; ++k) {
            const auto idx = tuples[t * lanes + k];
            auto& v = vars[idx];
            if (v.seen == i + 1) continue;
            v.seen = i + 1;
            ++v.count;
            ++c.count;
            c.price += v.price;
            if (!labels.push(idx, err)) return false;
          }
        }
      }
      if (!deps.push(c, err)) return false;
    }
    return true;
  }

  // Prices only decide which offers to send onward. Every accepted proposal
  // is reconstructed on the full induced tuple support by the proof layer.
  bool emit(size_t debit, const circuit* one = nullptr) noexcept {
    if (one && one->price >= 1 - epsilon) return true;
    double sum{};
    if (one) {
      if (!work.take(one->count)) return false;
      for (size_t j = 0; j < one->count; ++j) vars[labels[one->first + j]].selected = true;
    } else {
      if (!work.take(vars.size())) return false;
      for (auto& v : vars) {
        v.selected = v.count != 0;
        if (v.selected) sum += v.price;
      }
    }
    const auto first = out.labels.size();
    if (!work.take(vars.size())) return false;
    for (auto& v : vars) {
      if (!v.selected) continue;
      v.selected = false;
      if (sum < double(debit) - epsilon && !out.labels.push(v.label, err)) return false;
    }
    if (out.labels.size() == first) return true;
    if (!out.rows.push({hybrid_kind::incidence, debit, first, out.labels.size() - first}, err)) return false;
    if (out.rows.size() == cap.emissions) out.truncated = true;
    return true;
  }

  bool offers() noexcept {
    if (deps.empty()) return true;
    if (!emit(deps.size())) return false;
    if (out.truncated || deps.size() == 1) return true;
    for (const auto& c : deps) {
      if (!work.take() || !emit(1, &c)) return false;
      if (out.truncated) return true;
    }
    if (!prices) return true;
    // Remove a circuit when dropping its exclusive labels saves more
    // price than the one lost unit of nullity.
    auto remaining = deps.size();
    while (remaining > 2) {
      circuit* remove{};
      double best = 1 + epsilon;
      for (auto& c : deps) {
        if (!work.take()) return false;
        if (c.removed || c.price <= best) continue;
        if (!work.take(c.count)) return false;
        double exclusive{};
        for (size_t k = 0; k < c.count; ++k) {
          const auto& v = vars[labels[c.first + k]];
          if (v.count == 1) exclusive += v.price;
        }
        if (exclusive > best) {
          best = exclusive;
          remove = &c;
        }
      }
      if (!remove) break;
      if (!work.take(remove->count)) return false;
      for (size_t k = 0; k < remove->count; ++k) --vars[labels[remove->first + k]].count;
      remove->removed = true;
      --remaining;
    }
    return remaining == deps.size() || emit(remaining);
  }

  bool remember(const group& g, bool& fresh) noexcept {
    if (groups.size() >= visited.size() / 2) {
      if (visited.size() > SIZE_MAX / 2) return fail(err, errc::overflow, 0, "widening set overflow");
      const size_t n = visited.empty() ? 32 : 2 * visited.size();
      visited.clear();
      if (!work.take(n) || !visited.resize(n, err)) return false;
      for (size_t i = 0; i < groups.size(); ++i) {
        if (!work.take(groups[i].count)) return false;
        size_t p = groups[i].hash() & (n - 1);
        while (visited[p]) {
          if (!work.take()) return false;
          p = (p + 1) & (n - 1);
        }
        visited[p] = i + 1;
      }
    }
    if (!work.take(g.count)) return false;
    const auto mask = visited.size() - 1;
    size_t p = g.hash() & mask;
    while (visited[p]) {
      if (!work.take(g.count)) return false;
      if (groups[visited[p] - 1].same(g)) {
        ++out.duplicates;
        fresh = false;
        return true;
      }
      p = (p + 1) & mask;
    }
    if (!groups.push(g, err)) return false;
    visited[p] = groups.size();
    fresh = true;
    return true;
  }

  bool examine(const group& g, uint64_t& family) noexcept {
    bool fresh{};
    if (!remember(g, fresh)) return false;
    if (!fresh) return true;
    if (!observations(g) || (order.size() >= 4 && (!eliminate() || !offers()))) return false;
    ++family;
    ++out.groups;
    if (out.widest < g.count) out.widest = g.count;
    if (out.groups == cap.groups) out.truncated = true;
    return true;
  }

  bool seed(const hybrid_primitive& s, const hybrid_label* src, size_t count) noexcept {
    if (!work.take()) return false;
    if (s.kind != hybrid_kind::incidence) return true;
    if (s.first > count || s.count > count - s.first)
      return fail(err, errc::malformed, s.first, "short widening seed");
    group g{};
    bool fits = true;
    for (size_t i = 0; i < s.count; ++i) {
      if (!work.take(1 + g.count)) return false;
      const auto& label = src[s.first + i];
      if (label.block >= blocks.size() || label.tip >= tips)
        return fail(err, errc::malformed, label.block, "foreign widening seed");
      if (fits && !g.add(size_t(label.block), cap.width)) fits = false;
    }
    if (!fits) return true;
    if (g.count < 2) return fail(err, errc::malformed, s.first, "short widening support");
    return examine(g, out.seeds);
  }

  bool pairs() noexcept {
    for (const auto& p : bank.ranks) {
      if (!work.take()) return false;
      if (!p.rank) continue;
      group g{};
      g.add(p.left, cap.width);
      g.add(p.right, cap.width);
      if (!examine(g, out.pairs)) return false;
      if (out.truncated) return true;
    }
    if (!groups.empty()) return true;
    // No screened pairs are available. Start with a small deterministic
    // subset, leaving room for higher-order discoveries.
    const auto n = priority.size() < 32 ? priority.size() : size_t{32};
    for (size_t j = 1; j < n; ++j)
      for (size_t i = 0; i < j; ++i) {
        if (!work.take()) return false;
        group g{};
        g.add(priority[i], cap.width);
        g.add(priority[j], cap.width);
        if (!examine(g, out.pairs)) return false;
        if (out.truncated) return true;
      }
    return true;
  }

  bool expand() noexcept {
    // All supports are stored by index: inserting another candidate can
    // reallocate the table. On a cold pass rank pairs take the seed role.
    const auto active = out.seeds ? size_t(out.seeds) : groups.size();
    if (!active || cap.width <= 2 || out.truncated) return true;
    size_t first{}, second{1};
    const auto top = priority.size() < 25 ? priority.size() : size_t{25};
    for (size_t j = 0; j < priority.size() || (cap.width >= 5 && second < top); ++j) {
      if (!work.take()) return false;
      for (size_t i = 0; i < active && j < priority.size(); ++i) {
        if (!work.take(groups[i].count)) return false;
        auto g = groups[i];
        if (g.count >= cap.width || g.has(priority[j])) continue;
        g.add(priority[j], cap.width);
        if (!examine(g, out.extensions)) return false;
        if (out.truncated) return true;
      }
      if (!j) {
        // Only glue overlapping seeds. Do this after a first round of
        // extensions so neither large supports nor a dense pair graph
        // can starve all of the other family.
        for (size_t i = 0; i < active; ++i) {
          if (!work.take()) return false;
          if (groups[i].count >= cap.width) continue;
          for (size_t t = 0; t < i; ++t) {
            if (!work.take()) return false;
            if (groups[t].count >= cap.width) continue;
            auto g = groups[i];
            const auto& h = groups[t];
            if (!work.take(g.count * h.count)) return false;
            bool shared{}, fits = true;
            for (size_t k = 0; k < h.count; ++k) {
              if (g.has(h.blocks[k]))
                shared = true;
              else if (!g.add(h.blocks[k], cap.width)) {
                fits = false;
                break;
              }
            }
            if (!fits || !shared || g.count == groups[i].count || g.count == h.count) continue;
            if (!examine(g, out.glues)) return false;
            if (out.truncated) return true;
          }
        }
      }
      if (second >= priority.size() || second >= 25 || cap.width < 5) continue;
      for (size_t i = 0; i < active; ++i) {
        auto g = groups[i];
        if (!work.take(1 + g.count)) return false;
        if (g.count < 3 || g.count + 2 > cap.width || g.has(priority[first]) || g.has(priority[second]))
          continue;
        g.add(priority[first], cap.width);
        g.add(priority[second], cap.width);
        if (!examine(g, out.doubles)) return false;
        if (out.truncated) return true;
      }
      if (++first == second) {
        first = 0;
        ++second;
      }
    }
    return true;
  }
};

} // namespace

bool discover_widen(topology_bound_input input, const topology_structure_bank& structure,
                    const double* prices, size_t columns, const hybrid_primitive* seeds, size_t seed_count,
                    const hybrid_label* labels, size_t label_count, widen_limits limits,
                    memory_budget& memory, topology_bound_meter& work, widen_batch& out,
                    error& err) noexcept {
  // The caller can seed a round from the previous contents of out. Never
  // invalidate those seed pointers before reading the whole batch.
  struct reset_on_failure {
    widen_batch& batch;
    memory_budget& memory;
    bool done{};
    ~reset_on_failure() {
      if (!done) batch = widen_batch{memory};
    }
  } reset{out, memory};
  if (limits.width < 2 || limits.width > max_width || (seed_count && !seeds) || (label_count && !labels))
    return fail(err, errc::malformed, limits.width, "invalid widening request");
  widen_batch built{memory};
  if (!limits.groups || !limits.emissions)
    built.truncated = true;
  else {
    separator s{input, structure, prices, limits, memory, work, built, err};
    if (!s.prepare(columns)) return false;
    for (size_t i = 0; i < seed_count && !built.truncated; ++i)
      if (!s.seed(seeds[i], labels, label_count)) return false;
    if (!built.truncated && (!s.pairs() || !s.expand())) return false;
  }
  out = static_cast<widen_batch&&>(built);
  reset.done = true;
  return true;
}

} // namespace matsen
