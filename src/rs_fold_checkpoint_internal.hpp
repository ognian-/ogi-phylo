#pragma once
#include <ogi_phylo/rs_checkpoint.hpp>

namespace ogi_phylo::rs_checkpoint_detail {
// Only the private BANK decoder calls this before a restored donor escapes.
// Source/backing providers outlive all returned observation pins.
struct access {
  static bool share_observations(rs_fold& restored,const rs_fold& carrier,
      memory_budget& query,const rs_checkpoint_limits& limits,uint64_t& work,
      bool& cancelled,error& err) noexcept {
    return restored.share_checkpoint_observations(carrier,query,limits,work,cancelled,err);
  }
};
} // namespace ogi_phylo::rs_checkpoint_detail
