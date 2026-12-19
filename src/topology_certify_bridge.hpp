#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct bridge_report {
  uint64_t pairs{}, triples{}, weighted{}, four{};
  bool truncated{};
  uint64_t contrasts{}, near{};
  uint64_t edges{}, rare{}, anchors{}, wedges{}, facets{}, alternate{}, consensus{}, finalists{};
  uint64_t candidates{}, five{}, six{};
};

// The contrast and guard menus compare against a checked prior and
// retain some near misses. The star menu seeks strict violations on
// sparse triples and panels with a common alternate tip and one
// private alternate tip per member, up to six sites. Larger panels
// require fractional prices on every member, triples on at least one.
// The repeated menu searches a restricted input for all short wedges
// including slack ones. The weighted menu reserves additional slots for
// pairs before growing shared triples. Keep site ordinals intact when
// masking columns.
enum class bridge_menu : uint8_t { standard, contrasts, extensions, stars, repeated, weighted };

// Separate against one price vector in original site order. All recipes
// carry actual named tip ranks. Only exact materialization by build_hybrid_rows
// and joint packing replay can grant credit. Failure leaves an empty batch.
// Streaming reserves work for emission and may return complete proposals
// from truncated, rotating sweeps. With an existing bank, split the winners
// by binary contrast and reserve slots for tight and mildly slack offers.
// The optional projection sweep requires a bank, focuses on strict pair
// and triple violations and spreads the wedge budget across contrasts.
// Supplying live site prices alongside the projection prices activates a
// triple-only sweep with separate slots for rare and tight incident pairs.
// The optional weighted scratch bank starts with positive block excess
// floors only. Repeated numerical sweeps append candidate rows there.
// Scratch masses are never treated as proof weights.
// It makes no claim of separation closure.
bool discover_bridge(topology_bound_input, const double *prices, size_t columns, uint64_t cap, uint64_t pass,
                     memory_budget &, topology_bound_meter &, wide_recipe &, bridge_report &,
                     error &, bool streaming = false, const hybrid_bank* prior = nullptr,
                     bool projections = false, const buffer<double>* live = nullptr,
                     bridge_menu menu = bridge_menu::standard, hybrid_bank* scratch = nullptr) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
