#pragma once
#include "rs_local_contributor_search.hpp"
#include "rs_local_endpoint_context_internal.hpp"
#include <ogi_phylo/rs_local_refinement.hpp>
namespace ogi_phylo::rs_local_refinement_detail {
struct access {
  static bool initialize(rs_local_spr&,const rs_context&,const uint64_t*,size_t,
      const rs_local_contributor_detail::endpoint&,memory_budget&,memory_budget&,rs_local_spr_limits,
      rs_local_spr_preparation_metrics&,error&) noexcept;
  static bool search(rs_local_spr&,const rs_local_endpoint_detail::context_profile&,
      rs_local_refinement_limits,rs_local_contributor_detail::collection&,
      rs_local_refinement_metrics&,rs_local_refinement_record&,error&) noexcept;
};
}
