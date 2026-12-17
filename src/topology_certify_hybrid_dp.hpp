#pragma once

#include "topology_certify_hybrid_math.hpp"

namespace matsen {

struct hybrid_dp_report {
  uint64_t extra{}; // Additional numerator, on the packing's denominator.
  size_t peak{};
  bool complete{};
};

// Use only with a successful check_hybrid_packing on this bank and slate.
// Minimize the priced residue modulo a prime in [2, 251]. Results from
// distinct primes apply to the same costs and combine by maximum.
// A state cap returns true with complete=false and grants no extra debit.
// A meter stop, allocation failure or invalid input returns false.
bool prove_hybrid_dp(const hybrid_bank&, topology_weight_slate_view, const hybrid_packing&,
                     unsigned prime, size_t cap, memory_budget&, topology_bound_meter&,
                     hybrid_dp_report&, error&) noexcept;

// For a checked packing, prove that at least one expensive variable
// is necessary modulo two. Zero means the threshold test was inconclusive.
// This only bounds the minimum and never marks a capped trellis complete.
bool hybrid_parity_threshold(const hybrid_bank&, topology_weight_slate_view, const hybrid_packing&,
                             memory_budget&, topology_bound_meter&, uint64_t& extra, error&) noexcept;

} // namespace matsen
