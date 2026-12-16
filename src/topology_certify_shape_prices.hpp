#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen {

// Number of rooted binary trees on 4..7 named tips, zero for other sizes.
size_t shape_count(size_t n) noexcept;

// Input columns have already passed initialize_topology_weighted (concrete
// DNA and canonical sparse ranks). The projection uses strictly increasing
// named ranks (zero-based) and original site numbers (one-based, 1..64 sites).
// prices[i * shape_count(n) + t] is the excess on tree t over the distinct
// state floor WITHIN this projection. Both costs include the reference UA.
// The same tree order applies to every site, including across calls.
// Failure leaves prices empty.
bool shape_site_prices(topology_bound_input input, const uint64_t* tips, size_t n,
                       const uint64_t* sites, size_t count, memory_budget&, topology_bound_meter&,
                       buffer<uint8_t>& prices, error&) noexcept;

} // namespace matsen
