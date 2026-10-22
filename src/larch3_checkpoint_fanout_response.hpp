#pragma once

#include <stdio.h>

namespace ogi_phylo::larch3 {
struct resident_merger_walk_checkpoints_fanout_report;

// Copied report only: summary, checkpoint body, fanout scan/rank/move tail.
// Rows = 1+3*C+L+3*A+K*(1+C) <= 85. Saved level/final trajectory fields are
// WALK-only; final whole_* histories and lifecycle/budgets include fanout once.
// sizeof(report) is caller storage, not a budget/RSS charge. Partial I/O failure
// never rolls back scientific/public effects already performed by the caller.
bool write_merger_walk_checkpoints_fanout_response(FILE*, const char*,
                         const resident_merger_walk_checkpoints_fanout_report&) noexcept;
}
