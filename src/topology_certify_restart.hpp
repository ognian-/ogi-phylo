#pragma once

#include "topology_certify_wide_recipe.hpp"
#include "topology_certify_repack.hpp"

namespace matsen::larch3::topology_receipt_detail {
struct wide_job;

// Only an independently checked packing can replace the inherited slate.
bool import_restart(const hybrid_bank&, wide_recipe&, wide_job&, memory_budget&, topology_bound_meter&,
                    hybrid_packing&, buffer<hybrid_basis_index>& binding, error&) noexcept;
} // namespace matsen::larch3::topology_receipt_detail
