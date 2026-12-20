#pragma once

#include <larch3/larch3_plateau.hpp>
#include "topology_family_steer.hpp"

namespace matsen::larch3 {
enum class founder_arm { standard, single, diverse, all, live, guarded, horizon, split };

struct founder_options {
  // Produce and recombine independent repair trajectories from one TREE.
  bool founders{};
  founder_arm arm{};
  uint64_t founder_work{30'000'000'000}, founder_rounds{6};
  // Optional post-search leave-one-out work. Never feeds the incumbent.
  uint64_t ablation_work{};
  // Continue the input bytes after checking equality to the optimum
  // assignment on this literal topology. For single, split or horizon --refine.
  bool literal_start{};
  // Separate post-direct allowance for screening independent families
  // and paired continuations of the nominated founder.
  uint64_t family_work{12'000'000'000}, founder_horizon{3};
  // Opt-in --founders schedule. Zero pulses leaves the current policy.
  uint64_t leader_seconds{}, leader_pulses{}, scout_waves{2};
  // Warm horizon intervention. Rank is one based, zero leaves it disabled.
  uint64_t replace_rule{};
  // Warm single-founder repair ordering on each checked parent tree.
  matsen::family::probe_policy probe_guide{};
};

} // namespace matsen::larch3
