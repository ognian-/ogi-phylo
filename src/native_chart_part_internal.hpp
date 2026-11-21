#pragma once
#include <ogi_phylo/native_chart_part.hpp>

namespace ogi_phylo::native_context_detail {
// Only the joined selector calls this after rank_native_chart_part_candidates
// actually validated this SAME immutable Source object earlier in the call.
// No caller-supplied public flag/receipt can enter this internal reuse seam.
bool extract_validated_chart_part(const graph&,uint64_t,graph&,const load_options&,
 memory_budget&,native_chart_part_extraction_limits,const validation_metrics&,
 native_chart_part_extraction_report&,error&,ogi::stop_token) noexcept;
}
