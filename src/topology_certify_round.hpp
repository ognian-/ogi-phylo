#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct wide_job;

// Import a flat portfolio against the *current* primitive order, after
// projection selection. Recompute and match every coefficient and debit.
// No cut serves as a premise, and only ordinary v5 replay grants a bound.
bool import_rounded(hybrid_bank&, wide_recipe&, wide_job&, memory_budget&,
                    topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
