#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct shape_report {
  uint64_t panels{}, candidates{}, emitted{}, widest{};
};

// The floating point vector uses hybrid_bank's site order. Optional packing
// residuals prioritize slack sites. Both are hints only. Publication requires
// rebuilding the original-site inequality with build_hybrid_rows and checking
// all capacities together. Optional debits expose the proposed score in
// primitive order for further advisory pricing. On five to seven tips,
// targeted additionally prices small triples against every common tree.
// Failure clears all outputs.
bool discover_shapes(topology_bound_input input, const double* prices, size_t columns, size_t tips,
                     uint64_t panels, uint64_t pass, memory_budget&, topology_bound_meter&,
                     wide_recipe& batch, shape_report&, error&,
                     const hybrid_packing* packing = nullptr, buffer<unsigned>* debits = nullptr,
                     bool targeted = false) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
