#pragma once
#include <ogi_phylo/rs_local_spr_search.hpp>

namespace ogi_phylo::rs_local_spr_execution_detail {struct pool;}
namespace ogi_phylo::rs_local_endpoint_detail {class context_profile;}
namespace ogi_phylo::rs_local_contributor_detail {struct backing_record;}
namespace ogi_phylo::rs_local_contributor_detail {class collection;struct endpoint;}

namespace ogi_phylo::rs_locus_trajectory_detail {
// Synchronous invocation-local pin only. Never serialized or accepted from an
// application caller; the producer fills it after an actual complete score.
struct seed_witness {rs_fold source;rs_score_metrics verification{};};
struct local_endpoint_selection {
  uint64_t temporary_count{},count{},temporary_ordinal[16]{};
};
struct access {
  static bool observe_backings(const rs_fold* const*,size_t,memory_budget&,
      buffer<rs_local_contributor_detail::backing_record>&,rs_context_limits,
      uint64_t& work,bool& cancelled,error&) noexcept;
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
  // The seed verification describes only the current carrier. Every completed
  // start remains contextual_exact/verified=false; selected_donor indexes this
  // structural collection rather than a collection of whole verified folds.
  static rs_local_spr_outcome multistart_structural(rs_local_spr&,uint64_t,memory_budget&,
      rs_local_spr_search_limits,rs_local_contributor_detail::collection&,rs_local_spr_search_metrics&,error&,
      const seed_witness*,bool& seed_reused,rs_local_endpoint_detail::context_profile&,uint64_t retain,
      rs_local_spr_execution_detail::pool* execution=nullptr) noexcept;
  // Structural emission only. No score, verification flag or private whole
  // receipt is produced; the caller supplies its fresh whole gate afterward.
  static bool materialize_structural(const rs_local_spr&,const rs_local_contributor_detail::endpoint&,
      rs_fold&,const load_options&,rs_context_limits,rs_joint_metrics&,uint64_t& work,bool& cancelled,error&) noexcept;
};
} // namespace ogi_phylo::rs_locus_trajectory_detail
