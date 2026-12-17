#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

// Derive named, replayable shared-topology cuts from the current site prices.
// A successful scan can be empty. Failure clears the proposal batch. Only
// exact hybrid materialization and packing replay can grant proof credit.
bool discover_adaptive(topology_bound_input, const double* prices, size_t columns, uint64_t limit,
                       uint64_t pass, memory_budget&, topology_bound_meter&, wide_recipe&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
