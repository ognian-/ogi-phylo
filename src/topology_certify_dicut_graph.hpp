#pragma once

#include "topology_certify_dicut.hpp"

namespace matsen::dicut_detail {

inline constexpr unsigned none = UINT32_MAX;
struct vertex { uint64_t word{}; unsigned head{none}; };
struct arc { unsigned to{}, next{}; };

// On a complete observed product only. The first projection.rows.size()
// nodes are the terminals. A reduced subproblem can supply an attainable
// upper cost for stopping ascent. Lower proofs always use the full arcs.
bool reduce_graph(const topology_counted_block&, const buffer<vertex>&, const buffer<arc>&,
                  memory_budget&, topology_bound_meter&, dicut_search_report&, error&) noexcept;

} // namespace matsen::dicut_detail
