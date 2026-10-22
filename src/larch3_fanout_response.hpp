#pragma once

#include <stdio.h>

namespace ogi_phylo::larch3 {
struct resident_merger_walk_fanout_report;

// Copied-report-only formatting. Rows: summary, COUNT walk, COUNT scan, then
// each configured rank and COUNT moves: 1+2*COUNT+K*(1+COUNT), at most29.
// caller_report_bytes is physical sizeof(report), not an allocation/RSS charge.
// False may follow partial output; scientific effects are never rolled back.
bool write_merger_walk_fanout_response(FILE*, const char*,
                             const resident_merger_walk_fanout_report&) noexcept;
}
