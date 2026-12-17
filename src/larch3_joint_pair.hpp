#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::larch3 {

struct joint_pair_report {
  uint64_t literal[2]{}, free[2]{}, shared{}, changes{}, reversed{}, improving{}, singleton_gain{};
};

// Reassign the two input trees on their common ancestral partitions.
// A null second input creates the complementary topology from the first.
// The resulting files are untrusted donors until normal joint readback.
bool coordinate_joint_donors(const char* first, const char* second, const char* out0, const char* out1,
                             bool priced, joint_pair_report&, memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3
