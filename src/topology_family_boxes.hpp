#pragma once

#include "topology_family_adaptive.hpp"

namespace matsen::larch3::family_commands {

// A rejected joint answer, local to a single seed. Both masks are stored
// in the shared array, addressed by word offset.
struct joint_pairs {
  struct pair {
    size_t seed, x, y;
    bool yes_x, yes_y;
  };
  size_t words;
  buffer<pair> rows;
  buffer<uint64_t> masks;
  joint_pairs(memory_budget& m, size_t width) noexcept : words{width}, rows{m}, masks{m} {}
  bool add(size_t seed, const uint64_t* x, bool yes_x, const uint64_t* y, bool yes_y,
           topology_bound_meter&, error&) noexcept;
};

// Append nonempty disjoint subfamilies with exact counts in totals.
bool split_boxes(run&, size_t tips, size_t seed, symbolic_masks required, symbolic_masks forbidden,
                 const joint_pairs&, family_math& totals, adaptive_inputs& boxes) noexcept;

}  // namespace matsen::larch3::family_commands
