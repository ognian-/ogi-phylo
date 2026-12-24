#pragma once

#include "topology_family_direct.hpp"

namespace matsen::family {

struct pair_credit {
  uint64_t left, right, copies, extra;
};

struct decomposition {
  uint64_t floor{}, packed{}, relaxed{};
  size_t active{}, partitions{}, markers{}, grid_clades{};
  bool compiled{};
  buffer<pair_credit> pairs;
  explicit decomposition(memory_budget &m) noexcept : pairs{m} {}
};

// A proved omission always strengthens the hierarchy, even if the perfect
// family is empty or outside the bounded compiler. In that case the caller
// constructs the ordinary direct chart on the strengthened hierarchy.
bool decompose_family(topology_bound_input, uint64_t upper,
                      const buffer<forced_clade> &initial,
                      buffer<forced_clade> &required, memory_budget &,
                      topology_bound_meter &, direct_result &, decomposition &,
                      error &) noexcept;

} // namespace matsen::family
