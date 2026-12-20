#pragma once

#include "topology_family.hpp"

namespace matsen::family {

// One entry per original column. A finite entry is the exact score on
// every refinement of required, including its attachment to the fixed UA.
// UINT64_MAX leaves the character active in the joint chart.
bool invariant_sites(topology_bound_input input, const buffer<forced_clade>& required,
                     memory_budget&, topology_bound_meter&, buffer<uint64_t>& constants, error&) noexcept;

}  // namespace matsen::family
