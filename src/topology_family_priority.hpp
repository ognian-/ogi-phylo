#pragma once

#include "topology_family_symbolic.hpp"

namespace matsen::family {

struct priority_probe {
  // IDs follow symbolic_result. A probe asks whether the two immediate
  // children form a clade. The counts describe the entire prefix so far.
  size_t region{}, left{}, right{}, patterns{};
  natural numerator{};
};
struct priority_result {
  size_t candidates{}, probes{};  // probes = min(requested, candidates)
  natural denominator{};          // total squared
  // 0 lexical, 1 descending marginal support, 2 greedy expected survivors.
  // Ties use lexical order of the least tip rank in each of the two blocks.
  priority_probe runs[3][8]{};
};

// For one nonempty, unconditioned refinement hierarchy, compare three
// nonadaptive probe lists. With a uniformly hidden binary refinement, the
// expected surviving fraction at each prefix is numerator / denominator.
bool prioritize(const symbolic_result&, size_t requested, family_math&, memory_budget&, topology_bound_meter&,
                priority_result&, error&) noexcept;

}  // namespace matsen::family
