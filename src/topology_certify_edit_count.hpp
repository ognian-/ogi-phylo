#pragma once

#include "topology_certify_block_count.hpp"

namespace matsen {

// Price an edited support by Hamming-one edges and Hamming-two bridges
// on a small projected alphabet. Verification uses count_topology_block.
bool count_topology_edit(topology_bound_input, const uint64_t* sites, size_t count,
                         memory_budget&, topology_bound_meter&, topology_counted_block&,
                         error&) noexcept;

// A pair or triple needs the named incidence columns only. The operand
// has already had its own projection bound checked separately.
bool project_topology_edit(topology_bound_input, const uint64_t* sites, size_t count,
                           memory_budget&, topology_bound_meter&, topology_counted_block&,
                           error&) noexcept;

} // namespace matsen
