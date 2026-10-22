#pragma once

#include <stdio.h>

namespace ogi_phylo::larch3 {
struct resident_merger_walk_checkpoints_report;

// Copied values only. False may follow partial output; scientific/public
// effects have already happened and are never rolled back by this formatter.
bool write_merger_walk_checkpoints_response(FILE*, const char*,
                         const resident_merger_walk_checkpoints_report&) noexcept;
}
