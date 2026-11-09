#pragma once
#include <ogi_phylo/rs_checkpoint.hpp>

namespace ogi_phylo::rs_checkpoint_detail {
// Synchronous private BANK cache view, never a public or wire authority. The
// producer supplies only its actually whole-verified objective co-owned with
// this exact immutable source pin. A contextual endpoint is not sufficient.
// The source wrapper/provider outlives the call; a matching receipt acquires
// its own serial backing pin before use. Mismatches retain eager fallback.
struct source_objective {
  const rs_fold* source{};
  uint64_t total{},ua{};
  bool whole_verified{};
};
// Only the private BANK decoder calls this before a restored donor escapes.
// Source/backing providers outlive all returned observation pins.
struct access {
  static bool share_observations(rs_fold& restored,const rs_fold& carrier,
      memory_budget& query,const rs_checkpoint_limits& limits,uint64_t& work,
      bool& cancelled,error& err) noexcept {
    return restored.share_checkpoint_observations(carrier,query,limits,work,cancelled,err);
  }
  static bool checkpoint_native(const rs_fold& source,const char* path,
      rs_checkpoint_budgets budgets,rs_checkpoint_limits limits,
      rs_checkpoint_metrics& report,error& err,const source_objective* objective) noexcept {
    return source.checkpoint_native_impl(path,budgets,limits,report,err,objective);
  }
};
} // namespace ogi_phylo::rs_checkpoint_detail
