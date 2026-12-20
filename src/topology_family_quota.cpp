#include "topology_family_quota.hpp"

#include "topology_certify_conflict.hpp"

namespace matsen::family {
namespace {

using topology_bound_detail::partition;
using topology_certify_detail::conflict_basis;

unsigned population(unsigned x) noexcept { return unsigned(__builtin_popcount(x)); }
bool singleton(unsigned x) noexcept { return x && !(x & (x - 1)); }

// When entered from state x a branch pays at least base + [x outside states].
// The stem belongs to this branch. All base sums below involve disjoint
// terminal sets and are bounded by tips + 1, including the fixed UA.
struct message {
  uint64_t base{};
  unsigned states{};
};

struct junction {
  uint64_t base{};
  size_t miss[16]{}; // Number of incident messages disjoint from each palette.

  void add(message x, unsigned all) noexcept {
    base += x.base;
    const auto complement = all ^ x.states;
    for (auto p = complement; p; p = (p - 1) & complement) ++miss[p];
  }

  // Put a terminal in its cheapest state on each branch. If the
  // touching vertex is outside that set, one change is available from
  // the branch's lower bound to reach the terminal. Thus a connected
  // realization visits a palette hitting every set and spends at least
  // |palette|-1 above the bases. Tying palettes contribute all their states.
  // Omit one incident edge to compute the message back down that edge.
  message summarize(unsigned all, message omit = {}) const noexcept {
    unsigned best = 5, states = 0;
    for (unsigned p = 1; p <= all; ++p) {
      if (miss[p] != size_t(omit.states && !(p & omit.states))) continue;
      const auto count = population(p);
      if (count < best) {
        best = count;
        states = 0;
      }
      if (count == best) states |= p;
    }
    return {base - omit.base + best - 1, states};
  }
};

struct resolver {
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  quota_result& out;
  conflict_basis basis{memory};
  buffer<uint8_t> paid{memory, true};
  symbolic_result tree{memory};
  buffer<message> inside{memory, true}, outside{memory, true};
  buffer<uint64_t> additions{memory, true};

  bool prepare(topology_bound_input input, const uint64_t* sites, size_t count, uint64_t upper) noexcept {
    if (input.leaves < 2 || input.leaves > SIZE_MAX / 2 || count > input.sites || (count && !sites))
      return fail(err, errc::invalid_graph, 0, "invalid quota basis");
    topology_bound_report prepared{};
    buffer<partition> active{memory, true};
    if (!topology_certify_detail::prepare_conflict_partitions(input, nullptr, active, basis.masks, prepared,
                                                              work, err))
      return false;
    basis.leaves = size_t(input.leaves);
    basis.state_words = size_t(prepared.state_words);
    if (!work.take(input.sites) || !basis.site_group.resize(input.sites, err)) return false;
    for (auto& x : basis.site_group) x = UINT64_MAX;
    if (!topology_certify_detail::group_conflict_partitions(active.data(), active.size(), basis, memory, work,
                                                            err) ||
        !work.take(basis.groups.size()) || !paid.resize(basis.groups.size(), err))
      return false;
    uint64_t budget = prepared.distinct_floor;
    for (size_t j = 0; j < count; ++j) {
      if (!work.take()) return false;
      const auto site = sites[j];
      if (!site || site > input.sites) return fail(err, errc::invalid_graph, site, "invalid paid quota site");
      const auto i = basis.site_group[site - 1];
      if (i >= paid.size() || basis.groups[i].site != site || paid[i])
        return fail(err, errc::invalid_graph, site, "expected distinct paid quota representatives");
      paid[i] = 1;
      if (!checked_add(budget, basis.capacities[i], budget))
        return fail(err, errc::overflow, site, "quota total overflow");
    }
    return budget == upper ||
           fail(err, errc::invalid_graph, 0, "pattern quotas do not sum to the witness score");
  }

  bool build(symbolic_masks required, symbolic_masks extra) noexcept {
    const auto mark = math.checkpoint();
    if (!symbolic(basis.leaves, &required, 1, extra, math, memory, work, tree, err) || !math.rewind(mark))
      return false;
    if (tree.regions.empty()) {
      // An individually valid set of premises with crossing new requirements
      // admits no refinements attaining this cover.
      out.impossible = true;
      return true;
    }
    const size_t nodes = tree.tips + tree.regions.size();
    return work.take(nodes) && inside.resize(nodes, err) && work.take(tree.regions.size()) &&
           outside.resize(tree.regions.size(), err);
  }

  // Exact score on the multifurcating hierarchy. For a common state
  // at this node, each child votes for every state in its Fitch set.
  // Fixing the most popular state pays one for each child missing it.
  bool star(const partition& site, uint64_t& score) noexcept {
    unsigned ref = 0;
    for (unsigned k = 0; k < site.count; ++k) {
      const auto* row = site.states + k * basis.state_words;
      if (!work.take(basis.state_words)) return false;
      const auto flag = 1u << k;
      for (size_t w = 0; w < basis.state_words; ++w) {
        for (auto bits = row[w]; bits; bits &= bits - 1) {
          if (!work.take()) return false;
          const size_t tip = 64 * w + size_t(__builtin_ctzll(bits));
          if (tip == tree.tips)
            ref = flag;
          else
            inside[tip] = {0, flag};
        }
      }
    }
    for (size_t r = 0; r < tree.regions.size(); ++r) {
      const auto node = tree.regions[r];
      uint64_t sum = 0;
      size_t counts[4]{}, best = 0;
      for (size_t j = 0; j < node.count; ++j) {
        if (!work.take(site.count)) return false;
        const auto x = inside[tree.children[node.begin + j]];
        sum += x.base;
        for (unsigned k = 0; k < site.count; ++k)
          if ((x.states & (1u << k)) && ++counts[k] > best) best = counts[k];
      }
      unsigned winners = 0;
      for (unsigned k = 0; k < site.count; ++k)
        if (counts[k] == best) winners |= 1u << k;
      inside[tree.tips + r] = {sum + (node.count - best), winners};
    }
    const auto root = inside[inside.size() - 1];
    score = root.base + !(root.states & ref);
    outside[tree.regions.size() - 1] = {0, ref};
    return true;
  }

  // When the relaxed node must spend exactly one change, its palette
  // may uniquely specify an edge. Both endpoints must occur. If each
  // incident set meets that palette in a singleton, the edge separates
  // the two prescribed classes of branches. Orient it away from the UA.
  bool force(symbolic_region node, unsigned palette, unsigned exterior) noexcept {
    const auto root = exterior & palette;
    if (!singleton(root)) return true;
    size_t selected = 0;
    for (size_t j = 0; j < node.count; ++j) {
      if (!work.take()) return false;
      const auto color = inside[tree.children[node.begin + j]].states & palette;
      if (!singleton(color)) return true;
      selected += color != root;
    }
    // A cut on an existing branch brings no new information.
    if (selected < 2 || selected == node.count) return true;
    const auto begin = additions.size();
    for (size_t w = 0; w < tree.words; ++w) {
      if (!work.take() || (additions.size() == additions.capacity() && !work.take(additions.size())) ||
          !additions.push(0, err))
        return false;
    }
    for (size_t j = 0; j < node.count; ++j) {
      if (!work.take()) return false;
      const auto id = tree.children[node.begin + j];
      if (inside[id].states & root) continue;
      if (id < tree.tips)
        additions[begin + id / 64] |= uint64_t{1} << (id % 64);
      else {
        const auto start = (id - tree.tips) * tree.words;
        if (!work.take(tree.words)) return false;
        for (size_t w = 0; w < tree.words; ++w) additions[begin + w] |= tree.masks[start + w];
      }
    }
    return true;
  }

  bool palettes(unsigned states, uint64_t quota) noexcept {
    const auto all = (1u << states) - 1;
    // Replace the exact star messages with relaxed ones from the tips up.
    for (size_t r = 0; r < tree.regions.size(); ++r) {
      const auto node = tree.regions[r];
      junction row{};
      for (size_t j = 0; j < node.count; ++j) {
        if (!work.take(all)) return false;
        row.add(inside[tree.children[node.begin + j]], all);
      }
      if (!work.take(all)) return false;
      inside[tree.tips + r] = row.summarize(all);
    }
    // The opposite direction starts at the fixed UA. One leave-one-out
    // summary for each internal child suffices even at a wide junction.
    for (size_t r = tree.regions.size(); r-- > 0;) {
      const auto node = tree.regions[r];
      junction row{};
      if (!work.take(all)) return false;
      row.add(outside[r], all);
      for (size_t j = 0; j < node.count; ++j) {
        if (!work.take(all)) return false;
        row.add(inside[tree.children[node.begin + j]], all);
      }
      if (!work.take(all)) return false;
      const auto lower = row.summarize(all);
      if (lower.base > quota) {
        out.impossible = true;
        return true;
      }
      if (node.count > 2 && lower.base == quota && lower.base - row.base == 1 &&
          population(lower.states) == 2 && !force(node, lower.states, outside[r].states))
        return false;
      for (size_t j = 0; j < node.count; ++j) {
        if (!work.take()) return false;
        const auto child = tree.children[node.begin + j];
        if (child < tree.tips) continue;
        if (!work.take(all)) return false;
        outside[child - tree.tips] = row.summarize(all, inside[child]);
      }
    }
    return true;
  }

  bool run(topology_bound_input input, symbolic_masks required, const uint64_t* sites, size_t count,
           uint64_t upper) noexcept {
    if (!work.take(0) || !prepare(input, sites, count, upper) || !build(required, {})) return false;
    for (;;) {
      additions.clear();
      out.star_score = 0;
      for (size_t i = 0; i < basis.groups.size(); ++i) {
        if (!work.take()) return false;
        const auto& group = basis.groups[i];
        const uint64_t quota = group.count - 1 + paid[i];
        uint64_t value{}, fee{};
        if (!star(group, value)) return false;
        // Every resolution can copy the state of the multifurcation.
        // Overachieving even one quota rules this cover out. Ties need
        // no further analysis. Only a higher price requires a split.
        if (value < quota) {
          out.impossible = true;
          return true;
        }
        if (!checked_mul(value, basis.capacities[i], fee) ||
            !checked_add(out.star_score, fee, out.star_score))
          return fail(err, errc::overflow, group.site, "quota star score overflow");
        if (value > quota && !palettes(group.count, quota)) return false;
        if (out.impossible) return true;
      }
      if (additions.empty()) break;
      const auto previous = tree.regions.size();
      if (!build({tree.masks.data(), previous - 1}, {additions.data(), additions.size() / tree.words}))
        return false;
      if (out.impossible) return true;
      if (tree.regions.size() <= previous)
        return fail(err, errc::invalid_graph, previous, "quota round added no clade");
      ++out.rounds;
    }
    if (!work.take(0) || !tree.masks.resize(tree.masks.size() - tree.words, err)) return false;
    out.masks = static_cast<buffer<uint64_t>&&>(tree.masks);
    return true;
  }
};

} // namespace

bool resolve_quota(topology_bound_input input, symbolic_masks required, const uint64_t* paid_sites,
                   size_t paid_count, uint64_t upper, family_math& math, memory_budget& memory,
                   topology_bound_meter& work, quota_result& out, error& err) noexcept {
  quota_result result{memory};
  resolver solve{math, memory, work, err, result};
  if (!solve.run(input, required, paid_sites, paid_count, upper)) return false;
  out = static_cast<quota_result&&>(result);
  return true;
}

} // namespace matsen::family
