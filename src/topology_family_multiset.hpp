#pragma once

#include "topology_family_symbolic.hpp"

namespace matsen::family {

struct multiset_result {
  // score == UINT64_MAX and count == 0 when no refinement meets upper.
  // active counts original columns, including repeated informative sites.
  // cells counts nonempty submultisets, profiles counts their stored rows.
  // pruned counts distinct submultisets skipped due to forbidden clades.
  uint64_t score{UINT64_MAX}, constant{}, active{}, max_types{}, max_cells{}, cells{}, profiles{}, joins{};
  uint64_t pruned{};
  natural count{};
};

// Exact minimum and number of named, unordered rooted binary refinements
// of one hierarchy, with an inclusive score cutoff and a fixed unary UA.
// Forbidden proper nontrivial clades may overlap or repeat. Forbidding
// a required clade rules out every refinement.
bool multiset_chart(topology_bound_input, symbolic_masks required, uint64_t upper, family_math&,
                    memory_budget&, topology_bound_meter&, multiset_result&, error&,
                    symbolic_masks forbidden = {}) noexcept;

}  // namespace matsen::family
