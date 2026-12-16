#pragma once

#include "topology_certify_hybrid_math.hpp"

namespace matsen {

// Two independent sorted lists of the same length, defining one square
// submatrix. Degenerate basic variables may have zero packing mass.
struct hybrid_basis_index {
  size_t row{}, column{};
};

// Floating-point prices are advice to the separator, never proof. A successful
// call always supplies one such price per bank column. Only when available is
// true is there a nonempty selection, replayed by check_hybrid_packing.
struct hybrid_repack {
  buffer<topology_weight_selection> selected;
  buffer<double> dual;
  hybrid_packing packing;
  uint64_t iterations{}, pivots{};
  bool available{}, converged{}; // convergence describes numerical pricing only
  bool restarted{}; // installed the supplied row and binding-column basis
  explicit hybrid_repack(memory_budget& m) noexcept : selected{m, true}, dual{m, true}, packing{m} {}
};

// A warm slate must refer to this bank. Replay it first and keep it if the
// numerical search or the conversion to integer weights loses objective.
// Stop pricing at pivot_limit even on a degenerate face. Optional raw
// unscaled masses precede integer repair and confer no arithmetic credit.
// In converge_warm mode price only the warm support until no improving
// variable remains there. Both phases share the same pivot limit.
bool repack_hybrid(const hybrid_bank&, memory_budget&, topology_bound_meter&, hybrid_repack&, error&,
                   topology_weight_slate_view warm = {}, size_t pivot_limit = 4096,
                   buffer<double>* raw = nullptr, bool converge_warm = false,
                   const buffer<hybrid_basis_index>* binding = nullptr) noexcept;

// On the same simplex basis, optimize a different objective after imposing
// a fractional score target. These extra numerical solves never supply
// proof rows. Only the exact checked packings may be used for a restart.
struct hybrid_target {
  size_t first{}, end{};
  uint64_t numerator{}, denominator{};
  hybrid_repack full, first_pass, second_pass, prefix;
  explicit hybrid_target(memory_budget& m) noexcept : full{m}, first_pass{m}, second_pass{m}, prefix{m} {}
};

bool price_hybrid_target(const hybrid_bank&, memory_budget&, topology_bound_meter&, hybrid_target&, error&,
                         topology_weight_slate_view, size_t pivot_limit, bool converge_warm) noexcept;

} // namespace matsen
