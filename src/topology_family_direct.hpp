#pragma once
#include "topology_family_grammar.hpp"

namespace matsen::family {

struct direct_result {
  family_grammar grammar;
  uint64_t score{}, profiles{}, joins{}, max_arity{}, pruned{};
  size_t active_sites{}, retired_sites{}, free_regions{}, max_free{}, max_table{}, cells{};
  // Distinct excluded cells in the score pass and otherwise free regions
  // that needed a subset table to enforce those exclusions.
  size_t skipped_subsets{}, bypassed_free{};
  explicit direct_result(memory_budget& m) noexcept : grammar{m} {}
};

// Construct a grammar directly from the live joint profiles. Free regions
// bypass subset allocation. Forbidden masks are proper nontrivial clades
// in the original named tip ranks. The caller proves both sets of constraints,
// independently checks disjointness and verifies the score.
bool direct_chart(topology_bound_input, uint64_t upper, const buffer<forced_clade>&,
                  memory_budget&, topology_bound_meter&, direct_result&, error&,
                  symbolic_masks forbidden = {}) noexcept;

}  // namespace matsen::family
