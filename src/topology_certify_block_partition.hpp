#pragma once

#include <larch3/topology_certify.hpp>

namespace matsen {

// The optional score view has one entry per original column. Scores order
// proposals only. The caller verifies the resulting blocks independently.
// A nonzero shortlist cap limits per-step proposal scans only.
bool propose_topology_blocks(topology_bound_input, uint64_t schedule,
                            const uint64_t* optional_original_witness_scores,
                            memory_budget&, topology_bound_meter&,
                            buffer<topology_projected_block>&, error&, size_t shortlist_cap = 0) noexcept;

// Group columns with positive excess on the checked witness. Unselected
// columns retain their singleton floor in the independent block check.
bool propose_excess_blocks(topology_bound_input, const uint64_t* scores, size_t shortlist,
                           size_t width, memory_budget&, topology_bound_meter&,
                           buffer<topology_projected_block>&, error&) noexcept;

// Configured maximum width, even if a particular proposal fills no block.
size_t topology_block_schedule_width(uint64_t schedule) noexcept;

struct topology_repartition_report {
  uint64_t initial_lower{}, lower{}, screened{}, scored{}, swaps{}, merges{}, cycles{}, rounds{};
  bool available{}, complete{};
};

enum class topology_repartition_pricing : uint8_t { adaptive, counted, metric_only };

// Improves the disjoint column floor on a bounded deterministic menu.
// Unlisted original columns keep their singleton floors. A cap leaves the
// last independently counted, nonoverlapping blocks in owned_blocks.
// Count-only refinement uses the smaller exchange menu and only projected
// block counts when choosing moves. The resulting partition can still be
// strengthened independently by later proof stages.
// Metric-only pricing measures the seed and never changes its coordinates.
// It ranks proposals only. A proof must rebuild the selected partition.
bool refine_topology_partition(topology_bound_input, const uint64_t* optional_original_witness_scores,
                               memory_budget&, topology_bound_meter&,
                               buffer<topology_projected_block>& owned_blocks,
                               topology_repartition_report&, error&,
                               topology_repartition_pricing = topology_repartition_pricing::adaptive) noexcept;

} // namespace matsen
