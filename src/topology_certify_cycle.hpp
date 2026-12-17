#pragma once

#include "topology_certify_hybrid_rows.hpp"

namespace matsen {

// The weighted slate must already be verified. Use two unconditional
// unweighted projections and charge each shared coordinate twice.
bool append_hybrid_cycle(topology_bound_input, const topology_weighted_bank&, hybrid_label owners,
                         uint64_t bonus, memory_budget&, topology_bound_meter&,
                         buffer<hybrid_coefficient>&, uint64_t& rhs, error&) noexcept;

} // namespace matsen
