#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

// The inferred debit is only a proposal until replay.
bool discover_diversity(topology_bound_input, const double* prices, size_t columns, uint64_t pass,
                        uint64_t width, uint64_t starts, memory_budget&, topology_bound_meter&, wide_recipe&,
                        error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
