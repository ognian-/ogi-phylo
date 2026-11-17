#pragma once
#include "rs_local_contributor_internal.hpp"
#include "rs_local_endpoint_context_internal.hpp"
#include <ogi_phylo/spr.hpp>

namespace ogi_phylo::rs_local_contributor_detail {
struct ordinary_bridge_metrics {
  uint64_t work{},copy_bytes{},observation_work{},context_work{},mask_cells{},captured_nodes{};
  uint64_t context_identity_objectives{},conditional_objectives{};
  bool completed{},cancelled{},context_reused{};
};
// One synchronous enrichment invocation. Owners/providers and immutable
// carrier/model/graph baseline survive this bridge; pending trial borrows end
// before ordinary rollback. Only endpoint-owned words/members may escape.
class ordinary_bridge {
  struct cached_context;
  struct port_binding {uint64_t native{none},cut{none},parent{none},depth{},preorder{};range members{};rs_conditional_port_role role{};};
  memory_budget& owner_;memory_budget& context_owner_;memory_budget& scratch_;
  const rs_fold* carrier_{};const graph* source_{};
  buffer<uint64_t> ranks_,order_,enter_,leave_,ancestor_,minimum_,members_,parents_,siblings_;
  uint64_t part_{none},cut_{none};bool ready_{};
  buffer<port_binding> ports_;
  buffer<uint64_t> protected_cuts_;
  buffer<uint64_t> support_members_;
  buffer<cached_context*> contexts_;
  cached_context* active_context_{};
 public:
  ordinary_bridge(memory_budget& owner,memory_budget& context,memory_budget& scratch) noexcept
    :owner_{owner},context_owner_{context},scratch_{scratch},ranks_{owner},order_{owner},enter_{owner},
     leave_{owner},ancestor_{owner},minimum_{owner},members_{owner},parents_{owner},siblings_{owner},
     ports_{owner},protected_cuts_{owner},support_members_{owner},contexts_{owner}{}
  ~ordinary_bridge();
  ordinary_bridge(const ordinary_bridge&)=delete;ordinary_bridge& operator=(const ordinary_bridge&)=delete;
  bool initialize(const rs_fold&,const values&,uint64_t port,const graph&,const working_tree&,
      rs_context_limits,ordinary_bridge_metrics&,error&,bool prepare_context=true) noexcept;
  bool select_part(const rs_fold&,const values&,uint64_t,rs_context_limits,ordinary_bridge_metrics&,error&) noexcept;
  uint64_t prepared_contexts() const noexcept;
  // Successful binding already proves original singleton mask/genome equality
  // and the full unit-site/class-multiplicity domain. No projected ambiguity.
  bool source_eligible(uint64_t src) const noexcept;
  bool context_baseline(uint64_t& total,uint64_t& ua,error&) const noexcept;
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
