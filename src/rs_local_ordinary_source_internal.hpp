#pragma once
#include <ogi_phylo/rs_context.hpp>

namespace ogi_phylo::rs_local_ordinary_detail {
struct source_metrics {
  uint64_t work{},copy_bytes{},nodes{},mutations{};
  bool supported{},completed{},cancelled{};
};
// Exact original singleton leaf masks on CURRENT fixed binary topology.
// Internal labels start at reference and convey no score authority: the
// ordinary index and RS gates freshly recompute TOTAL/UA. No graph export,
// source callback, temporary file or borrowed observation span escapes.
struct source_access {
  static bool build(const rs_fold&,graph&,const load_options&,memory_budget& scratch,
                    rs_context_limits,source_metrics&,error&) noexcept;
};
}
