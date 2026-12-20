#pragma once

#include "topology_family_grammar.hpp"

namespace matsen::family {

// For a structurally checked grammar, test each choice of alternatives
// without expanding any REFINE. A successful score certifies an upper
// bound for every binary resolution, since inserted nodes can copy the
// state of their parent. A separate lower bound establishes optimality.
bool replay_stars(const family_grammar&, topology_bound_input, uint64_t score,
                  const buffer<forced_clade>& required, memory_budget&, topology_bound_meter&,
                  uint64_t& examined, error&) noexcept;

}  // namespace matsen::family
