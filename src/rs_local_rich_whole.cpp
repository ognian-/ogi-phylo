#include <ogi_phylo/rs_local_induced_optimize.hpp>

namespace ogi_phylo {
// Reuse the verified transaction, with complete grammar/root scope. The
// public proper-part operation and its frozen-exterior scope stay distinct.
bool rs_local_domain::query_rich_whole_selected(rs_local_query_basis expected,
    rs_local_induced_optimize_limits limits,rs_local_induced_optimize_metrics& report,
    error& err,ogi::stop_token cancellation,bool controller_owned) noexcept {
  return optimize_induced_part_selected(expected,__UINT64_MAX__,limits,report,err,
    cancellation,controller_owned,true);
}
} // namespace ogi_phylo
