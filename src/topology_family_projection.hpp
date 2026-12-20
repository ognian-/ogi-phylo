#pragma once

#include "topology_family_profiles.hpp"

namespace matsen::family {

struct projection_step {
  size_t begin{}, count{};  // Range of one-based original coordinates in sites.
  uint64_t floor{}, lower{}, work{}, joins{};
};
struct projection_result {
  uint64_t constant{}, singles{}, bound{}, work{}, charts{}, joins{};
  bool eliminated{};
  buffer<projection_step> steps;
  buffer<size_t> sites;
  explicit projection_result(memory_budget& m) noexcept : steps{m}, sites{m} {}
};

// Use the very same hierarchy, observations and exclusions that produced
// report. singles is the sum of active-column lower bounds, excluding the
// invariant constant. Each disjoint step replaces floor by lower. A chart
// exceeding its inclusive cutoff proves at least the cutoff plus one.
bool project_partition(topology_bound_input input, const symbolic_result& tree, symbolic_masks forbidden,
                       const profile_report& report, uint64_t ceiling, family_math&, memory_budget&,
                       topology_bound_meter&, projection_result&, error&) noexcept;

}  // namespace matsen::family
