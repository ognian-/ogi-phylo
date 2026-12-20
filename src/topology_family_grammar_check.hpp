#pragma once

#include "topology_family_grammar.hpp"

namespace matsen::family {

// Check the entire rooted grammar, including pairwise disjointness of
// the named topology sets at every choice. This checks no score claims.
bool check_grammar(const family_grammar&, memory_budget&, topology_bound_meter&, error&) noexcept;

// Also return all proper nontrivial clades present in every generated
// topology, as increasing integer masks of grammar.words words each.
bool check_grammar(const family_grammar&, memory_budget&, topology_bound_meter&,
                   buffer<uint64_t>& common, error&) noexcept;

}  // namespace matsen::family
