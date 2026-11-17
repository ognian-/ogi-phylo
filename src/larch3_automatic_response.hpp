#pragma once

#include <ogi/magic/cstdint.hpp>
#include <stdio.h>

namespace ogi_phylo { struct working_fitch_index_metrics; }
namespace ogi_phylo::larch3 {
struct resident_merger_auto_rounds_report;
struct resident_merger_auto_best_report;
struct automatic_round_options;
struct resident_merger_random_rounds_report;
struct resident_merger_random_chunk_report;
struct resident_merger_random_status_report;
struct resident_spr_budget;
struct resident_productive_loop_report;
// Appends fields ONLY when copied index/SERIAL-budget observations exist.
// Index work is ONE scan (query SUM, including worker SUM for parallel scans).
// SERIAL budget histories cover the whole factory; they are not LAST-scan work.
// This helper writes no row/newline and never prints another owner alias.
bool write_radius_scoring_fields(FILE*,const char* prefix,
    const working_fitch_index_metrics&,const resident_spr_budget&) noexcept;
// LAST inner-walk scan only; the optional primary SERIAL budget is the whole
// trajectory/factory history, emitted once with unprefixed budget keys.
// Null pointers mean unavailable observations and produce no fields.
bool write_walk_scoring_fields(FILE*,const char* index_prefix,
    const working_fitch_index_metrics* last_index,const resident_spr_budget* primary_budget) noexcept;
// LAST normal factory only: logical rows plus ONE distinct parallel budget
// group. No duplicated parallel.last cache metrics or SUM of copied LAST rows.
bool write_radius_scoring_last_fields(FILE*,const resident_merger_auto_best_report&) noexcept;
// Validate copied execution/scoring policy and LAST work before any response row.
bool validate_optimizer_execution(const automatic_round_options&,ogi::magic::uint64_t count,
    const resident_merger_auto_best_report* last=nullptr) noexcept;
bool write_optimizer_execution_fields(FILE*,const automatic_round_options&,
    bool include_scan=true) noexcept;
// Whole-call usage and actual LAST generation, appended to the existing row.
bool write_productive_loop_fields(FILE*,const resident_productive_loop_report&,
    ogi::magic::uint64_t count) noexcept;
bool write_candidate_wave_fields(FILE*,const automatic_round_options&,
    const resident_merger_auto_best_report&) noexcept;
// Copied whole-call summary and attempted iteration traces. Initial/refresh/
// stage rows belong ONLY to the LAST iteration; they are not whole-call SUMs.
// Rows=2+attempted_iterations+active_initial+active_refresh+(LAST stage?1:0),
// at most15. Partial I/O failure never rolls back accepted public work.
bool write_merger_optimize_response(FILE*, const char* builder,
                                    const resident_merger_auto_rounds_report&) noexcept;
// One summary, attempted iteration traces and LAST initial/proposal/alternative/
// baseline/memory rows, at most19. All copied bounds are checked before output.
// Public effects precede this writer; partial I/O never rolls them back.
bool write_merger_optimize_random_response(FILE*, const char* builder,
    const resident_merger_random_rounds_report&) noexcept;
// Actual GLOBAL cursor context and before/after progress, plus bounded LAST
// work. At most21 chunk rows; status writes2. Validate before the first byte.
bool write_merger_random_chunk_response(FILE*, const char* builder, bool begin,
    const resident_merger_random_chunk_report&) noexcept;
bool write_merger_random_status_response(FILE*, const char* builder,
    const resident_merger_random_status_report&) noexcept;
}
