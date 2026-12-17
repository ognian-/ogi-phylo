#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct bridge_report {
  uint64_t pairs{}, triples{}, weighted{}, four{};
  bool truncated{};
};

// Separate against one price vector in original site order. All recipes
// carry actual named tip ranks. Only exact materialization by build_hybrid_rows
// and joint packing replay can grant credit. Failure leaves an empty batch.
// Streaming reserves work for emission and may return complete proposals
// from truncated, rotating sweeps. It makes no claim of separation closure.
bool discover_bridge(topology_bound_input, const double *prices, size_t columns, uint64_t cap, uint64_t pass,
                     memory_budget &, topology_bound_meter &, wide_recipe &, bridge_report &,
                     error &, bool streaming = false) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
