#pragma once

#include "topology_certify_hybrid_math.hpp"

namespace matsen {

struct wide_cut {
  uint64_t divisor{};
  size_t first{}, count{};
  double gap{};
};

struct wide_cuts {
  buffer<wide_cut> cuts;
  buffer<hybrid_multiplier> terms;
  size_t active{}, eligible{}, pivots{}, priced{};

  explicit wide_cuts(memory_budget& m) noexcept : cuts{m, true}, terms{m, true} {}
};

// Discovery only. Use the first 'primitives' rows as cleared integer
// ingredients. Additional rows suppress duplicates but cannot be ingredients.
// Prices are one nonnegative LP coordinate per column, including occurrences.
// On success cuts point into terms and still require append_hybrid_cut and
// exact packing replay. Failure clears the output and grants no certificate.
bool propose_wide_cuts(const hybrid_bank&, size_t primitives, const double* prices, size_t columns,
                       uint64_t seed, memory_budget&, topology_bound_meter&, wide_cuts&, error&) noexcept;

} // namespace matsen
