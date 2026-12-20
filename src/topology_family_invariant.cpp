#include "topology_family_invariant.hpp"

namespace matsen::family {
namespace {

using mask = __uint128_t;
constexpr size_t none = __SIZE_MAX__;

unsigned population(mask x) noexcept {
  return unsigned(__builtin_popcountll(uint64_t(x)) + __builtin_popcountll(uint64_t(x >> 64)));
}

// A message at incoming parent state x is base + [x absent from states].
// The stem belongs to this subtree. Even with the UA, all scores and
// sums over disjoint children of one character are at most 127.
struct message {
  unsigned base{}, states{};
  unsigned at(unsigned x) const noexcept { return base + !(states & x); }
};
struct region {
  mask tips{}, direct{};
  size_t child{none}, sibling{none};
  message lower{}, star{};
};

bool hierarchy(mask full, const buffer<forced_clade>& required, buffer<region>& tree,
               topology_bound_meter& work, error& err) noexcept {
  if (!work.take(required.size() + 1) || !tree.resize(required.size() + 1, err)) return false;
  // Numeric order is a postorder for any laminar set of clades.
  for (size_t i = 0; i < required.size(); ++i) {
    if (!work.take(i + 1)) return false;
    const auto x = (mask{required[i].high} << 64) | required[i].mask;
    if (population(x) < 2 || x >= full)
      return fail(err, errc::invalid_graph, i, "expected a proper invariant-site clade");
    size_t j = i;
    while (j && tree[j - 1].tips > x) {
      tree[j] = tree[j - 1];
      --j;
    }
    if (j && tree[j - 1].tips == x)
      return fail(err, errc::invalid_graph, i, "duplicate invariant-site clade");
    tree[j] = {x, x};
  }
  tree[required.size()] = {full, full};
  for (size_t i = 0; i < required.size(); ++i) {
    auto& node = tree[i];
    for (size_t j = i + 1; j < tree.size(); ++j) {
      if (!work.take()) return false;
      auto& parent = tree[j];
      if (!(node.tips & parent.tips)) continue;
      if (node.tips & ~parent.direct)
        return fail(err, errc::invalid_graph, i, "crossing invariant-site clades");
      parent.direct ^= node.tips;
      node.sibling = parent.child;
      parent.child = i;
      break;
    }
  }
  return true;
}

bool price(const topology_bound_column& col, size_t site, uint64_t tips, mask full, buffer<region>& tree,
           topology_bound_meter& work, uint64_t& value, error& err) noexcept {
  const auto concrete = [](unsigned x) noexcept { return x && x <= 8 && !(x & (x - 1)); };
  if (!concrete(col.reference_mask) || col.size > tips || (col.size && !col.deviations))
    return fail(err, errc::invalid_graph, site, "invalid invariant-site observations");
  if (!work.take(1 + col.size)) return false;
  mask observations[4]{};
  const auto ref = unsigned(__builtin_ctz(unsigned(col.reference_mask)));
  observations[ref] = full;
  unsigned occupied = col.reference_mask;
  for (size_t i = 0; i < col.size; ++i) {
    const auto& d = col.deviations[i];
    if (d.leaf >= tips || (i && d.leaf <= col.deviations[i - 1].leaf) || !concrete(d.mask) ||
        d.mask == col.reference_mask)
      return fail(err, errc::invalid_graph, site, "invalid invariant-site deviation");
    const auto bit = mask{1} << d.leaf;
    observations[ref] ^= bit;
    observations[__builtin_ctz(unsigned(d.mask))] |= bit;
    occupied |= d.mask;
  }

  // With at most one repeated state (including the UA), all internal
  // vertices may take that state and only singleton tips pay a change.
  unsigned repeated = 0;
  for (unsigned k = 0; k < 4; ++k)
    repeated += population(observations[k]) + unsigned(k == ref) >= 2;
  if (repeated <= 1) {
    value = unsigned(__builtin_popcount(occupied)) - 1;
    return true;
  }

  for (auto& node : tree) {
    if (!work.take(4)) return false;
    unsigned required = 0, votes[4]{}, arity = 0;
    for (unsigned k = 0; k < 4; ++k) {
      votes[k] = population(node.direct & observations[k]);
      arity += votes[k];
      if (votes[k]) required |= 1u << k;
    }
    unsigned blocked = 0, lower = 0, star = 0;
    for (size_t i = node.child; i != none; i = tree[i].sibling) {
      const auto& child = tree[i];
      if (!work.take(4)) return false;
      ++arity;
      lower += child.lower.base;
      star += child.star.base;
      for (unsigned k = 0; k < 4; ++k) votes[k] += (child.star.states >> k) & 1u;
      // Block every palette disjoint from this child's cheapest entry states.
      const unsigned missing = occupied & ~child.lower.states;
      for (unsigned p = missing; p; p = (p - 1) & missing) {
        if (!work.take()) return false;
        blocked |= 1u << p;
      }
    }

    // Lower bound. In any refinement each child stem whose incident
    // state misses the child's message pays for an extension to one of
    // its cheapest states. The resulting connected tree hits every
    // message and pays at least the number of visited states minus one.
    // The incoming state must also be visited. It costs at least one
    // more when it belongs to no minimum palette.
    unsigned best = 5, allowed = 0;
    for (unsigned p = occupied; p; p = (p - 1) & occupied) {
      if (!work.take()) return false;
      if ((required & ~p) || (blocked & (1u << p))) continue;
      const auto rank = unsigned(__builtin_popcount(p));
      if (rank < best) {
        best = rank;
        allowed = 0;
      }
      if (rank == best) allowed |= p;
    }
    node.lower = {lower + best - 1, allowed};

    // Upper bound. On the unresolved star every branch votes for
    // its preferred states. The most popular state pays the fewest
    // mismatches and can be copied to all added refinement vertices.
    unsigned most = 0, winners = 0;
    for (unsigned k = 0; k < 4; ++k) {
      if (votes[k] > most) {
        most = votes[k];
        winners = 0;
      }
      if (votes[k] == most) winners |= 1u << k;
    }
    node.star = {star + arity - most, winners};
  }
  const auto& root = tree[tree.size() - 1];
  const auto low = root.lower.at(col.reference_mask), high = root.star.at(col.reference_mask);
  if (low > high) return fail(err, errc::invalid_graph, site, "inconsistent invariant-site bounds");
  value = low == high ? uint64_t(low) : UINT64_MAX;
  return true;
}

}  // namespace

bool invariant_sites(topology_bound_input input, const buffer<forced_clade>& required,
                     memory_budget& memory, topology_bound_meter& work, buffer<uint64_t>& constants,
                     error& err) noexcept {
  if (!work.take(0)) return false;
  if (!input.leaves || (input.sites && !input.columns))
    return fail(err, errc::invalid_graph, input.leaves, "invalid invariant-site basis");
  if (input.leaves > 127)
    return fail(err, errc::unsupported, input.leaves, "invariant-site masks support at most 127 leaves");
  if (required.size() > (input.leaves > 1 ? input.leaves - 2 : 0))
    return fail(err, errc::invalid_graph, required.size(), "too many required invariant-site clades");
  const auto full = (mask{1} << input.leaves) - 1;
  buffer<region> tree{memory, true};
  buffer<uint64_t> result{memory};
  if (!hierarchy(full, required, tree, work, err) || !work.take(input.sites) ||
      !result.resize(input.sites, err))
    return false;
  for (size_t j = 0; j < input.sites; ++j)
    if (!price(input.columns[j], j + 1, input.leaves, full, tree, work, result[j], err)) return false;
  if (!work.take(0)) return false;
  constants = static_cast<buffer<uint64_t>&&>(result);
  return true;
}

}  // namespace matsen::family
