#pragma once

#include <ogi_phylo/radius_spr.hpp>

namespace ogi_phylo::radius_spr_detail {
// Private compiled seam: same complete scan as radius-best, no winner replay.
bool run_scan(radius_spr_job&, ogi::stop_token) noexcept;
// Replay one already-scored witness on the EXACT restored scan baseline. This
// concrete tail is shared by strict-best and random walk; it never rescores or
// assigns any best_* meaning to the choice. Every pending failure is resolved.
struct replay_result {
  sampling_job_status status{sampling_job_status::running};
  bool committed{}, cancelled{};
  spr_result move{};
  uint64_t validation_ns{};
};
bool replay(working_tree&, uint64_t src, uint64_t dst, uint64_t id,
            replay_result&, error&, ogi::stop_token) noexcept;
}
