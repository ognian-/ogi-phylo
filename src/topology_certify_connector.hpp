#pragma once

#include "topology_certify_refinement.hpp"
#include <larch3/topology_certify.hpp>

namespace matsen::topology_certify_detail {

inline constexpr size_t steiner_terminal_limit = 9, steiner_vertex_limit = 4096,
                        steiner_cell_limit = 1u << 20;

// Exact Steiner pricing is optional during discovery. Replaying a receipt
// that claims it requires a resource stop if the table cannot fit.
bool evaluate_topology_connectors(topology_bound_input, const uint8_t* included, memory_budget&,
                                  topology_bound_meter&, buffer<uint64_t>& packing,
                                  topology_connector_report&, bool require_steiner, error&) noexcept;

// Full original coordinates only. Produces a named binary topology in the
// same postorder format as the refinement chart, without ancestral labels.
bool trace_topology_connector(topology_bound_input, uint64_t target, memory_budget&,
                              topology_bound_meter&, buffer<topology_refinement_join>&,
                              bool& traced, error&) noexcept;

} // namespace matsen::topology_certify_detail
