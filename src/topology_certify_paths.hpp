#pragma once

#include "topology_certify_hybrid_rows.hpp"

namespace matsen {

// The caller has validated the original columns and replayed the weight bank.
// Reconstruct a site inequality from paths separated at tight projections.
// Optional masks restrict which paths depend on each projection.
bool append_hybrid_paths(topology_bound_input, const topology_weighted_bank&, const hybrid_label*,
                         size_t count, uint64_t site, memory_budget&, topology_bound_meter&,
                         buffer<hybrid_coefficient>&, uint64_t& rhs, error&) noexcept;

} // namespace matsen
