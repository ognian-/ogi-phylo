#pragma once

#include "topology_certify_refinement.hpp"

namespace matsen::larch3 {

// Original named ranks occupy [0, leaves). Join i is assigned leaves+i.
// The final root is joined to the fixed reference UA during materialization.
using joint_recovery_join = topology_certify_detail::topology_refinement_join;

bool trace_joint_refinement(topology_bound_input input, uint64_t target, const char* receipt,
                            memory_budget&, topology_bound_meter&, buffer<joint_recovery_join>&,
                            bool& traced, error&) noexcept;

// A trace only proposes a topology. Emit a new file exclusively after a
// whole original-column assignment, observation check and exact TOTAL match.
// Success with recovered=false means no applicable matching trace.
bool recover_joint_connector(const char* source_path, uint64_t target, const char* output_path,
                             memory_budget&, topology_bound_meter&, bool& recovered, error&) noexcept;
bool recover_joint_refinement(const char* source_path, uint64_t target, const char* output_path,
                              const char* receipt, memory_budget&, topology_bound_meter&,
                              bool& recovered, error&) noexcept;

} // namespace matsen::larch3
