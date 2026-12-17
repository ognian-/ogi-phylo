#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct guard_report {
  uint64_t guards{}, cores{}, hits{}, offered{}, states{}, truncated{};
  uint64_t anchors{}, priority_pairs{};
};

// Search one- and two-site cores extended by a laminar family of binary
// guards. Prices are advisory site excesses. The returned full-terminal
// diversity projections require ordinary checked row reconstruction.
// Optional mutation_counts gives one raw incumbent count per original
// site, including UA. It orders pair probes only and supplies no debit.
// With preserve_completed, a private work_limit stop can return true
// with completed proposals, a stopped meter and increased truncated.
// Deadline, cancellation and allocation failures always discard the batch.
bool discover_guards(topology_bound_input input, const double* prices, size_t columns, uint64_t pass,
                     uint64_t limit, memory_budget&, topology_bound_meter&, wide_recipe& batch,
                     guard_report&, error&, const uint64_t* mutation_counts = nullptr,
                     bool preserve_completed = false) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
