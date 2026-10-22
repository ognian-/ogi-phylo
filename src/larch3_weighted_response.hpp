#pragma once

#include <stdio.h>

namespace ogi_phylo::larch3 {
struct resident_merger_walk_report;

// Copied final-only observations; no graph access, allocation or mutation.
// Floating fields use C hexadecimal %a (exact binary value, not fixed-point
// input echoes). LAST is one actual step, never the whole trajectory.
// False may follow partial output; scientific effects are not rolled back.
bool write_merger_walk_weighted_response(FILE*, const char*,
                                         const resident_merger_walk_report&) noexcept;
}
