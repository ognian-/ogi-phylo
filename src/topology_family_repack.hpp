#pragma once

#include "topology_family_slack.hpp"

namespace matsen::family {

struct repack_term {
  size_t row;  // zero-based in the original slack_rows mirror
  uint64_t mass;
};

struct repack_result {
  buffer<repack_term> terms;
  uint64_t numerator{}, denominator{}, pivots{};
  explicit repack_result(memory_budget& m) noexcept : terms{m} {}
};

// Each floor is the conditional site excess above distinct states minus
// one. shifted_base is the distinct-state floor plus the sum of these
// excesses, including all copies of the support under test. The result
// is a complete lower bound and replaces the previous packing.
bool repack_rows(const slack_rows&, const uint64_t* floors, size_t sites, uint64_t shifted_base,
                 memory_budget&, topology_bound_meter&, repack_result&, error&) noexcept;

// Independently check an exact sparse packing in original coordinates.
// The caller establishes the hierarchy, floors and shifted_base.
bool check_repack(const slack_rows&, const uint64_t* floors, size_t sites, uint64_t shifted_base,
                  const repack_term*, size_t count, uint64_t numerator, uint64_t denominator,
                  memory_budget&, topology_bound_meter&, error&) noexcept;

}  // namespace matsen::family
