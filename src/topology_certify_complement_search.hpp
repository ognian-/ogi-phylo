#pragma once

#include "topology_certify_counter.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct complement_report {
  // survivor_hits counts distinct viable full assignments hit this pass.
  uint64_t operands{}, pairs{}, triples{}, cycles_kept{}, triples_kept{}, survivor_hits{};
};

// Price observed pairs and triples against fractional site prices and any
// live integer challengers. Inputs are already verified primitives. A new
// operand beyond the original weight bank refers to an earlier projection
// primitive by adding the weight count to its ordinal. The emitter maps it
// to an ordinary weighted premise. No tentative row grants proof credit.
// Failure leaves both recipe lengths unchanged. The caller shifts cut picks.
bool separate_complements(topology_bound_input, const topology_weighted_bank&, const hybrid_repack&,
                          const counter_points&, wide_recipe&, uint64_t pass, size_t limit,
                          complement_report&, memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
