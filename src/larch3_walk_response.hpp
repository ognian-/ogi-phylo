#pragma once

#include <stdio.h>

namespace matsen::larch3 {
struct resident_merger_walk_report;

// Copied-report-only output. False can follow partial output; caller-owned
// scientific effects are already committed and are never rolled back here.
bool write_merger_walk_budgeted_response(FILE*, const char*,
                                         const resident_merger_walk_report&) noexcept;
}
