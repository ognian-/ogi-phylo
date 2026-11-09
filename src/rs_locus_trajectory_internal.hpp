#pragma once
#include <ogi_phylo/rs_local_spr_search.hpp>

namespace ogi_phylo::rs_local_spr_execution_detail {struct pool;}
namespace ogi_phylo::rs_local_endpoint_detail {class context_profile;}

namespace ogi_phylo::rs_locus_trajectory_detail {
// Synchronous invocation-local pin only. Never serialized or accepted from an
// application caller; the producer fills it after an actual complete score.
struct seed_witness {rs_fold source;rs_score_metrics verification{};};
struct local_endpoint_selection {
  uint64_t temporary_count{},count{},temporary_ordinal[16]{};
};
struct access {
  static memory_budget* backing_memory(const rs_fold&) noexcept;
  static rs_local_spr_outcome multistart(rs_local_spr&,uint64_t,memory_budget&,
      const load_options&,rs_local_spr_search_limits,rs_local_spr_collection&,
      rs_local_spr_search_metrics&,error&,const seed_witness*,bool& seed_reused,
      rs_local_spr_execution_detail::pool* execution=nullptr) noexcept;
  static rs_local_spr_outcome multistart_local(rs_local_spr&,uint64_t,memory_budget&,
      const load_options&,rs_local_spr_search_limits,rs_local_spr_collection&,
      rs_local_spr_search_metrics&,error&,const seed_witness*,bool& seed_reused,
      rs_local_endpoint_detail::context_profile&,uint64_t retain,local_endpoint_selection&,
      rs_local_spr_execution_detail::pool* execution=nullptr) noexcept;
};
} // namespace ogi_phylo::rs_locus_trajectory_detail
