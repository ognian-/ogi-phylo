#pragma once

#include "topology_certify_repack.hpp"

namespace matsen::larch3::topology_receipt_detail {

// Two insertion points in the old decision order. A joint bank inserts
// primitives before the cuts of each partition. Zero second_added denotes
// an ordinary single insertion.
struct completion_append {
  size_t first{}, added{}, second{}, second_added{};
};

// All convergence fields describe floating-point advice on the fixed bank.
// Only an independently checked packing conveys any arithmetic credit.
struct completion_stats {
  uint64_t rows{}, columns{}, warm_rows{}, basis_rows{}, zero_basics{};
  // Active means named by the input slate or binding. Awakened counts
  // previously dormant rows with strictly positive exact output weight.
  uint64_t active{}, dormant{}, awakened{}, scans{}, pivots{}, work{}, violations{};
  uint64_t full_scans{}, partial_scans{}, priced_rows{};
  // Maximum positive residual (absolute for final basic decisions on a
  // restore), normalized by the largest absolute integer coefficient.
  double max_violation{};
  bool converged{}, limited{}, basis_used{}, fast{};
  bool reuse_attempted{}, reused{}, reuse_fallback{};
  uint64_t reuse_work{}, reuse_basics{}, reuse_zero{}, reuse_slots{};
};

// Supplying appended makes final_basis an in/out cache for one complete
// pricing session. The slate and optional keys always use current ordinals.
bool complete_refit(const hybrid_bank&, topology_weight_slate_view warm,
                    const buffer<hybrid_basis_index>* binding, size_t primitives,
                    memory_budget&, topology_bound_meter&, hybrid_repack& out,
                    completion_stats&, error&, hybrid_carry* final_basis = nullptr,
                    bool fast = false, const completion_append* appended = nullptr) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
