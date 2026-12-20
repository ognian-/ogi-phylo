#pragma once

#include "topology_family_commands.hpp"
#include "topology_family_multiset.hpp"
#include "topology_family_profiles.hpp"

namespace matsen::larch3::family_commands {

bool score_block(topology_bound_input, const profile_report&, uint64_t ceiling,
                 symbolic_masks required, symbolic_masks banned, family_math&, memory_budget&,
                 topology_bound_meter&, multiset_result&, error&) noexcept;

// The clause enumerator releases its memory after every callback. Copy only
// the surviving mask sets, with counts already transferred to the totals pool.
struct adaptive_inputs {
  struct root {
    size_t leaf, begin, required, forbidden;
    natural mass;
  };
  buffer<root> roots;
  buffer<uint64_t> masks;
  explicit adaptive_inputs(memory_budget& m) noexcept : roots{m}, masks{m} {}
  bool save(size_t leaf, size_t width, symbolic_masks required, symbolic_masks forbidden, natural mass,
            topology_bound_meter&, error&) noexcept;
};

bool refine_partitions(run&, topology_bound_input, uint64_t ceiling, const hierarchy_plan&,
                       const plan_prices&, const joint_state&, adaptive_inputs&, family_math& totals,
                       natural remaining, const multiset_result& optimum) noexcept;

bool extend_partitions(run&, topology_bound_input, uint64_t ceiling, const hierarchy_plan&,
                       const plan_prices&, const joint_state&, family_math& totals,
                       const multiset_result& optimum) noexcept;

bool disjoint_partitions(run&, topology_bound_input, uint64_t ceiling, const hierarchy_plan&,
                         const plan_prices&, const joint_state&, family_math& totals,
                         const multiset_result& optimum, symbolic_masks required,
                         symbolic_masks forbidden, natural base) noexcept;

bool propagate_partitions(run&, topology_bound_input, uint64_t ceiling, const hierarchy_plan&,
                          const plan_prices&, const joint_state&, family_math& totals,
                          const multiset_result& optimum, symbolic_masks required,
                          symbolic_masks forbidden, natural base) noexcept;

}  // namespace matsen::larch3::family_commands
