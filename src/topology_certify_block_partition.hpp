#pragma once

#include <larch3/topology_certify.hpp>

namespace matsen {

// The optional score view has one entry per original column. Scores order
// proposals only. The caller verifies the resulting blocks independently.
bool propose_topology_blocks(topology_bound_input, uint64_t schedule,
                            const uint64_t* optional_original_witness_scores,
                            memory_budget&, topology_bound_meter&,
                            buffer<topology_projected_block>&, error&) noexcept;

} // namespace matsen
