#pragma once

#include <ogi/magic/cstdint.hpp>
#include <stdio.h>

namespace ogi_phylo::larch3 {
struct resident_merger_auto_rounds_report;
// Copied whole-call summary and attempted iteration traces. Initial/refresh/
// stage rows belong ONLY to the LAST iteration; they are not whole-call SUMs.
// Rows=2+attempted_iterations+active_initial+active_refresh+(LAST stage?1:0),
// at most15. Partial I/O failure never rolls back accepted public work.
bool write_merger_optimize_response(FILE*, const char* builder,
                                    const resident_merger_auto_rounds_report&) noexcept;
}
