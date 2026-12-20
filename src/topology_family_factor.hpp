#pragma once

#include "topology_family_grammar.hpp"

namespace matsen::family {

struct factor_report {
  size_t max_arity{};  // Largest region of the strict consensus.
  size_t covers{};     // Exhaustive disjoint covers used in the output.
  size_t splits{};     // Covers used to condition the remaining regions.
  size_t fallback{};   // Cases retained in the original representation.
};

// The input is a valid, unambiguous grammar on 2 to 127 named tips.
// Preserve its exact language, including dependence between regions.
bool factor_grammar(const family_grammar&, family_math&, memory_budget&, topology_bound_meter&,
                    family_grammar&, factor_report&, error&) noexcept;

}  // namespace matsen::family
