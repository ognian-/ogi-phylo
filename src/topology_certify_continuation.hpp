#pragma once

#include "topology_certify_reprice.hpp"

namespace matsen::topology_certify_detail {

enum class topology_continuation_method : uint8_t { none, one_spend, pivot, scope };

struct topology_cutoff_continuation {
  size_t ordinal{}, pivot{};
  uint64_t target{}, lower{};
  topology_continuation_method method{};
  size_t score_arms{}, split_arms{}, cover_groups{}, cover_cases{}, symbolic_cases{};
};

// The current cutoff scope must already cover every topology up to the
// target. The optional previous cutoff suggests a pivot and split premises.
// Only an exhausted proof sets lower to target + 1.
bool prove_topology_cutoff_continuation(const topology_reprice_input&, const topology_reprice_result& current,
                                       const topology_reprice_result* previous, uint64_t checked_lower,
                                       memory_budget&, topology_bound_meter&, topology_cutoff_continuation&,
                                       error&) noexcept;

} // namespace matsen::topology_certify_detail
