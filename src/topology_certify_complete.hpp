#pragma once

#include "topology_certify_repack.hpp"

namespace matsen::larch3::topology_receipt_detail {

// All convergence fields describe floating-point advice on the fixed bank.
// Only an independently checked packing conveys any arithmetic credit.
struct completion_stats {
  uint64_t rows{}, columns{}, warm_rows{}, basis_rows{}, zero_basics{};
  // Active means named by the input slate or binding. Awakened counts
  // previously dormant rows with strictly positive exact output weight.
  uint64_t active{}, dormant{}, awakened{}, scans{}, pivots{}, work{}, violations{};
  uint64_t full_scans{}, partial_scans{}, priced_rows{};
  // Maximum positive residual of the returned prices, divided by the
  // largest absolute integer coefficient of the respective inequality.
  double max_violation{};
  bool converged{}, limited{}, basis_used{}, fast{};
};

bool complete_refit(const hybrid_bank&, topology_weight_slate_view warm,
                    const buffer<hybrid_basis_index>* binding, size_t primitives,
                    memory_budget&, topology_bound_meter&, hybrid_repack& out,
                    completion_stats&, error&, hybrid_carry* final_basis = nullptr,
                    bool fast = false) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
