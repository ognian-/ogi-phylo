#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct conflict_report {
  uint64_t probes{}, pairs{}, triangles{}, duplicates{};
};

// Append to an already checked recipe. The caller must shift old cut
// selections by the increase in primitive count. On failure the original
// contents and ordinals are preserved and the report is empty. The cap
// applies separately to direct pairs and triangles (up to 4 * cap new q
// rows). Prices guide search only. Replay must reprice every projection.
bool discover_conflicts(topology_bound_input input, const double* prices, size_t columns, uint64_t cap,
                        uint64_t pass, memory_budget&, topology_bound_meter&, wide_recipe&, conflict_report&,
                        error&, const hybrid_packing* packing = nullptr) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
