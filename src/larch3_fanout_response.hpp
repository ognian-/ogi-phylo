#pragma once

#include <ogi/magic/cstdint.hpp>
#include <stdio.h>

namespace ogi_phylo {struct radius_spr_collect_options;}
namespace ogi_phylo::larch3 {
struct resident_merger_walk_fanout_report;
struct resident_walk_fanout_report;
struct fanout_materialization_options;
struct resident_parallel_evaluation_report;
struct resident_fanout_scan_report;

// Private copied-value seams shared by direct and saved final fanout writers.
// A historical automatic LAST is self-contained; logical is used only when the
// same direct call still carries its full selected-rank journal.
bool validate_fanout_materialization_options(const fanout_materialization_options&,
    ogi::magic::uint64_t count) noexcept;
bool validate_fanout_materialization_report(const fanout_materialization_options&,
    const radius_spr_collect_options&,const resident_parallel_evaluation_report&,
    const resident_walk_fanout_report* logical=nullptr) noexcept;
bool write_fanout_materialization_options(FILE*,const fanout_materialization_options&) noexcept;
bool write_fanout_materialization_fields(FILE*,const fanout_materialization_options&,
    const resident_parallel_evaluation_report&) noexcept;
bool validate_fanout_parallel_scan(const fanout_materialization_options&,
    const radius_spr_collect_options&,const resident_fanout_scan_report&,
    const resident_walk_fanout_report* logical=nullptr) noexcept;
bool write_fanout_parallel_scan_fields(FILE*,const fanout_materialization_options&,
    const resident_fanout_scan_report&) noexcept;

// Copied-report-only formatting. Rows: summary, COUNT walk, COUNT scan, then
// each configured rank and COUNT moves: 1+2*COUNT+K*(1+COUNT), at most259.
// caller_report_bytes is physical sizeof(report), not an allocation/RSS charge.
// False may follow partial output; scientific effects are never rolled back.
bool write_merger_walk_fanout_response(FILE*, const char*,
                             const resident_merger_walk_fanout_report&) noexcept;
// Concrete shared scan/rank/move tail. IDs are actual copied row identities;
// combined chooses the fixed checkpoints-fanout tags, never a generic schema.
bool write_merger_walk_fanout_tail(FILE*, const char*, ogi::magic::uint64_t count,
    const ogi::magic::uint64_t (&ids)[4], const resident_walk_fanout_report&, bool combined) noexcept;
}
