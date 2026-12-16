#pragma once

#include "topology_certify_wide_recipe.hpp"
#include "topology_certify_repack.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct wide_job;

// Import a flat portfolio against the *current* primitive order, after
// projection selection. Recompute and match every coefficient and debit.
// No cut serves as a premise, and only ordinary v5 replay grants a bound.
bool import_rounded(hybrid_bank&, wide_recipe&, wide_job&, memory_budget&,
                    topology_bound_meter&, error&) noexcept;

// Price the current LP assignment, admit at most one sparse batch and
// append its checked images. The caller refits before invoking us again.
bool separate_modular(hybrid_bank&, wide_recipe&, const hybrid_repack&, wide_job&,
                      memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
