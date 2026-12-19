#pragma once

#include <larch3/larch3_plateau.hpp>

#ifdef LARCH3_RESEARCH_CONTROLS
#include "larch3_research_founders.hpp"
#endif

namespace matsen::larch3 {

// Paths and any verified, original-coordinate site priorities in base.guide
// are borrowed for this call. Only tree search uses the priorities. The
// caller owns any proof and is responsible for matching its observations.
struct production_optimize_options
#ifdef LARCH3_RESEARCH_CONTROLS
    : founder_options
#endif
{
  plateau_options base{.memory_mib=4096, .spr_seconds=60, .seconds=360, .threads=4,
                       .paired_seeds=true, .adaptive_chart=true};
  bool refine{};
  uint64_t tbr_passes{7}, tbr_work{500'000'000};
  // Use three quarters of the search window, subject to clock reserves.
  // Clear this to treat base.spr_seconds as the requested cap.
  bool automatic_spr{true};
  // Automatic cold solve profile. Explicit optimizer caps take precedence
  // at the caller and leave this off.
  bool frontier{};
};

// Requires a fresh output directory. Checked results (0 completed, 3 bounded)
// always name a self-contained literal witness in result.witness. No return
// status implies global optimality. 2 means invalid input or no publication.
int production_optimize(const production_optimize_options&, plateau_outcome& result,
                        ogi::io::byte_sink output, ogi::io::byte_sink diagnostics) noexcept;
int production_optimize_cli(int argc, char** argv, ogi::io::byte_sink output,
                            ogi::io::byte_sink diagnostics) noexcept;

} // namespace matsen::larch3
