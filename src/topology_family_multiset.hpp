#pragma once

#include "topology_family_symbolic.hpp"

namespace matsen::family {

struct multiset_result {
  // score == UINT64_MAX and count == 0 when no refinement meets upper.
  // active counts original columns, including repeated informative sites.
  // cells counts nonempty submultisets, profiles counts their stored rows.
  uint64_t score{UINT64_MAX}, constant{}, active{}, max_types{}, max_cells{}, cells{}, profiles{}, joins{};
  natural count{};
};

// Exact minimum and number of named, unordered rooted binary refinements
// of one hierarchy, with an inclusive score cutoff and a fixed unary UA.
bool multiset_chart(topology_bound_input, symbolic_masks required, uint64_t upper, family_math&,
                    memory_budget&, topology_bound_meter&, multiset_result&, error&) noexcept;

}  // namespace matsen::family
