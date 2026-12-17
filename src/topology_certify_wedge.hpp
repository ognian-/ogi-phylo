#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {
struct wedge_report {
  uint64_t hubs{}, checked{}, offered{};
};

// Pair co-occurrence in previously checked projection and shape supports
// suggests triples. The original columns and UA determine their debits.
// No history or fitted price is used to justify a published inequality.
bool discover_wedges(topology_bound_input input, const double* prices, size_t columns,
                     const wide_recipe& rows, const topology_weighted_bank& weights, uint64_t pass,
                     uint64_t checks, uint64_t limit, memory_budget&, topology_bound_meter&,
                     wide_recipe& out, wedge_report&, error&) noexcept;
} // namespace matsen::larch3::topology_receipt_detail
