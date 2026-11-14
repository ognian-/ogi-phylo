#pragma once
#include "rs_local_contributor_internal.hpp"
#include "rs_local_endpoint_context_internal.hpp"
#include <ogi_phylo/spr.hpp>

namespace ogi_phylo::rs_local_contributor_detail {
struct ordinary_bridge_metrics {
  uint64_t work{},copy_bytes{},observation_work{},context_work{},mask_cells{},captured_nodes{};
  uint64_t context_identity_objectives{},conditional_objectives{};
  bool completed{},cancelled{};
};
// One synchronous enrichment invocation. Owners/providers and immutable
// carrier/model/graph baseline survive this bridge; pending trial borrows end
// before ordinary rollback. Only endpoint-owned words/members may escape.
class ordinary_bridge {
  memory_budget& owner_;memory_budget& context_owner_;memory_budget& scratch_;
  const rs_fold* carrier_{};const graph* source_{};
  buffer<uint64_t> ranks_,order_,enter_,leave_,ancestor_,minimum_,members_,parents_,siblings_;
  uint64_t part_{none},cut_{none};bool ready_{};
  rs_context context_;
  rs_local_endpoint_detail::context_profile profile_;
 public:
  ordinary_bridge(memory_budget& owner,memory_budget& context,memory_budget& scratch) noexcept
    :owner_{owner},context_owner_{context},scratch_{scratch},ranks_{owner},order_{owner},enter_{owner},
     leave_{owner},ancestor_{owner},minimum_{owner},members_{owner},parents_{owner},siblings_{owner},profile_{context}{}
  ordinary_bridge(const ordinary_bridge&)=delete;ordinary_bridge& operator=(const ordinary_bridge&)=delete;
  bool initialize(const rs_fold&,const values&,uint64_t port,const graph&,const working_tree&,
      rs_context_limits,ordinary_bridge_metrics&,error&) noexcept;
  bool legal(uint64_t src,uint64_t dst) const noexcept;
  uint64_t cut() const noexcept {return ready_?cut_:none;}
  uint64_t part() const noexcept {return ready_?part_:none;}
  // Endpoint storage uses this bridge's OWNER for explicit copy attribution.
  bool capture(const working_tree& pending,const spr_result&,endpoint&,
      rs_context_limits,ordinary_bridge_metrics&,error&) const noexcept;
  // One exact full-pattern contextual F/G closure. This is reported separately
  // from whole RS J; the enclosing domain owns objective accounting policy.
  bool score(endpoint&,rs_context_limits,ordinary_bridge_metrics&,error&) const noexcept;
};
}
