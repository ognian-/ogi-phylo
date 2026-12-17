#pragma once

#include "topology_certify_hybrid_rows.hpp"

namespace matsen {

// The terms repeat one verified projection ID with an ordered multiset
// of one-based sites, each appearing once or twice. At equality the projection allows at most
// one unobserved genotype. The index is a conditional excess on that subset.
bool append_hybrid_hidden(topology_bound_input, const topology_weighted_bank&,
                          const hybrid_label*, size_t count, uint64_t bonus,
                          memory_budget&, topology_bound_meter&, buffer<hybrid_coefficient>&,
                          uint64_t& rhs, error&) noexcept;

} // namespace matsen
