#pragma once

#include <ogi/magic/cstdint.hpp>
#include <stdio.h>

namespace ogi_phylo::larch3 {
struct resident_merger_collect_all_report;

// Copied values only: summary, phase, COUNT jobs, COUNT baselines, then ONE
// LAST replay and its eligible rows iff any replay was attempted. At most15
// rows, independent of pair cap; no full witness journal or top-K history.
// False may follow partial I/O; existing scientific effects are not undone.
bool write_merger_collect_all_response(FILE*, const char*,
                                      const resident_merger_collect_all_report&) noexcept;
}
