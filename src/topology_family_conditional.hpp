#pragma once

#include "topology_family.hpp"

namespace matsen::family {

// Exact minima among binary refinements of the supplied hierarchy,
// respectively requiring and forbidding one more clade.
struct conditional_bound {
  uint64_t mask, inclusion, omission;
};

struct conditional_report {
  buffer<conditional_bound> bounds;
  uint64_t attempted{}, tied{}, proved{}, minimum{}, profiles{}, joins{}, outside_joins{}, max_arity{},
      work{};
  explicit conditional_report(memory_budget& m) noexcept : bounds{m} {}
};

// Consider every proper union of two or more immediate children of each
// region. A strict omission bound above upper proves the clade compulsory
// when the original hierarchy covers all trees scoring at most upper.
// tied counts omission == upper. joins counts the forward pass only.
bool conditional(topology_bound_input input, uint64_t upper, const buffer<forced_clade>& initial,
                 memory_budget&, topology_bound_meter&, conditional_report&, error&) noexcept;

}  // namespace matsen::family
