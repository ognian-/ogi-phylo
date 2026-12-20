#pragma once
#include "topology_family_symbolic.hpp"

namespace matsen::family {

// Count binary refinements of a single, nonempty symbolic hierarchy
// that avoid all given proper clades. Up to 128 relevant bans per junction.
bool residual_count(const symbolic_result& tree, symbolic_masks forbidden, family_math&,
                    memory_budget&, topology_bound_meter&, natural& count, error&) noexcept;

}  // namespace matsen::family
