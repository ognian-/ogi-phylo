#pragma once

#include "topology_certify_hybrid_rows.hpp"

namespace matsen {

// The weighted slate must already be verified. Use two unconditional
// unweighted projections and charge each shared coordinate twice.
bool append_hybrid_cycle(topology_bound_input, const topology_weighted_bank&, hybrid_label owners,
                         uint64_t bonus, memory_budget&, topology_bound_meter&,
                         buffer<hybrid_coefficient>&, uint64_t& rhs, error&) noexcept;

// Triple terms are the canonical pair list (a,b), (a,c), a < b < c.
// The premises have the same requirements as for a pair. Count all
// occurrences of each site and bound the bonus by binary nullity.
bool append_hybrid_triple(topology_bound_input, const topology_weighted_bank&,
                          hybrid_label ab, hybrid_label ac, uint64_t bonus, memory_budget&,
                          topology_bound_meter&, buffer<hybrid_coefficient>&, uint64_t& rhs,
                          error&) noexcept;

// A repeated center and two ordered, distinct partner IDs. The center
// itself need not have the smallest ordinal.
bool append_hybrid_center(topology_bound_input, const topology_weighted_bank&,
                          hybrid_label ab, hybrid_label ac, uint64_t bonus, memory_budget&,
                          topology_bound_meter&, buffer<hybrid_coefficient>&, uint64_t& rhs,
                          error&) noexcept;

// A repeated center and two partners. The index is the sum of the two
// cycle ranks, one of which must be one.
bool append_hybrid_fiber(topology_bound_input, const topology_weighted_bank&,
                         hybrid_label ab, hybrid_label ac, uint64_t rank_sum, memory_budget&,
                         topology_bound_meter&, buffer<hybrid_coefficient>&, uint64_t& rhs,
                         error&) noexcept;

// Internal incidence kernel. Order contains valid row IDs into the packed
// matrix, each of ceil(width / 64) words with unused high bits zero.
bool check_hybrid_nullity(buffer<uint64_t>& matrix, buffer<uint64_t>& order, size_t width,
                           uint64_t debit, memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen
