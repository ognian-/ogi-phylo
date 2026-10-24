#pragma once

#include <ogi/magic/cstdint.hpp>
#include <stdio.h>

namespace ogi_phylo::larch3 {
struct resident_subdag_prepared_final_report;
// Copied successful transaction only. At most 15 rows: summary, BASE+N inputs,
// D donors, U preparations, N stages and one retained-transfer summary.
// Stage work is a delta; shared map capacities and session totals are not sums.
bool write_subdags_final_prepared_response(FILE*, const char* destination,
    const resident_subdag_prepared_final_report&) noexcept;
}
