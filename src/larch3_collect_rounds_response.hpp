#pragma once

#include <ogi/magic/cstdint.hpp>
#include <stdio.h>

namespace ogi_phylo::larch3 {
struct resident_merger_collect_rounds_report;

// Copied aggregate, attempted scalar traces, then ONE actual LAST ALL report
// using the unchanged ALL serializer/tags. At most20 rows (1+4+15), independent
// of pair cap; reservations are MAX and temporary histories are SUM, not MERGE.
// False may follow partial I/O; accepted public effects are not undone.
bool write_merger_collect_all_rounds_response(FILE*, const char*,
                                             const resident_merger_collect_rounds_report&) noexcept;
}
