#pragma once

#include "topology_family_target.hpp"

namespace matsen::family {

struct clade_question {
  size_t site{}, begin{};  // One-based original coordinate, word offset in masks.
  unsigned states{};       // Union of the selected non-reference DNA bits.
  bool binary{};
  natural yes_mass{}, no_mass{}, yes_cells{}, no_cells{};
};

struct question_set {
  size_t words{}, distinct{};  // Width per mask, unique supports before branch testing.
  buffer<clade_question> rows;
  buffer<uint64_t> masks;
  explicit question_set(memory_budget& m) noexcept : rows{m}, masks{m} {}
};

// Supply the verified nonzero residual mass of (required, forbidden) in
// totals. The resulting integer handles belong to that same arena. Rows
// are ordered by (site, states), keeping only two-sided questions.
bool questions(topology_bound_input, const joint_state&, symbolic_masks required, symbolic_masks forbidden,
               natural total, size_t max_limbs, family_math& totals, memory_budget&, topology_bound_meter&,
               question_set&, error&) noexcept;

}  // namespace matsen::family
