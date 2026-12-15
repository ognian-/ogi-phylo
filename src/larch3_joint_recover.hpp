#pragma once

#include "topology_certify_refinement.hpp"

namespace matsen { struct graph; }

namespace matsen::larch3 {

// Original named ranks occupy [0, leaves). Join i is assigned leaves+i.
// The final root is joined to the fixed reference UA during materialization.
using joint_recovery_join = topology_certify_detail::topology_refinement_join;

// Already checked Source and sparse intake. Recompute the assignment and
// require both the score and actual UA before publishing the literal.
bool save_joint_traceback(const graph&, const buffer<uint64_t>&, topology_bound_input,
                          const buffer<joint_recovery_join>&, uint64_t target, uint64_t actual_ua,
                          const char* path, memory_budget&, topology_bound_meter&, error&) noexcept;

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
