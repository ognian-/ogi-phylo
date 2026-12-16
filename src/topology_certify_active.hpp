#pragma once

#include "topology_certify_repack.hpp"

namespace matsen {

// Price the indicated decisions of one full bank. keep is indexed by
// current full row (primitives followed by cuts), 0 dormant or 1 active.
// The warm selection and binding are already in current coordinates.
// A carry still names the previous bank prefix, including its old cut
// ordinals. All of these rows are protected, even at zero mass.
//
// On success the selection, replayed packing and carry name the full
// bank. The numerical dual covers the original column domain but only
// prices the active inequalities. Convergence is local to this subset.
bool repack_active(const hybrid_bank&, memory_budget&, topology_bound_meter&, hybrid_repack&, error&,
                   topology_weight_slate_view warm, size_t limit, bool converge,
                   const buffer<hybrid_basis_index>* binding, hybrid_carry* carry, size_t primitives,
                   bool devex, buffer<uint8_t>& keep, uint64_t* forced = nullptr,
                   uint64_t* projection_work = nullptr) noexcept;

} // namespace matsen
