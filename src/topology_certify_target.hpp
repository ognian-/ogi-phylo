#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct wide_job;

// Only the freshly appended projection slice is eligible for thinning.
// All original cuts precede this step and reference the original prefix.
bool retain_target(hybrid_bank&, wide_recipe&, size_t first, wide_job&, memory_budget&,
                   topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
