#pragma once

#include "topology_family_math.hpp"

namespace matsen::family {

struct release_cost {
  uint64_t mutations{}, recurrent{};
};
struct release_report {
  buffer<uint64_t> masks;
  buffer<release_cost> costs;
  explicit release_report(memory_budget& m) noexcept : masks{m}, costs{m} {}
};

// Remove exactly count proper internal clades from a contracted literal
// tree. Inputs in nodes and masks are aligned by contract(). The locks
// only constrain the sampled starts and cannot certify optimality.
bool release_clades(const graph&, const buffer<uint64_t>& nodes, size_t words, buffer<uint64_t>& masks,
                    const buffer<uint64_t>& locks, size_t count, bool random_only, family_math&,
                    memory_budget&, topology_bound_meter&, release_report&, error&) noexcept;

}  // namespace matsen::family
