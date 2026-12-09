#pragma once

#include <larch3/topology_certify.hpp>

namespace matsen {

// Recount the actual charged differences on a checked literal tree. Seal
// `scores` only after the sum matches the certified TOTAL.
bool score_topology_block_literal(const graph&, uint64_t expected_total, memory_budget&,
                                  topology_bound_meter&, buffer<uint64_t>& scores, error&) noexcept;

// Independently rescore the checked Source derivation and pin. The stored
// internal assignments on the Source are immaterial to free-label scoring.
bool score_topology_block_selection(const graph&, topology_bound_input, const uint64_t* named_ids,
                                    const topology_attainment_choice*, size_t, const topology_attainment&,
                                    memory_budget&, topology_bound_meter&, buffer<uint64_t>& scores, error&) noexcept;

} // namespace matsen
