#pragma once

#include "topology_certify_repack.hpp"
#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct claim;
struct transfer_report {
  uint64_t bytes{}, supports{}, proposed{}, shapes{}, violated{}, skipped{};
  bool truncated{};
};

// The target claim, observations and premise bank have already been checked.
// A sealed donor frame with matching identities supplies coordinate hints
// only. Reconstruct connector and shared-shape proposals in the target basis.
// There is no imported selection, debit, cut, occurrence or proof endpoint.
// Failure clears the proposal batch. Only subsequent native replay and exact
// joint packing can grant credit. A metered prefix may omit some supports.
bool transfer_projections(topology_bound_input, const claim& target, const char* donor_path,
                          const topology_weighted_bank&, const hybrid_repack&, uint64_t cap,
                          memory_budget&, topology_bound_meter&, wide_recipe&, transfer_report&,
                          error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
