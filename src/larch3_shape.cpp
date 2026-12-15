#include "larch3_shape.hpp"

#include "larch3_joint_profile.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3 {
namespace {

constexpr size_t terminal_limit = 7;
constexpr size_t sample_limit = 32;

bool concrete(uint8_t mask) noexcept {
  return mask && mask < 16 && !(mask & (mask - 1));
}

uint8_t code(uint8_t mask) noexcept { return uint8_t(__builtin_ctz(unsigned(mask))); }

bool observe(const topology_bound_column& col, uint64_t rank, topology_bound_meter& work,
             uint8_t& mask) noexcept {
  size_t first{}, last = col.size;
  while (first < last) {
    if (!work.take()) return false;
    const auto mid = first + (last - first) / 2;
    if (col.deviations[mid].leaf < rank) first = mid + 1;
    else last = mid;
  }
  mask = first < col.size && col.deviations[first].leaf == rank ?
      col.deviations[first].mask : col.reference_mask;
  return true;
}

struct projection {
  size_t width{}, count{};
  uint8_t reference{}, tips[terminal_limit]{};

  bool build(topology_bound_input input, const uint64_t* anchors, const shape_block& block,
             topology_bound_meter& work) noexcept {
    width = size_t(block.count);
    count = 3;
    const topology_bound_column* columns[3]{};
    size_t cursor[3]{};
    for (size_t j = 0; j < width; ++j) {
      if (!work.take(4)) return false;
      const auto& c = input.columns[block.sites[j] - 1];
      columns[j] = &c;
      reference |= uint8_t(code(c.reference_mask) << (2 * j));
      for (size_t i = 0; i < 3; ++i) {
        uint8_t mask{};
        if (!observe(c, anchors[i], work, mask)) return false;
        tips[i] |= uint8_t(code(mask) << (2 * j));
      }
    }
    uint64_t seen{};
    for (size_t i = 0; i < 3; ++i) seen |= uint64_t{1} << tips[i];

    // Merge sparse deviations in named rank order. Every gap contributes
    // just the reference genotype, if not already covered by a named tip.
    for (uint64_t rank = 0; rank < input.leaves && count < terminal_limit;) {
      if (!work.take(1 + 2 * width)) return false;
      auto next = input.leaves;
      for (size_t j = 0; j < width; ++j) {
        const auto& c = *columns[j];
        if (cursor[j] < c.size && c.deviations[cursor[j]].leaf < next)
          next = c.deviations[cursor[j]].leaf;
      }
      auto state = reference;
      if (rank == next) {
        for (size_t j = 0; j < width; ++j) {
          const auto& c = *columns[j];
          if (cursor[j] < c.size && c.deviations[cursor[j]].leaf == rank) {
            const auto allele = c.deviations[cursor[j]++].mask;
            state ^= uint8_t((code(allele) ^ code(c.reference_mask)) << (2 * j));
          }
        }
        ++rank;
      } else {
        rank = next;
      }
      const auto bit = uint64_t{1} << state;
      if (!(seen & bit)) tips[count++] = state;
      seen |= bit;
    }
    return true;
  }
};

// F(S,x) prices the whole binary subtree spanning S including its incoming
// edge from state x. Until all anchors occur, a subset can use a single
// table. At the first join spanning abc, the side with two anchors fixes
// the induced pair. Other named tips can occur anywhere below that side.
struct shape_dp {
  buffer<uint8_t> table;
  size_t states{}, extent{};

  uint8_t* row(size_t mask, size_t shape = 0) noexcept {
    const auto index = shape ? extent + (mask >> 3) * 2 + shape - 1 : mask;
    return table.data() + index * states;
  }

  // Minimize jointly over the actual ancestral genotype. Only the cost
  // of the incoming edge separates into Hamming coordinates.
  void close(uint8_t* costs) const noexcept {
    for (size_t stride = 1; stride < states; stride *= 4) {
      for (size_t base = 0; base < states; base += 4 * stride) {
        for (size_t lane = 0; lane < stride; ++lane) {
          auto* p = costs + base + lane;
          auto best = p[0];
          for (size_t a = 1; a < 4; ++a) if (p[a * stride] < best) best = p[a * stride];
          ++best;
          for (size_t a = 0; a < 4; ++a) if (best < p[a * stride]) p[a * stride] = best;
        }
      }
    }
  }

  bool price(const projection& p, uint64_t floor, uint64_t* result,
             topology_bound_meter& work, error& err) noexcept {
    extent = size_t{1} << p.count;
    states = size_t{1} << (2 * p.width);
    const auto entries = (extent + extent / 4) * states;
    if (entries > table.size() && (!work.take(entries) || !table.resize(entries, err))) return false;
    for (size_t mask = 1; mask < extent; ++mask) {
      const auto pivot = mask & (~mask + 1);
      const size_t shapes = (mask & 7) == 7 ? 3 : 1;
      if (!work.take(1 + shapes * states)) return false;
      if (mask == pivot) {
        const auto leaf = p.tips[__builtin_ctzll(mask)];
        auto* costs = row(mask);
        for (size_t x = 0; x < states; ++x) {
          const auto bits = unsigned(x ^ leaf);
          costs[x] = uint8_t(__builtin_popcount((bits | (bits >> 1)) & 0x15));
        }
        continue;
      }
      // A feasible subtree has at most 13 edges including its stem,
      // each of cost <= 3. Every one of the requested cells is feasible.
      for (size_t h = 0; h < shapes; ++h) __builtin_memset(row(mask, h), 127, states);
      for (size_t a = (mask - 1) & mask; a; a = (a - 1) & mask) {
        if (!work.take()) return false;
        if (!(a & pivot)) continue;
        const auto b = mask ^ a;
        const bool left = (a & 7) == 7, right = (b & 7) == 7;
        size_t first = 0, end = shapes;
        if (shapes == 3 && !left && !right) {
          // a contains the first anchor by pivot symmetry.
          first = (a & 7) == 3 ? 0 : (a & 7) == 5 ? 1 : 2;
          end = first + 1;
        }
        if (!work.take((end - first) * states)) return false;
        for (size_t h = first; h < end; ++h) {
          const auto* l = row(a, left ? h : 0);
          const auto* r = row(b, right ? h : 0);
          auto* costs = row(mask, h);
          for (size_t x = 0; x < states; ++x) {
            const auto candidate = l[x] + r[x];
            if (candidate < costs[x]) costs[x] = uint8_t(candidate);
          }
        }
      }
      if (!work.take(2 * p.width * states * shapes)) return false;
      for (size_t h = 0; h < shapes; ++h) close(row(mask, h));
    }
    for (size_t h = 0; h < 3; ++h) {
      const auto cost = row(extent - 1, h)[p.reference];
      if (cost >= 127) return fail(err, errc::invalid_graph, h, "missing rooted shape branch");
      result[h] = cost < floor ? floor : cost;
    }
    return true;
  }
};

uint64_t smallest(const uint64_t* v) noexcept {
  auto best = v[0];
  for (size_t i = 1; i < 3; ++i) if (v[i] < best) best = v[i];
  return best;
}

struct site_pick {
  uint64_t site{}, balance{};
};

struct planner {
  topology_bound_input input;
  topology_bound_meter& work;
  error& err;
  shape_dp dp;
  buffer<uint8_t> floors;
  uint64_t baseline{};
  site_pick picks[shape_panel::capacity]{};
  size_t picked{};

  bool prepare(bool discover) noexcept {
    if (!input.leaves || input.leaves > SIZE_MAX / 2 || (input.sites && !input.columns))
      return fail(err, errc::invalid_graph, input.leaves, "invalid named shape basis");
    if (!work.take(input.sites) || !floors.resize(input.sites, err)) return false;
    for (size_t i = 0; i < input.sites; ++i) {
      const auto& c = input.columns[i];
      if (!concrete(c.reference_mask) || (c.size && !c.deviations) || c.size > input.leaves)
        return fail(err, errc::invalid_graph, i + 1, "invalid projected shape column");
      auto states = c.reference_mask;
      uint64_t differing{};
      for (size_t j = 0; j < c.size; ++j) {
        if (!work.take()) return false;
        const auto [rank, mask] = c.deviations[j];
        if (rank >= input.leaves || !concrete(mask) || mask == c.reference_mask || (j && rank <= c.deviations[j - 1].leaf))
          return fail(err, errc::invalid_graph, i + 1, "invalid named shape observation");
        states |= mask;
        differing += mask != c.reference_mask;
      }
      floors[i] = uint8_t(__builtin_popcount(unsigned(states)) - 1);
      if (!checked_add(baseline, floors[i], baseline))
        return fail(err, errc::overflow, i + 1, "shape singleton floor overflows");
      if (!discover || differing < 2 || (differing == input.leaves && floors[i] == 1)) continue;
      // Prefer informative sites with two well represented sides. Keep
      // original coordinates distinct even if their observations repeat.
      const auto same = input.leaves - differing;
      const auto balance = same < differing ? same : differing;
      size_t at = picked;
      while (at && balance > picks[at - 1].balance) {
        if (!work.take()) return false;
        if (at < shape_panel::capacity) picks[at] = picks[at - 1];
        --at;
      }
      if (at < shape_panel::capacity) {
        picks[at] = {i + 1, balance};
        if (picked < shape_panel::capacity) ++picked;
      }
    }
    return true;
  }

  bool price(const uint64_t* anchors, shape_block& block, topology_bound_meter& meter) noexcept {
    projection p{};
    uint64_t floor{};
    for (size_t i = 0; i < block.count; ++i) floor += floors[block.sites[i] - 1];
    return p.build(input, anchors, block, meter) && dp.price(p, floor, block.cells, meter, err);
  }

  bool aggregate(shape_panel& panel) noexcept {
    panel.singleton = panel.independent = baseline;
    for (auto& total : panel.totals) total = baseline;
    for (size_t i = 0; i < panel.count; ++i) {
      if (!work.take()) return false;
      const auto& b = panel.blocks[i];
      uint64_t floor{};
      for (size_t j = 0; j < b.count; ++j) floor += floors[b.sites[j] - 1];
      if (!checked_add(panel.independent, smallest(b.cells) - floor, panel.independent))
        return fail(err, errc::overflow, i, "shape independent cost overflows");
      for (size_t h = 0; h < 3; ++h)
        if (!checked_add(panel.totals[h], b.cells[h] - floor, panel.totals[h]))
          return fail(err, errc::overflow, i, "shape shared cost overflows");
    }
    panel.lower = smallest(panel.totals);
    panel.preferred = 0;
    while (panel.totals[panel.preferred] != panel.lower) ++panel.preferred;
    return work.take(0);
  }

  bool requested(shape_panel& panel) noexcept {
    const auto* a = panel.anchors;
    if (!panel.count || panel.count > shape_panel::capacity ||
        a[0] >= a[1] || a[1] >= a[2] || a[2] >= input.leaves)
      return fail(err, errc::malformed, panel.count, "invalid rooted shape panel");
    if (!prepare(false)) return false;
    for (size_t i = 0; i < panel.count; ++i) {
      auto& b = panel.blocks[i];
      if (!b.count || b.count > 3 || (i && b.sites[0] <= panel.blocks[i - 1].sites[0]))
        return fail(err, errc::malformed, i, "invalid shape block order or width");
      for (size_t j = 0; j < 3; ++j) {
        const auto s = b.sites[j];
        if (j >= b.count ? s != 0 : (!s || s > input.sites || (j && s <= b.sites[j - 1])))
          return fail(err, errc::malformed, s, "invalid shape coordinate");
        if (!s) continue;
        for (size_t k = 0; k < i; ++k) {
          if (!work.take()) return false;
          for (const auto other : panel.blocks[k].sites)
            if (s == other) return fail(err, errc::malformed, s, "overlapping shape blocks");
        }
      }
      if (!price(a, b, work)) return false;
    }
    return aggregate(panel);
  }

  // Three anchors with two equal nonreference letters and a third
  // reference letter force their pair if that site pays only its
  // singleton floor. Count disagreements in parallel on a sample.
  bool anchors(shape_panel& panel) noexcept {
    uint64_t ranks[sample_limit]{};
    size_t names{};
    const auto insert = [&](uint64_t rank) noexcept {
      if (!work.take(names + 1)) return false;
      size_t i = 0;
      while (i < names && ranks[i] < rank) ++i;
      if (i < names && ranks[i] == rank) return true;
      for (size_t j = names; j > i; --j) ranks[j] = ranks[j - 1];
      ranks[i] = rank;
      ++names;
      return true;
    };
    if (input.leaves <= sample_limit) {
      for (uint64_t i = 0; i < input.leaves; ++i) if (!insert(i)) return false;
    } else {
      for (size_t i = 0; i < 8; ++i)
        if (!insert(i * ((input.leaves - 1) / 7))) return false;
      for (size_t round = 0; round < 3; ++round) {
        for (size_t i = 0; i < picked && names < sample_limit; ++i) {
          const auto& c = input.columns[picks[i].site - 1];
          const auto at = round == 0 ? 0 : round == 1 ? c.size - 1 : c.size / 2;
          if (!insert(c.deviations[at].leaf)) return false;
        }
      }
    }
    struct pattern { uint64_t same{}, different[4]{}; } tips[sample_limit]{};
    for (size_t i = 0; i < names; ++i) {
      if (!work.take(picked)) return false;
      for (size_t j = 0; j < picked; ++j) {
        const auto& c = input.columns[picks[j].site - 1];
        uint8_t mask{};
        if (!observe(c, ranks[i], work, mask)) return false;
        const auto bit = uint64_t{1} << j;
        if (mask == c.reference_mask) tips[i].same |= bit;
        else tips[i].different[code(mask)] |= bit;
      }
    }
    const auto votes = [&](size_t i, size_t j, size_t k) noexcept {
      uint64_t both{};
      for (size_t s = 0; s < 4; ++s) both |= tips[i].different[s] & tips[j].different[s];
      return unsigned(__builtin_popcountll(both & tips[k].same));
    };
    unsigned best{}, support{};
    for (size_t i = 0; i + 2 < names; ++i) {
      for (size_t j = i + 1; j + 1 < names; ++j) {
        for (size_t k = j + 1; k < names; ++k) {
          if (!work.take(16)) return false;
          const auto x = votes(i,j,k), y = votes(i,k,j), z = votes(j,k,i);
          const auto leading = x > y ? x : y;
          const auto total = x + y + z;
          const auto conflict = total - (leading > z ? leading : z);
          if (!panel.anchors[2] || conflict > best || (conflict == best && total > support)) {
            panel.anchors[0] = ranks[i];
            panel.anchors[1] = ranks[j];
            panel.anchors[2] = ranks[k];
            best = conflict;
            support = total;
          }
        }
      }
    }
    return true;
  }

  // Retain a merge only after pricing all three shapes. With a seven-tip
  // cap the new representatives may omit old observations, so a merged
  // block need not dominate the old blocks on an individual branch.
  bool merge(shape_panel& panel, size_t i, size_t j, size_t k, topology_bound_meter& meter) noexcept {
    if (!meter.take()) return false;
    auto& a = panel.blocks[i];
    auto& b = panel.blocks[j];
    auto* c = k < panel.count ? &panel.blocks[k] : nullptr;
    if (!a.count || !b.count || (c && !c->count) || a.count + b.count + (c ? c->count : 0) > 3)
      return true;
    shape_block trial{};
    const auto add = [&](const shape_block& src) noexcept {
      for (size_t n = 0; n < src.count; ++n) {
        size_t at = size_t(trial.count++);
        while (at && trial.sites[at - 1] > src.sites[n]) {
          trial.sites[at] = trial.sites[at - 1];
          --at;
        }
        trial.sites[at] = src.sites[n];
      }
    };
    add(a);
    add(b);
    if (c) add(*c);
    if (!price(panel.anchors, trial, meter)) return false;
    bool stronger{};
    for (size_t h = 0; h < 3; ++h) {
      const auto prior = a.cells[h] + b.cells[h] + (c ? c->cells[h] : 0);
      if (trial.cells[h] < prior) return true;
      stronger |= trial.cells[h] > prior;
    }
    if (stronger) {
      a = trial;
      b = {};
      if (c) *c = {};
    }
    return true;
  }

  bool refine(shape_panel& panel, topology_bound_meter& meter) noexcept {
    for (size_t i = 0; i < panel.count; ++i) {
      for (size_t j = i + 1; j < panel.count; ++j)
        if (!merge(panel, i, j, panel.count, meter)) return false;
    }
    // A triple can reveal a contradiction missed by every pair.
    for (size_t i = 0; i < panel.count; ++i)
      for (size_t j = i + 1; j < panel.count; ++j)
        for (size_t k = j + 1; k < panel.count; ++k)
          if (!merge(panel, i, j, k, meter)) return false;
    return true;
  }

  bool discover(shape_panel& panel) noexcept {
    static_assert(shape_panel::capacity <= 64);
    if (!prepare(true)) return false;
    if (!picked || input.leaves < 3) return work.take(0);
    if (!anchors(panel)) return false;
    for (size_t i = 0; i < picked; ++i) {
      size_t at = i;
      while (at && panel.blocks[at - 1].sites[0] > picks[i].site) {
        if (!work.take()) return false;
        panel.blocks[at] = panel.blocks[at - 1];
        --at;
      }
      panel.blocks[at] = {{picks[i].site}, 1};
    }
    panel.count = picked;
    for (size_t i = 0; i < picked; ++i)
      if (!price(panel.anchors, panel.blocks[i], work)) return false;

    // The full singleton panel is already valid. Spend at most half the
    // remaining work (and at most 16M units) on optional block merges.
    // Discard any interrupted proposal, keeping prior completed merges.
    if (!work.take(0)) return false;
    const auto allowance = (work.limit - work.used) / 2;
    constexpr uint64_t limit = 16'000'000;
    topology_bound_meter trial{allowance < limit ? allowance : limit};
    trial.cancellation = work.cancellation;
    trial.deadline_ns = work.deadline_ns;
    const bool finished = refine(panel, trial);
    if (!work.take(trial.used) || !work.take(0)) return false;
    if (!finished && trial.stop != topology_bound_stop::work_limit) {
      if (trial.stop != topology_bound_stop::none) { work.stop = trial.stop; return false; }
      if (err.code != errc::resource_limit) return false;
      err = {};
    }
    if (!work.take(panel.count)) return false;
    size_t kept{};
    for (size_t i = 0; i < panel.count; ++i)
      if (panel.blocks[i].count) panel.blocks[kept++] = panel.blocks[i];
    for (size_t i = kept; i < panel.count; ++i) panel.blocks[i] = {};
    panel.count = kept;
    return aggregate(panel);
  }
};

} // namespace

bool propose_shape_panel(topology_bound_input input, memory_budget& memory, topology_bound_meter& work,
                         shape_panel& panel, error& err) noexcept {
  panel = {};
  err = {};
  planner search{input, work, err, {buffer<uint8_t>{memory, true}}, buffer<uint8_t>{memory, true}};
  if (work.take(0) && search.discover(panel)) return true;
  panel = {};
  return false;
}

bool price_shape_panel(topology_bound_input input, memory_budget& memory, topology_bound_meter& work,
                       shape_panel& panel, error& err) noexcept {
  err = {};
  planner search{input, work, err, {buffer<uint8_t>{memory, true}}, buffer<uint8_t>{memory, true}};
  if (work.take(0) && search.requested(panel)) return true;
  panel = {};
  return false;
}

bool propose_shape_panel(const char* founder, memory_budget& memory, topology_bound_meter& work,
                         shape_panel& panel, error& err, ogi::sha256_digest* observations,
                         ogi::sha256_digest* reference) noexcept {
  panel = {};
  err = {};
  if (observations) *observations = {};
  if (reference) *reference = {};
  using namespace topology_intake;
  graph source{};
  buffer<uint64_t> names{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  topology_bound_report basis{};
  uint64_t count{};
  if (!load_joint_graph(founder, source, memory, work, err) ||
      !collect_leaves(source, false, names, work, err) ||
      !check_routes(source, memory, work, nullptr, nullptr, err) ||
      !census(source, names, columns, count, memory, work, basis, err)) return false;
  if (!basis.identity_available)
    return fail(err, errc::invalid_graph, 0, "missing rooted shape observation identity");
  if (!gather_columns(source, names, columns, count, memory, entries, work, err) ||
      !propose_shape_panel({columns.data(), columns.size(), names.size()}, memory, work, panel, err))
    return false;
  if (observations) *observations = basis.observations_sha256;
  if (reference) *reference = basis.reference_sha256;
  return true;
}

} // namespace matsen::larch3
