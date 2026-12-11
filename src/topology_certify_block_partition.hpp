#pragma once

#include <larch3/topology_certify.hpp>

namespace matsen {

// The optional score view has one entry per original column. Scores order
// proposals only. The caller verifies the resulting blocks independently.
bool propose_topology_blocks(topology_bound_input, uint64_t schedule,
                            const uint64_t* optional_original_witness_scores,
                            memory_budget&, topology_bound_meter&,
                            buffer<topology_projected_block>&, error&) noexcept;

struct topology_repartition_report {
  uint64_t initial_lower{}, lower{}, screened{}, scored{}, swaps{}, merges{}, cycles{}, rounds{};
  bool available{}, complete{};
};

// Improves the disjoint column floor on a bounded deterministic menu.
// Unlisted original columns keep their singleton floors. A cap leaves the
// last independently counted, nonoverlapping blocks in owned_blocks.
bool refine_topology_partition(topology_bound_input, const uint64_t* optional_original_witness_scores,
                               memory_budget&, topology_bound_meter&,
                               buffer<topology_projected_block>& owned_blocks,
                               topology_repartition_report&, error&) noexcept;

} // namespace matsen
