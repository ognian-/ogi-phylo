#pragma once

#include "topology_family_symbolic.hpp"

namespace matsen::family {

struct quota_result {
  buffer<uint64_t> masks;          // Proper clades including all premises. Same layout as symbolic_masks.
  uint64_t star_score{}, rounds{}; // Number of productive quota rounds.
  bool impossible{};               // No refinement can attain all per-pattern quotas.
  explicit quota_result(memory_budget& m) noexcept : masks{m} {}
};

// The caller establishes saturation and supplies the compulsory clades
// for this cover. Each paid site is the one-based representative of a
// pattern spending exactly one extra change. If star_score exceeds upper
// the hierarchy is necessary, but universal attainment remains unproved.
bool resolve_quota(topology_bound_input input, symbolic_masks required, const uint64_t* paid_sites,
                   size_t paid_count, uint64_t upper, family_math& math, memory_budget&,
                   topology_bound_meter&, quota_result&, error&) noexcept;

} // namespace matsen::family
