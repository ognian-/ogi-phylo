#pragma once
#include "rs_local_contributor_internal.hpp"

namespace ogi_phylo {
struct rs_local_scaffold_access {
  static bool materialize(const rs_fold&,uint64_t,const rs_local_contributor_detail::endpoint&,
      rs_fold&,const load_options&,memory_budget&,rs_context_limits,uint64_t&,bool&,
      rs_joint_metrics&,error&) noexcept;
};
} // namespace ogi_phylo
