#pragma once

#include "topology_certify_counter.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct complement_report {
  // survivor_hits counts distinct viable full assignments hit this pass.
  uint64_t operands{}, pairs{}, triples{}, cycles_kept{}, triples_kept{}, survivor_hits{};
  // Counts in the optional long-operand search. Mutations count candidate
  // insertions. near_kept counts new projections without a root violation.
  uint64_t parents{}, mutations{}, near_kept{}, survivor_wedges{}, integer_kept{}, edited_pairs{};
};

// Price observed pairs and triples against fractional site prices and any
// live integer challengers. Inputs are already verified primitives. A new
// operand beyond the original weight bank refers to an earlier projection
// primitive by adding the weight count to its ordinal. The emitter maps it
// to an ordinary weighted premise. No tentative row grants proof credit.
// Failure leaves both recipe lengths unchanged. The caller shifts cut picks.
struct width_report;
struct frame;
// Recover only the operand IDs that occur in positively weighted leaf
// interactions (including rounded dependencies) of a checked v6 receipt.
bool leaf_operand_ids(const frame&, size_t weights, memory_budget&, topology_bound_meter&,
                      buffer<uint8_t>&, width_report&, error&) noexcept;
bool separate_complements(topology_bound_input, const topology_weighted_bank&, const hybrid_repack&,
                          const counter_points&, wide_recipe&, uint64_t pass, size_t limit,
                          complement_report&, memory_budget&, topology_bound_meter&, error&,
                          bool interacting = false, width_report* = nullptr,
                          buffer<uint64_t>* retained = nullptr,
                          const buffer<uint8_t>* leaf_ids = nullptr) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
