#pragma once

#include "topology_certify_refinement.hpp"

namespace matsen::topology_certify_detail {

// Full original coordinates only. Produces a named binary topology in the
// same postorder format as the refinement chart, without ancestral labels.
bool trace_topology_connector(topology_bound_input, uint64_t target, memory_budget&,
                              topology_bound_meter&, buffer<topology_refinement_join>&,
                              bool& traced, error&) noexcept;

} // namespace matsen::topology_certify_detail
