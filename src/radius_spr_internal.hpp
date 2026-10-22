#pragma once

#include <ogi_phylo/radius_spr.hpp>

namespace ogi_phylo::radius_spr_detail {
// Private compiled seam: same complete scan as radius-best, no winner replay.
bool run_scan(radius_spr_job&, ogi::stop_token) noexcept;
}
