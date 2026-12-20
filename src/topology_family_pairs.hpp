#pragma once

#include "topology_family_symbolic.hpp"
#include "topology_family_target.hpp"

namespace matsen::family {

struct pair_mass {
  joint_pair pair{};
  natural branch[4]{}, largest{}, smallest{};
};
struct pair_ranking {
  buffer<joint_pair> selected;
  buffer<pair_mass> rows;
  size_t candidates{};
  explicit pair_ranking(memory_budget& m) noexcept : selected{m}, rows{m} {}
};

// Conditions are one-based unresolved representative coordinates from
// joint(). Use exactly the residual binary language for every branch.
bool rank_pairs(topology_bound_input, const joint_state&, symbolic_masks required,
                symbolic_masks banned, natural total, size_t limit, family_math&,
                memory_budget&, topology_bound_meter&, pair_ranking&, error&) noexcept;

}  // namespace matsen::family
