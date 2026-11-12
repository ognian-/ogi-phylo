#pragma once
#include "rs_local_contributor_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
struct epoch;
// Common finite planner for moderate acquisition and current-owner part
// refinement on legacy/moderate owners. Reads and throwaway immutable queries
// consume REPORT.work now. RESERVE is a checked upper bound, never spent WORK.
// No provider/owner/view survives this synchronous call.
bool staging_headroom(const rs_fold&,const values&,const epoch&,
    uint64_t selected_members,uint64_t protected_cuts,memory_budget& scratch,
    rs_context_limits,uint64_t& reserve,metrics& report,error&,uint64_t endpoint_count=2) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
