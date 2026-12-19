#pragma once

#include <larch3/larch3_plateau.hpp>

namespace matsen::larch3 {
enum class founder_arm { standard, single, diverse, all, live, guarded, horizon, split };

// Paths and any verified, original-coordinate site priorities in base.guide
// are borrowed for this call. Only tree search uses the priorities. The
// caller owns any proof and is responsible for matching its observations.
struct production_optimize_options {
  plateau_options base{.memory_mib=4096, .spr_seconds=60, .seconds=360, .threads=4,
                       .paired_seeds=true, .adaptive_chart=true};
  bool refine{};
  uint64_t tbr_passes{7}, tbr_work{500'000'000};
  // Use three quarters of the search window, subject to clock reserves.
  // Clear this to treat base.spr_seconds as the requested cap.
  bool automatic_spr{true};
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
  // Automatic cold solve profile. Explicit optimizer caps take precedence
  // at the caller and leave this off.
  bool frontier{};
  // Opt-in --founders schedule. Zero pulses leaves the current policy.
  uint64_t leader_seconds{}, leader_pulses{}, scout_waves{2};
  // Warm horizon intervention. Rank is one based, zero leaves it disabled.
  uint64_t replace_rule{};
};

// Requires a fresh output directory. Checked results (0 completed, 3 bounded)
// always name a self-contained literal witness in result.witness. No return
// status implies global optimality. 2 means invalid input or no publication.
int production_optimize(const production_optimize_options&, plateau_outcome& result,
                        ogi::io::byte_sink output, ogi::io::byte_sink diagnostics) noexcept;
int production_optimize_cli(int argc, char** argv, ogi::io::byte_sink output,
                            ogi::io::byte_sink diagnostics) noexcept;

} // namespace matsen::larch3
