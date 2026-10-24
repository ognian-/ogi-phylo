#pragma once
#include <ogi/magic/cstdint.hpp>
#include <stdio.h>
namespace ogi_phylo::larch3 {
struct resident_merger_auto_chunk_report;
struct resident_merger_optimize_status_report;
// Copied progress and <=4 actual traces: <=6 chunk rows, 1..2 status rows.
// No graph queries/source borrows; I/O never undoes admitted work.
bool write_merger_optimize_chunk_response(FILE*, const char* builder, bool begin,
    const resident_merger_auto_chunk_report&) noexcept;
bool write_merger_optimize_status_response(FILE*, const char* builder,
    const resident_merger_optimize_status_report&) noexcept;
}
