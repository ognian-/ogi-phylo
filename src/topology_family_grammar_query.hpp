#pragma once

#include "topology_family_grammar.hpp"
#include "topology_family_sample.hpp"

namespace matsen::family {

// Input choices have disjoint languages, as established by the grammar
// producer. Required masks use the grammar's named tip ranks. An empty
// intersection succeeds and yields zero at the last (root) node.
bool grammar_count(const family_grammar&, symbolic_masks required, family_math&, memory_budget&,
                   topology_bound_meter&, buffer<natural>& inside, error&) noexcept;

// Reuse the same grammar, requirements, math arena and inside table. Draw
// with replacement from a nonempty family. Rescore against the original
// observations and require equality to the certified optimum.
bool grammar_sample(const family_grammar&, symbolic_masks required, const buffer<natural>& inside,
                    topology_bound_input, uint64_t upper, family_math&, memory_budget&, topology_bound_meter&,
                    sampled_tree&, error&) noexcept;

}  // namespace matsen::family
