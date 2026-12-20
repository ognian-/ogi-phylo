#pragma once

#include "topology_family_grammar.hpp"

namespace matsen::family {

struct direct_replay {
  // Completed hard-star tests and exact hierarchy charts respectively.
  uint64_t stars{}, charts{}, cells{}, profiles{}, joins{};
  // A single conservative score bound verified the complete grammar.
  bool summarized{};
};

// Requires a structurally checked grammar and an independent lower bound of
// score among the binary trees obeying required. Verify every generated tree
// obeys those clades and admits a fixed-UA assignment costing at most score.
bool verify_direct(const family_grammar&, topology_bound_input, uint64_t score,
                   const buffer<forced_clade>& required, size_t max_limbs, memory_budget&,
                   topology_bound_meter&, direct_replay&, error&) noexcept;

}  // namespace matsen::family
