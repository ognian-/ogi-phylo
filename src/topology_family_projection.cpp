#include "topology_family_projection.hpp"
#include "topology_family_multiset.hpp"

namespace matsen::family {
namespace {

struct split {
  size_t region, position;
  unsigned code;
};

struct projector {
  topology_bound_input input;
  const symbolic_result& tree;
  symbolic_masks forbidden;
  const profile_report& report;
  uint64_t ceiling;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  projection_result result{memory};
  buffer<uint8_t> inside{memory, true}, outside{memory, true}, selected{memory, true};
  buffer<uint64_t> mask{memory, true}, floors{memory, true};
  buffer<split> candidates{memory, true};
  buffer<unsigned> present{memory, true};
  unsigned hits[16]{};
  bool joint{};

  bool add(uint64_t& a, uint64_t b) noexcept {
    return checked_add(a, b, a) || fail(err, errc::overflow, b, "projection score overflow");
  }
  bool invalid(size_t n) noexcept {
    return fail(err, errc::invalid_graph, n, "inconsistent projection inputs");
  }
  template <class T>
  bool push(buffer<T>& values, const T& v) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(v, err);
  }

  bool prepare() noexcept {
    const auto n = tree.tips, r = tree.regions.size(), count = report.active.size();
    if (tree.families != 1 || n < 2 || n > SIZE_MAX / 2 || !r || r >= n || n != input.leaves ||
        tree.words != (n - 1) / 64 + 1 || tree.words != report.words || report.rows.size() != r ||
        report.active_sites != count || count > input.sites || (input.sites && !input.columns) ||
        (forbidden.count && (!forbidden.data || forbidden.count > SIZE_MAX / sizeof(uint64_t) / tree.words)))
      return invalid(n);
    if (!work.take(n + r) || !inside.resize(n + r, err) || !work.take(tree.words) ||
        !mask.resize(tree.words, err) || !work.take(15 * 15))
      return false;
    for (unsigned s = 1; s < 16; ++s)
      for (unsigned p = 1; p < 16; ++p)
        if (s & p) hits[s] |= 1u << p;

    // Limit discovery independently of the size of the observation basis.
    // Wide junctions still receive the per-site palette bounds below.
    joint = n <= 256 && count <= 64 && report.max_arity <= 5 && count > 1;
    if (!joint) return true;
    return work.take(2 * r + 2 * count) && outside.resize(r, err) && present.resize(r, err) &&
           floors.resize(count, err) && selected.resize(count, err);
  }

  bool banned(bool& found) noexcept {
    found = false;
    for (size_t i = 0; i < forbidden.count; ++i) {
      if (!work.take(tree.words)) return false;
      if (!__builtin_memcmp(mask.data(), forbidden.data + i * tree.words, tree.words * sizeof(uint64_t))) {
        found = true;
        break;
      }
    }
    return true;
  }

  // A column can choose a separate resolution at every junction. A
  // connecting palette must hit each child's preferred states. The least
  // possible cardinality gives the increment, and the union of minimizing
  // palettes gives every possible preferred incoming state. An outside
  // state excluded from that union costs at least one further change.
  static unsigned fold(unsigned allowed, uint64_t& score) noexcept {
    unsigned best = 5, states = 0;
    for (unsigned p = 1; p < 16; ++p) {
      if (!(allowed & (1u << p))) continue;
      const auto rank = unsigned(__builtin_popcount(p));
      if (rank < best) {
        best = rank;
        states = 0;
      }
      if (rank == best) states |= p;
    }
    score += best - 1;
    return states;
  }

  bool price(const topology_bound_column& col, uint64_t& cost, bool& forced) noexcept {
    if (!work.take(tree.tips) || !work.take(col.size)) return false;
    for (size_t i = 0; i < tree.tips; ++i) inside[i] = col.reference_mask;
    unsigned seen = col.reference_mask;
    for (size_t j = 0; j < col.size; ++j) {
      const auto [tip, state] = col.deviations[j];
      inside[tip] = state;
      seen |= state;
    }
    // With at most one unit per tip the individual score fits in uint64_t.
    for (size_t i = 0; i < tree.regions.size(); ++i) {
      const auto [begin, count] = tree.regions[i];
      auto& parent = inside[tree.tips + i];
      if (count == 2) {
        if (!work.take(2)) return false;
        const auto x = inside[tree.children[begin]], y = inside[tree.children[begin + 1]];
        cost += !(x & y);
        parent = uint8_t((x & y) ? (x & y) : (x | y));
      } else {
        if (!work.take(15 + count)) return false;
        unsigned allowed = 0xfffe;
        for (size_t j = 0; j < count; ++j) allowed &= hits[inside[tree.children[begin + j]]];
        parent = uint8_t(fold(allowed, cost));
      }
    }
    cost += !(inside[inside.size() - 1] & col.reference_mask);
    // With a fixed reference, a binary column scoring one displays
    // exactly the nonreference tips as a clade. Its ban rules this out.
    if (cost != 1 || __builtin_popcount(seen) != 2 || !forbidden.count) return true;
    if (!work.take(tree.words) || !work.take(col.size)) return false;
    for (auto& x : mask) x = 0;
    for (size_t j = 0; j < col.size; ++j) {
      const auto t = col.deviations[j].leaf;
      mask[t / 64] |= uint64_t{1} << (t % 64);
    }
    if (!banned(forced)) return false;
    if (forced) ++cost;
    return true;
  }

  // Discovery only. A binary division of the incident branches suggests
  // a clade preferred by this site. Look for an exclusion or competing
  // divisions of the same junction. A selected site will be scored on
  // the original hierarchy, never on this heuristic division.
  bool propose(size_t r, size_t position) noexcept {
    const auto [begin, count] = tree.regions[r];
    const unsigned ref = outside[r];
    if (__builtin_popcount(ref) != 1) return true;
    unsigned alt = 0, code = 0;
    if (!work.take(2 * count)) return false;
    for (size_t j = 0; j < count; ++j) {
      const unsigned states = inside[tree.children[begin + j]];
      if (states != ref && __builtin_popcount(states) == 1) alt |= states;
    }
    if (__builtin_popcount(alt) != 1) return true;
    for (size_t j = 0; j < count; ++j) {
      const auto states = inside[tree.children[begin + j]];
      if (bool(states & ref) == bool(states & alt)) return true;
      if (states & alt) code |= 1u << j;
    }
    if (__builtin_popcount(code) < 2 || code == (1u << count) - 1) return true;
    if (forbidden.count) {
      if (!work.take(tree.words * (count + 1))) return false;
      for (auto& x : mask) x = 0;
      for (size_t j = 0; j < count; ++j) {
        if (!(code & (1u << j))) continue;
        const auto child = tree.children[begin + j];
        if (child < tree.tips)
          mask[child / 64] |= uint64_t{1} << (child % 64);
        else
          for (size_t w = 0; w < tree.words; ++w)
            mask[w] |= tree.masks[(child - tree.tips) * tree.words + w];
      }
      bool excluded{};
      if (!banned(excluded)) return false;
      if (excluded) {
        selected[position] = 1;
        return true;
      }
    }
    return push(candidates, {r, position, code});
  }

  bool discover(size_t position, unsigned ref) noexcept {
    outside[outside.size() - 1] = uint8_t(ref);
    for (size_t r = tree.regions.size(); r-- > 0;) {
      const auto [begin, count] = tree.regions[r];
      if (count < 2 || count > 5) return invalid(r);
      if (!work.take(count)) return false;
      if (count > 2 && !propose(r, position)) return false;
      if (selected[position]) return true;
      for (size_t j = 0; j < count; ++j) {
        const auto child = tree.children[begin + j];
        if (child < tree.tips) continue;
        auto& dst = outside[child - tree.tips];
        if (count == 2) {
          const auto x = outside[r], y = inside[tree.children[begin + 1 - j]];
          dst = uint8_t((x & y) ? (x & y) : (x | y));
        } else {
          if (!work.take(15 + count)) return false;
          unsigned allowed = hits[outside[r]];
          for (size_t k = 0; k < count; ++k)
            if (k != j) allowed &= hits[inside[tree.children[begin + k]]];
          uint64_t unused{};
          dst = uint8_t(fold(allowed, unused));
        }
      }
    }
    return true;
  }

  bool chart() noexcept {
    if (!work.take(2 * candidates.size())) return false;
    for (auto s : candidates)
      if (!selected[s.position]) present[s.region] |= 1u << s.code;
    for (auto s : candidates) {
      for (auto p = present[s.region]; p; p &= p - 1) {
        if (!work.take()) return false;
        const auto other = unsigned(__builtin_ctz(p));
        if ((s.code & other) && (s.code & ~other) && (other & ~s.code)) {
          selected[s.position] = 1;
          break;
        }
      }
    }
    projection_step step{};
    buffer<topology_bound_column> columns{memory, true};
    if (!work.take(selected.size())) return false;
    for (size_t j = 0; j < selected.size(); ++j) {
      if (!selected[j]) continue;
      const auto s = report.active[j];
      if (!push(columns, input.columns[s]) || !push(result.sites, s + 1) || !add(step.floor, floors[j]))
        return false;
    }
    if (columns.empty()) return true;
    step.count = columns.size();
    const auto remaining = result.bound - step.floor;
    const auto cutoff = ceiling - remaining;
    const symbolic_masks required{tree.masks.data(), tree.regions.size() - 1};
    const auto mark = math.checkpoint(), start = work.used;
    multiset_result partial{};
    if (!multiset_chart({columns.data(), columns.size(), input.leaves}, required, cutoff, math, memory,
                        work, partial, err, forbidden))
      return false;
    if (!partial.count.count && cutoff == UINT64_MAX)
      return fail(err, errc::overflow, cutoff, "projection cutoff overflow");
    step.lower = partial.count.count ? partial.score : cutoff + 1;
    if (step.lower < step.floor) return invalid(step.lower);
    step.joins = partial.joins;
    if (!math.rewind(mark)) return false;
    step.work = work.used - start;
    result.charts = 1;
    result.joins = step.joins;
    return push(result.steps, step) && add(result.bound, step.lower - step.floor);
  }

  bool run() noexcept {
    const auto start = work.used;
    if (!prepare()) return false;
    result.constant = report.constant;
    for (size_t j = 0; j < report.active.size(); ++j) {
      const auto s = report.active[j];
      if (s >= input.sites || (j && s <= report.active[j - 1])) return invalid(s);
      const auto& col = input.columns[s];
      uint64_t cost{};
      bool forced{};
      if (!price(col, cost, forced) || !add(result.singles, cost)) return false;
      if (joint) {
        floors[j] = cost;
        if (!forced && !discover(j, col.reference_mask)) return false;
      }
    }
    result.bound = result.constant;
    if (!add(result.bound, result.singles)) return false;
    if (joint && result.bound <= ceiling && !chart()) return false;
    result.eliminated = result.bound > ceiling;
    result.work = work.used - start;
    return work.take(0);
  }
};

}  // namespace

bool project_partition(topology_bound_input input, const symbolic_result& tree, symbolic_masks forbidden,
                       const profile_report& report, uint64_t ceiling, family_math& math,
                       memory_budget& memory, topology_bound_meter& work, projection_result& out,
                       error& err) noexcept {
  projector p{input, tree, forbidden, report, ceiling, math, memory, work, err};
  if (!p.run()) return false;
  out = static_cast<projection_result&&>(p.result);
  return true;
}

}  // namespace matsen::family
