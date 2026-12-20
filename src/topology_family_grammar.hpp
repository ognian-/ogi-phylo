#pragma once

#include "topology_family_symbolic.hpp"

namespace matsen::family {

enum class grammar_op { leaf, join, choice, refine };

struct grammar_node {
  grammar_op op{};
  size_t begin{}, count{};  // children[begin..begin+count)
};

// The first tips nodes are leaves in bytewise name order. All other
// nodes point backward. A choice is a disjoint union on the same clade.
// Join and refine partition that clade, with arity 2 and >=3 respectively.
// The root is the last node. Each mask is stored least significant word first.
struct family_grammar {
  size_t tips{}, words{};
  buffer<grammar_node> nodes;
  buffer<size_t> children;
  buffer<uint64_t> masks;
  explicit family_grammar(memory_budget& m) noexcept : nodes{m}, children{m}, masks{m} {}
  const uint64_t* mask(size_t i) const noexcept { return masks.data() + i * words; }
};

// Validate the full chart and prove disjointness of all its choices
// without expanding named trees. This does not verify parsimony scores.
bool check_chart_grammar(const family_dag&, size_t tips, memory_budget&, topology_bound_meter&,
                         error&) noexcept;

// Input has been checked for unambiguous derivations.
bool compile_grammar(const family_dag&, size_t tips, memory_budget&, topology_bound_meter&,
                     family_grammar&, error&) noexcept;

}  // namespace matsen::family
