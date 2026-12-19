#include "topology_certify_widen.hpp"
#include "topology_certify_repack.hpp"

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
  bool portfolio{};
  size_t dormant{};
  bool compact_scan{};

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
    const bool retain = portfolio && !one && (compact_scan || lanes >= 3) &&
                        dormant < cap.emissions / (compact_scan ? 3 : 5) &&
                        sum >= double(debit) - epsilon && sum <= double(debit) + (compact_scan ? .5 : .125);
    if (!work.take(vars.size())) return false;
    for (auto& v : vars) {
      if (!v.selected) continue;
      v.selected = false;
      if ((retain || sum < double(debit) - epsilon) && !out.labels.push(v.label, err)) return false;
    }
    if (out.labels.size() == first) return true;
    if (!out.rows.push({hybrid_kind::incidence, debit, first, out.labels.size() - first}, err)) return false;
    dormant += retain;
    if (out.rows.size() == cap.emissions) out.truncated = true;
    return true;
  }

  // Elimination processed inexpensive tuples first. A late dependent
  // tuple can introduce enough costly labels to hide every earlier
  // violation, even when no individual circuit is profitable. Price
  // nested independent subfamilies with each label charged just once.
  bool prefix_offer() noexcept {
    size_t best{};
    double gain = epsilon, total{};
    for (size_t j = 0; j < deps.size(); ++j) {
      const auto& c = deps[j];
      if (!work.take(1 + c.count)) return false;
      for (size_t k = 0; k < c.count; ++k) {
        auto& v = vars[labels[c.first + k]];
        if (!v.selected) total += v.price;
        v.selected = true;
      }
      const auto margin = double(j + 1) - total;
      if (margin > gain) {
        gain = margin;
        best = j + 1;
      }
    }
    if (!work.take(vars.size())) return false;
    for (auto& v : vars) v.selected = false;
    if (best < 2 || best == deps.size()) return true;
    const auto first = out.labels.size();
    for (size_t j = 0; j < best; ++j) {
      const auto& c = deps[j];
      if (!work.take(c.count)) return false;
      for (size_t k = 0; k < c.count; ++k) vars[labels[c.first + k]].selected = true;
    }
    if (!work.take(vars.size())) return false;
    for (auto& v : vars) {
      if (v.selected && !out.labels.push(v.label, err)) return false;
      v.selected = false;
    }
    if (!out.rows.push({hybrid_kind::incidence, best, first, out.labels.size() - first}, err)) return false;
    if (out.rows.size() == cap.emissions) out.truncated = true;
    return true;
  }

  // An expensive representative can keep a useful subfamily from
  // competing. Drop its dependent circuits together. Each remaining
  // circuit retains its own pivot witness on the induced support.
  bool trim_label() noexcept {
    size_t chosen = vars.size();
    double best = epsilon;
    if (!work.take(vars.size())) return false;
    for (size_t i = 0; i < vars.size(); ++i) {
      const auto& v = vars[i];
      if (!v.count || v.count >= deps.size()) continue;
      const auto saving = v.price / double(v.count);
      if (saving > best) {
        chosen = i;
        best = saving;
      }
    }
    if (chosen == vars.size()) return true;
    const auto remaining = deps.size() - vars[chosen].count;
    for (auto& c : deps) {
      if (!work.take(1 + c.count)) return false;
      for (size_t k = 0; k < c.count; ++k)
        if (labels[c.first + k] == chosen) {
          c.removed = true;
          break;
        }
      if (!c.removed) continue;
      if (!work.take(c.count)) return false;
      for (size_t k = 0; k < c.count; ++k) --vars[labels[c.first + k]].count;
    }
    if (!emit(remaining)) return false;
    for (auto& c : deps) {
      if (!work.take()) return false;
      if (!c.removed) continue;
      if (!work.take(c.count)) return false;
      for (size_t k = 0; k < c.count; ++k) ++vars[labels[c.first + k]].count;
      c.removed = false;
    }
    return true;
  }

  bool offers() noexcept {
    if (deps.empty()) return true;
    if ((compact_scan || (cap.broad && cap.stratified && lanes >= 8)) && prices && deps.size() > 2) {
      if (!prefix_offer()) return false;
      if (out.truncated) return true;
    }
    if (!emit(deps.size())) return false;
    if (out.truncated || deps.size() == 1) return true;
    if (compact_scan && prices) {
      if (!trim_label()) return false;
      if (out.truncated) return true;
    }
    if (compact_scan || (cap.stratified && lanes > 2)) {
      // A single wide set can generate dozens of unit circuits. Keep
      // the union, the cheapest circuit, and the pruned union below.
      if (!work.take(deps.size())) return false;
      const auto* best = &deps[0];
      for (const auto& c : deps)
        if (c.price < best->price) best = &c;
      if (!emit(1, best)) return false;
      if (out.truncated) return true;
    } else {
      for (const auto& c : deps) {
        if (!work.take() || !emit(1, &c)) return false;
        if (out.truncated) return true;
      }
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
    const auto before = out.rows.size();
    if (!observations(g) || (order.size() >= 4 && (!eliminate() || !offers()))) return false;
    out.productive_groups += before != out.rows.size();
    out.wide_groups += g.count >= 8;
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
    size_t cursor = cap.stratified && !bank.ranks.empty() ? mix(cap.pass) % bank.ranks.size() : 0;
    for (size_t j = 0; j < bank.ranks.size(); ++j) {
      const auto& p = bank.ranks[cursor];
      if (++cursor == bank.ranks.size()) cursor = 0;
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

  // Repeatedly keep a priced core and perturb its support, rather than
  // waiting for one extra coordinate per successful repack. A rank edge
  // provides two co-occurring blocks. Also mix in high-degree blocks and
  // low-degree satellites, including blocks absent from all rank edges.
  bool grow(group& g, size_t width, uint64_t random) noexcept {
    const auto n = priority.size();
    for (size_t k = 0; k < width * 3 && g.count < width; ++k) {
      if (!work.take(1 + 2 * g.count)) return false;
      random = mix(random + 1);
      if (!bank.ranks.empty() && k % 4 == 1 && g.count + 2 <= width) {
        const auto& edge = bank.ranks[random % bank.ranks.size()];
        g.add(edge.left, width);
        g.add(edge.right, width);
      } else {
        const auto range = k % 3 || n < 32 ? n : size_t{32};
        g.add(priority[random % range], width);
      }
    }
    for (size_t j = 0; j < n && g.count < width; ++j) {
      if (!work.take(g.count + 1)) return false;
      g.add(priority[j], width);
    }
    return true;
  }

  // Uniform jumps through thousands of sparse blocks usually add no
  // dependencies. Grow around a rank edge or paid core instead. Reward
  // contact with several members and vary the preference for large ranks
  // across starts. A missing edge is unknown, so keep the old jumps too.
  bool broad_groups(size_t width, size_t roots) noexcept {
    struct edge { size_t to{}, next{}; uint64_t rank{}; };
    struct vertex { size_t head{}, contacts{}; uint64_t mass{}; };
    buffer<vertex> graph{memory, true};
    buffer<edge> arcs{memory, true};
    buffer<size_t> frontier{memory, true};
    const auto n = blocks.size();
    if (!work.take(n) || !graph.resize(n, err) || !frontier.reserve(n, err)) return false;
    const auto link = [&](size_t i, size_t j, uint64_t rank) {
      if (!arcs.push({j, graph[i].head, rank}, err)) return false;
      graph[i].head = arcs.size();
      return true;
    };
    for (const auto& r : bank.ranks) {
      if (!work.take(2)) return false;
      if (r.rank && (!link(r.left, r.right, r.rank) || !link(r.right, r.left, r.rank))) return false;
    }
    const auto attempts = cap.groups > UINT64_MAX / 2 ? UINT64_MAX : 2 * cap.groups;
    for (uint64_t turn = 0; turn < attempts && !out.truncated; ++turn) {
      const auto salt = mix(cap.pass + 91 + turn * 711);
      const auto want = 8 + (turn + cap.pass) % (width - 7);
      if (!work.take(max_width + frontier.size())) return false;
      for (auto id : frontier) {
        graph[id].mass = 0;
        graph[id].contacts = 0;
      }
      frontier.clear();
      group g{};
      if (turn % 3 && roots) {
        const auto count = turn % 3 == 1 && out.seeds ? out.seeds : roots;
        g = groups[salt % count];
      } else {
        const auto range = n < 128 ? n : size_t{128};
        g.add(priority[(cap.pass + turn / 3) % range], width);
      }
      const auto visit = [&](size_t b) {
        for (auto pos = graph[b].head; pos;) {
          if (!work.take()) return false;
          const auto& e = arcs[pos - 1];
          auto& v = graph[e.to];
          if (!v.contacts && !frontier.push(e.to, err)) return false;
          ++v.contacts;
          // prepare() already checked the complete incident sum.
          v.mass += e.rank;
          pos = e.next;
        }
        return true;
      };
      for (size_t i = 0; i < g.count; ++i)
        if (!visit(g.blocks[i])) return false;
      while (g.count < want && !frontier.empty()) {
        size_t best = n;
        double top{};
        if (!work.take(frontier.size() * (g.count + 1))) return false;
        for (const auto id : frontier) {
          if (g.has(id)) continue;
          const auto& v = graph[id];
          const auto mass = turn % 4 ? double(v.mass) : 1.;
          const auto score = double(v.contacts) * mass * (256 + (mix(salt + id) & 255));
          if (score > top) {
            top = score;
            best = id;
          }
        }
        if (best == n) break;
        g.add(best, width);
        if (!visit(best)) return false;
      }
      if (!grow(g, want, salt) || !examine(g, out.extensions)) return false;
    }
    return true;
  }

  bool stratified(const hybrid_primitive* seeds, size_t count, const hybrid_label* src,
                  size_t labels_count) noexcept {
    const auto limits = cap;
    const auto width = size_t(cap.width < priority.size() ? cap.width : priority.size());
    // Both counters need reservations. With only a group quota, emissions
    // can still run out during the initial rank scan.
    bool clipped = false;
    const auto allocate = [&](uint64_t divisor) noexcept {
      cap.groups = 1 + (limits.groups - 1) / divisor;
      cap.emissions = 1 + (limits.emissions - 1) / divisor;
      clipped |= out.truncated;
      out.truncated = out.groups >= cap.groups || out.rows.size() >= cap.emissions;
    };
    allocate(8);
    for (size_t j = 0; j < count && !out.truncated; ++j)
      if (!seed(seeds[j], src, labels_count)) return false;
    allocate(width <= 2 ? 1 : 4);
    if (!out.truncated && !pairs()) return false;
    allocate(1);
    const auto roots = groups.size();
    if (cap.broad && width >= 8 && !out.truncated) {
      allocate(2);
      if (!out.truncated && !broad_groups(width, roots)) return false;
      allocate(1);
    }
    if (roots && width > 2) {
      // Interleave shorter extensions, two-anchor unions and long
      // jumps from the beginning. Even one pass can reach width 16.
      const auto salt = mix(cap.pass + 71);
      size_t cursor = salt % roots;
      const auto attempts = limits.groups > UINT64_MAX / 4 ? UINT64_MAX : limits.groups * 4;
      for (uint64_t j = 0; j < attempts && !out.truncated; ++j) {
        if (!work.take(1 + max_width)) return false;
        const auto random = mix(salt + j);
        const auto i = j % 3 && out.seeds ? random % out.seeds : cursor;
        if (++cursor == roots) cursor = 0;
        auto g = groups[i];
        auto* family = &out.extensions;
        // Prefer a small change around an active seed on alternate
        // attempts. Rotating the deleted block preserves useful cores
        // when they have reached the maximum size.
        if (g.count > 2 && (g.count == width || j % 5 == 4)) {
          const auto drop = random % g.count;
          --g.count;
          for (size_t k = drop; k < g.count; ++k) g.blocks[k] = g.blocks[k + 1];
        }
        size_t target = g.count + 1;
        switch (j % 4) {
        case 0:
          target = width <= 6 ? width : 7 + (random >> 8) % (width - 6);
          break;
        case 1:
          target = g.count + 2;
          family = &out.doubles;
          break;
        case 2: {
          const auto& other = groups[(random >> 8) % roots];
          if (!work.take(max_width * other.count)) return false;
          for (size_t k = 0; k < other.count && g.count < width; ++k) g.add(other.blocks[k], width);
          family = &out.glues;
          break;
        }
        default: break;
        }
        if (!grow(g, target < width ? target : width, mix(random)) || !examine(g, *family)) return false;
      }
    }
    out.truncated |= clipped;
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

  static group support(const widen_parent& parent) noexcept {
    group g{parent.count};
    for (size_t j = 0; j < g.count; ++j) g.blocks[j] = parent.blocks[j];
    return g;
  }

  bool enqueue(widen_frontier& queue, const group& g) noexcept {
    auto& parents = queue.parents;
    auto& index = queue.index;
    if (parents.size() >= index.size() / 2) {
      if (index.size() > SIZE_MAX / 2)
        return fail(err, errc::overflow, parents.size(), "widening frontier overflow");
      const auto n = index.empty() ? 32 : 2 * index.size();
      if (!work.take(n)) return false;
      buffer<size_t> next{memory, true};
      if (!next.resize(n, err)) return false;
      for (size_t i = 0; i < parents.size(); ++i) {
        if (!work.take(1 + parents[i].count)) return false;
        size_t k = support(parents[i]).hash() % n;
        while (next[k]) {
          if (!work.take()) return false;
          k = (k + 1) % n;
        }
        next[k] = i + 1;
      }
      index = static_cast<buffer<size_t>&&>(next);
    }
    auto k = g.hash() % index.size();
    while (index[k]) {
      if (!work.take(1 + max_width)) return false;
      auto& p = parents[index[k] - 1];
      if (support(p).same(g)) {
        p.seen = queue.generation;
        return true;
      }
      k = (k + 1) % index.size();
    }
    widen_parent p{g.count};
    for (size_t j = 0; j < g.count; ++j) p.blocks[j] = g.blocks[j];
    p.seen = queue.generation;
    if (!work.take(g.count + 1) || !parents.push(p, err)) return false;
    index[k] = parents.size();
    return true;
  }

  // Explore contractions before extending a parent. The adjacency lists
  // use both rank edges and co-occurrences in paid incidence rows (including
  // cut operands). Repeated neighbors get proportionally more chances.
  bool compact_groups(const widen_frontier& queue) noexcept {
    struct edge { size_t to{}, next{}; };
    buffer<edge> arcs{memory, true};
    buffer<size_t> heads{memory, true};
    if (!work.take(blocks.size()) || !heads.resize(blocks.size(), err)) return false;
    const auto link = [&](size_t i, size_t j) noexcept {
      if (!arcs.push({j, heads[i]}, err)) return false;
      heads[i] = arcs.size();
      return true;
    };
    for (const auto& r : bank.ranks) {
      if (!work.take(2)) return false;
      if (r.rank && (!link(r.left, r.right) || !link(r.right, r.left))) return false;
    }
    for (const auto& p : queue.parents) {
      if (!work.take(1 + p.count * p.count)) return false;
      for (size_t j = 0; j < p.count; ++j)
        for (size_t k = 0; k < j; ++k)
          if (!link(p.blocks[j], p.blocks[k]) || !link(p.blocks[k], p.blocks[j])) return false;
    }
    const auto neighbors = [&](group& g, uint64_t salt) noexcept {
      const auto pivot = g.blocks[salt % g.count];
      size_t pick{}, count{};
      for (auto k = heads[pivot]; k;) {
        if (!work.take(1 + g.count)) return false;
        const auto& e = arcs[k - 1];
        k = e.next;
        if (!g.has(e.to) && mix(salt + k) % ++count == 0) pick = e.to;
      }
      if (count) g.add(pick, cap.width);
      return true;
    };
    const auto limit = size_t(cap.width < 6 ? cap.width : 6);
    const auto roots = queue.parents.size();
    const auto top = priority.size() < 64 ? priority.size() : size_t{64};
    const auto rounds = cap.groups > UINT64_MAX / 4 ? UINT64_MAX : 4 * cap.groups;
    for (uint64_t turn = 0; turn < rounds && !out.truncated; ++turn) {
      if (!work.take(1 + max_width * max_width)) return false;
      const auto salt = mix(cap.pass * 137 + turn + 1);
      const auto round = roots ? turn / roots : turn;
      const auto mode = roots && !round ? 0 : (round + cap.pass) % 4;
      group g{};
      if (roots && mode != 3) {
        const auto& parent = queue.parents[(turn + mix(cap.pass)) % roots];
        g = support(parent);
        auto want = g.count > 2 ? g.count - 1 : g.count;
        if (want > limit) want = limit;
        if (mode == 2 && want > 2) want = 2 + salt % (want - 1);
        // Sweep every possible single deletion across passes. Also
        // collapse broad parents directly to tractable small supports.
        while (g.count > want) {
          const auto drop = (cap.pass + round + g.count) % g.count;
          --g.count;
          for (size_t k = drop; k < g.count; ++k) g.blocks[k] = g.blocks[k + 1];
        }
        if (!examine(g, out.compact_groups)) return false;
        if (out.truncated || (mode == 0 && parent.count > 2)) continue;
      } else {
        // Small rank neighborhoods can have no paid parent yet.
        g.add(priority[(cap.pass + turn) % top], limit);
      }
      const auto want = 2 + (salt >> 8) % (limit - 1);
      while (g.count < want) {
        const auto before = g.count;
        if (!neighbors(g, mix(salt + before))) return false;
        if (before == g.count) {
          if (!work.take(top * (1 + g.count))) return false;
          for (size_t j = 0; j < top && before == g.count; ++j)
            g.add(priority[(salt + j) % top], limit);
        }
        if (before == g.count) break;
        if (!examine(g, out.compact_groups)) return false;
        if (out.truncated) break;
      }
    }
    return true;
  }

  // Carry an independent position in the one-block, high-degree pair and
  // overlapping-parent menus. A temporary loss of payment slows a parent
  // without resetting its position. Revisit old supports under new prices.
  bool lineage(widen_frontier& queue, const hybrid_primitive* seeds, size_t count,
               const hybrid_label* src, size_t labels_count) noexcept {
    if (priority.size() < 2) return true;
    portfolio = true;
    ++queue.generation;
    size_t widest{};
    for (size_t i = 0; i < count; ++i) {
      const auto& p = seeds[i];
      if (!work.take()) return false;
      if (p.kind != hybrid_kind::incidence) continue;
      if (p.first > labels_count || p.count > labels_count - p.first)
        return fail(err, errc::malformed, i, "short incidence parent");
      group g{};
      bool fits = true;
      for (size_t j = 0; j < p.count; ++j) {
        const auto& v = src[p.first + j];
        if (!work.take(1 + g.count)) return false;
        if (v.block >= priority.size() || v.tip >= tips)
          return fail(err, errc::malformed, i, "foreign incidence parent");
        fits &= g.add(v.block, max_width);
      }
      if (!fits) continue;
      if (g.count < 2) return fail(err, errc::malformed, i, "short incidence parent");
      if (g.count > widest) widest = g.count;
      if (!enqueue(queue, g)) return false;
    }
    // A resumed selection may already have outgrown the opening widths.
    // Use payment, including paid cut operands, as the evidence to skip
    // stages. Neither the checkpoint age alone nor an unpaid row suffices.
    if (queue.generation == 1 && queue.bootstrap)
      queue.initial_stage = widest >= 10 ? 4 : widest > 6 ? 2 : 0;
    const auto stage = queue.initial_stage + queue.generation;
    const auto limit = stage == 1 ? 4u : stage == 2 ? 6u : stage < 5 || widest < 6 ? 10u : 16u;
    if (cap.width > limit) cap.width = limit;
    if (cap.width > priority.size()) cap.width = priority.size();
    if (cap.compact) {
      const auto limits = cap;
      cap.groups = 1 + (limits.groups - 1) / 3;
      const auto scan = 1 + (limits.emissions - 1) / 2;
      if (cap.groups > scan) cap.groups = scan;
      cap.emissions = 1 + (limits.emissions - 1) / 3;
      compact_scan = true;
      const auto ok = compact_groups(queue);
      out.compact_added = out.rows.size();
      if (!ok) return false;
      compact_scan = false;
      cap = limits;
      out.truncated = out.groups >= cap.groups || out.rows.size() >= cap.emissions;
      if (out.truncated) return true;
    }
    if (queue.parents.empty()) return stratified(nullptr, 0, nullptr, 0);
    const auto count_parents = queue.parents.size();
    const auto top = priority.size() < 25 ? priority.size() : size_t{25};
    const auto attempts = cap.groups > UINT64_MAX / 8 ? UINT64_MAX : 8 * cap.groups;
    const auto cap_group = cap.groups;
    const auto cap_emit = cap.emissions;
    // Reserve room for new rank pairs and a small set of connected jumps
    // even if all active parents have reached the current width.
    cap.groups -= cap.groups / 8;
    cap.emissions -= cap.emissions / 8;
    for (uint64_t turn = 0; turn < attempts && !out.truncated; ++turn) {
      if (!work.take(1 + max_width)) return false;
      auto& p = queue.parents[queue.cursor];
      if (++queue.cursor == count_parents) queue.cursor = 0;
      if (p.count > cap.width || (p.seen < queue.generation && (turn / count_parents) % 4)) continue;
      const auto core = support(p);
      if (turn < count_parents && !examine(core, out.seeds)) return false;
      if (out.truncated || p.count == cap.width) continue;
      auto g = core;
      for (size_t j = 0; j < priority.size(); ++j) {
        if (!work.take(1 + g.count)) return false;
        const auto id = priority[p.single];
        if (++p.single == priority.size()) p.single = 0;
        if (g.has(id)) continue;
        g.add(id, cap.width);
        if (!examine(g, out.extensions)) return false;
        break;
      }
      if (out.truncated) break;
      const auto probes = count_parents < 16 ? count_parents : size_t{16};
      for (size_t j = 0; j < probes; ++j) {
        const auto& q = queue.parents[p.partner];
        if (++p.partner == count_parents) p.partner = 0;
        if (!work.take(1 + max_width * q.count)) return false;
        if (q.count >= cap.width || &p == &q) continue;
        g = core;
        bool shared{}, fits = true;
        for (size_t k = 0; k < q.count; ++k) {
          shared |= g.has(q.blocks[k]);
          fits &= g.add(q.blocks[k], cap.width);
        }
        if (!fits || !shared || g.count == core.count || g.count == q.count) continue;
        if (!examine(g, out.glues)) return false;
        break;
      }
      if (out.truncated || core.count + 2 > cap.width) continue;
      // Enumerate the triangular prefix of high-conflict additions.
      for (size_t j = 0; j < top; ++j) {
        if (!work.take(1 + top + 2 * core.count)) return false;
        size_t a = p.pair, b = 1;
        if (++p.pair == top * (top - 1) / 2) p.pair = 0;
        while (a >= b) a -= b++;
        if (core.has(priority[a]) || core.has(priority[b])) continue;
        g = core;
        g.add(priority[a], cap.width);
        g.add(priority[b], cap.width);
        if (!examine(g, out.doubles)) return false;
        break;
      }
    }
    cap.groups = cap_group;
    cap.emissions = cap_emit;
    out.truncated = out.groups >= cap.groups || out.rows.size() >= cap.emissions;
    if (!out.truncated && cap.width >= 8 && !broad_groups(cap.width, groups.size())) return false;
    return out.truncated || pairs();
  }
};

} // namespace

bool discover_widen(topology_bound_input input, const topology_structure_bank& structure,
                    const double* prices, size_t columns, const hybrid_primitive* seeds, size_t seed_count,
                    const hybrid_label* labels, size_t label_count, widen_limits limits,
                    memory_budget& memory, topology_bound_meter& work, widen_batch& out,
                    error& err, widen_frontier* frontier) noexcept {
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
    if (frontier) {
      if (!s.lineage(*frontier, seeds, seed_count, labels, label_count)) {
        // The frontier runs under a private discovery lease. Only complete
        // recipes may cross its boundary. All other errors remain fatal.
        if (work.stop != topology_bound_stop::work_limit || err.code != errc::none || built.rows.empty())
          return false;
        const auto& last = built.rows[built.rows.size() - 1];
        if (!built.labels.resize(last.first + last.count, err)) return false;
        built.truncated = true;
        work.stop = topology_bound_stop::none;
        if (!work.take(0)) return false;
      }
    } else if (limits.compact) {
      widen_frontier queue{memory};
      queue.bootstrap = true;
      if (!s.lineage(queue, seeds, seed_count, labels, label_count)) return false;
    } else if (limits.stratified) {
      if (!s.stratified(seeds, seed_count, labels, label_count)) return false;
    } else {
      for (size_t i = 0; i < seed_count && !built.truncated; ++i)
        if (!s.seed(seeds[i], labels, label_count)) return false;
      if (!built.truncated && (!s.pairs() || !s.expand())) return false;
    }
  }
  out = static_cast<widen_batch&&>(built);
  reset.done = true;
  return true;
}

namespace larch3::topology_receipt_detail {
bool warm_structure(const hybrid_bank& bank, const wide_recipe& recipe, memory_budget& memory,
                    topology_bound_meter& work, buffer<topology_weight_selection>& selected,
                    error& err) noexcept {
  if (!selected.empty()) return true;
  if (recipe.primitives.size() > bank.rows.size() || bank.sites > bank.columns)
    return fail(err, errc::malformed, bank.sites, "invalid structural warm domain");
  buffer<topology_weight_selection> warm{memory, true};
  buffer<uint8_t> occupied{memory, true};
  if (!work.take(bank.columns) || !occupied.resize(bank.columns, err)) return false;
  for (size_t j = 0; j < recipe.primitives.size(); ++j) {
    if (!work.take()) return false;
    if (recipe.primitives[j].kind != hybrid_kind::bridge) continue;
    const auto& r = bank.rows[j];
    if (!r.count || r.divisor != 1 || r.first > bank.coefficients.size() ||
        r.count > bank.coefficients.size() - r.first)
      return fail(err, errc::malformed, j, "invalid structural warm bridge");
    if (!work.take(r.count)) return false;
    bool site{};
    for (size_t k = 0; k < r.count; ++k) {
      const auto& a = bank.coefficients[r.first + k];
      if (a.column >= bank.columns || a.value != (a.column < bank.sites ? 1 : -1))
        return fail(err, errc::malformed, j, "invalid structural warm coefficient");
      if (occupied[a.column]) return true; // no disjoint partition
      occupied[a.column] = 1;
      site |= a.column < bank.sites;
    }
    if (!site) return fail(err, errc::malformed, j, "missing structural warm site");
    if (!warm.push({j, {1, 1}}, err)) return false;
  }
  if (warm.empty()) return true;
  hybrid_packing checked{memory};
  if (!check_hybrid_packing(bank, {warm.data(), warm.size()}, memory, work, checked, err)) return false;
  selected = static_cast<buffer<topology_weight_selection>&&>(warm);
  return true;
}

bool warm_occurrences(topology_bound_input input, const topology_structure_bank& structure,
                      const topology_weighted_bank& weights, hybrid_bank& bank, wide_recipe& recipe,
                      widen_limits limits, uint64_t passes, memory_budget& memory,
                      topology_bound_meter& work, error& err) noexcept {
  const auto initial = recipe.primitives.size();
  if (!passes || recipe.selection.empty() || !recipe.cuts.empty() || bank.rows.size() != initial ||
      recipe.selection.size() != structure.blocks.size())
    return true;
  for (const auto& k : recipe.selection) {
    if (!work.take()) return false;
    if (k.row >= initial || recipe.primitives[k.row].kind != hybrid_kind::bridge ||
        k.weight.numerator != 1 || k.weight.denominator != 1)
      return true;
  }
  // For a fixed unit bridge on every block, each occurrence column
  // has exactly one unit of capacity. The restricted LP thus consists
  // of unsigned incidences alone. It leaves the verifier unchanged.
  struct rollback {
    hybrid_bank& bank;
    wide_recipe& recipe;
    size_t rows{bank.rows.size()}, coeff{bank.coefficients.size()}, labels{recipe.labels.size()};
    bool done{};
    ~rollback() {
      if (done) return;
      error unused{};
      bank.rows.resize(rows, unused);
      bank.coefficients.resize(coeff, unused);
      recipe.primitives.resize(rows, unused);
      recipe.labels.resize(labels, unused);
    }
  } guard{bank, recipe};
  hybrid_bank restricted{memory};
  restricted.columns = restricted.sites = bank.columns;
  hybrid_carry carry{memory};
  hybrid_repack fit{memory};
  buffer<hybrid_primitive> active{memory, true};
  for (uint64_t pass = 0; pass < passes; ++pass, ++limits.pass) {
    widen_batch batch{memory};
    active.clear();
    for (const auto& k : fit.selected) {
      if (!work.take() || !active.push(recipe.primitives[initial + k.row], err)) return false;
    }
    if (!discover_widen(input, structure, fit.dual.data(), fit.dual.size(), active.data(), active.size(),
                        recipe.labels.data(), recipe.labels.size(), limits, memory, work, batch, err))
      return false;
    if (batch.rows.empty()) break;
    const auto built = recipe.primitives.size();
    // Keep an exact label index across the new batch and all prior
    // passes. Identical subsets with different debits are distinct.
    const auto old = built - initial;
    if (old > SIZE_MAX / 2 || batch.rows.size() > SIZE_MAX / 2 - old)
      return fail(err, errc::overflow, old, "structural warm index overflow");
    const auto slots = 2 * (old + batch.rows.size());
    buffer<size_t> seen{memory, true};
    if (!work.take(slots) || !seen.resize(slots, err)) return false;
    for (size_t j = 0; j < slots / 2; ++j) {
      auto p = j < old ? recipe.primitives[initial + j] : batch.rows[j - old];
      const auto* src = (j < old ? recipe.labels.data() : batch.labels.data()) + p.first;
      if (!work.take(1 + p.count)) return false;
      auto hash = p.index;
      for (size_t t = 0; t < p.count; ++t) hash = mix(hash ^ mix(src[t].block) ^ src[t].tip);
      auto pos = hash % slots;
      while (seen[pos]) {
        if (!work.take()) return false;
        const auto& prior = recipe.primitives[seen[pos] - 1];
        if (p.count == prior.count && p.index == prior.index) {
          if (!work.take(p.count)) return false;
          size_t t{};
          for (; t < p.count; ++t) {
            const auto v = recipe.labels[prior.first + t];
            if (v.block != src[t].block || v.tip != src[t].tip) break;
          }
          if (t == p.count) break;
        }
        if (++pos == slots) pos = 0;
      }
      if (seen[pos]) continue;
      if (j < old) {
        seen[pos] = initial + j + 1;
        continue;
      }
      if (!work.take(p.count)) return false;
      p.first = recipe.labels.size();
      for (size_t t = 0; t < p.count; ++t)
        if (!recipe.labels.push(src[t], err)) return false;
      if (!recipe.primitives.push(p, err)) return false;
      seen[pos] = recipe.primitives.size();
    }
    const auto added = recipe.primitives.size() - built;
    if (!added) break;
    hybrid_bank fresh{memory};
    if (!build_hybrid_rows(input, structure, weights, recipe.primitives.data() + built, added,
                           recipe.labels.data(), recipe.labels.size(), memory, work, fresh, err))
      return false;
    if (fresh.columns != bank.columns || fresh.sites != bank.sites || fresh.base != bank.base)
      return fail(err, errc::invalid_graph, built, "structural warm columns changed");
    for (auto r : fresh.rows) {
      if (!work.take(2) || !work.take(r.count) || !work.take(r.count)) return false;
      const auto first = r.first;
      r.first = bank.coefficients.size();
      if (!bank.rows.push(r, err)) return false;
      r.first = restricted.coefficients.size();
      if (!restricted.rows.push(r, err)) return false;
      for (size_t k = 0; k < r.count; ++k) {
        const auto& c = fresh.coefficients[first + k];
        if (!bank.coefficients.push(c, err) || !restricted.coefficients.push(c, err)) return false;
      }
    }
    hybrid_repack next{memory};
    if (!repack_hybrid(restricted, memory, work, next, err, {fit.selected.data(), fit.selected.size()},
                       4096, nullptr, true, nullptr, &carry, restricted.rows.size(), true))
      return false;
    fit = static_cast<hybrid_repack&&>(next);
  }
  if (fit.available) {
    buffer<topology_weight_selection> selected{memory, true};
    if (!work.take(recipe.selection.size()) || !work.take(fit.selected.size())) return false;
    for (const auto& k : recipe.selection)
      if (!selected.push(k, err)) return false;
    for (auto k : fit.selected) {
      k.row += initial;
      if (!selected.push(k, err)) return false;
    }
    hybrid_packing checked{memory};
    if (!check_hybrid_packing(bank, {selected.data(), selected.size()}, memory, work, checked, err))
      return false;
    recipe.selection = static_cast<buffer<topology_weight_selection>&&>(selected);
  }
  guard.done = true;
  return true;
}
}
} // namespace matsen
