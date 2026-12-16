#pragma once

#include "topology_certify_hybrid_math.hpp"

namespace matsen {

// Floating-point prices are advice to the separator, never proof. A successful
// call always supplies one such price per bank column. Only when available is
// true is there a nonempty selection, replayed by check_hybrid_packing.
struct hybrid_repack {
  buffer<topology_weight_selection> selected;
  buffer<double> dual;
  hybrid_packing packing;
  uint64_t iterations{}, pivots{};
  bool available{}, converged{}; // convergence describes numerical pricing only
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
                   buffer<double>* raw = nullptr, bool converge_warm = false) noexcept;

} // namespace matsen
