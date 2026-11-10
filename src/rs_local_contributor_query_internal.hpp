#pragma once
#include "rs_local_contributor_epoch.hpp"
#include <ogi_phylo/rs_local_contributors.hpp>

namespace ogi_phylo::rs_local_contributor_detail {
struct query_state {
  bool bound{};rs_chart_session_limits policy{};
  rs_local_query_summary summary{};
};
// Five aggregate cells plus the last record's 22 fixed-u64 wire cells.
inline constexpr uint64_t query_summary_cells=27;
bool validate_query(const query_state&,const values&,const epoch&,uint64_t total,uint64_t ua,
    rs_context_limits,metrics&,error&) noexcept;
bool query_payload(codec,query_state&,const values&,const epoch&,uint64_t total,uint64_t ua,
    rs_context_limits,metrics&,error&) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
