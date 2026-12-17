#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

enum class compose_mode : uint8_t { unions, single_anchor };
struct compose_limits {
  compose_mode mode{compose_mode::unions};
  uint64_t checks{120000}, keep{128}, seed{};
};
struct compose_report {
  uint64_t triples{}, sixes{}, scanned{}, refined{}, offered{}, negative{};
};

// Each check counts a complete joint census, either during nomination or
// one-site refinement. Only strict violations leave the search. Rebuild
// from original columns before using a proposal in a certificate.
bool compose_growth(topology_bound_input, const double* prices, size_t columns,
                    const topology_weighted_bank&, const wide_recipe& rows, uint64_t pass,
                    compose_limits, memory_budget&, topology_bound_meter&, wide_recipe& out,
                    compose_report&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
