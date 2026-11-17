#pragma once
#include <ogi_phylo/rs_local_scaffold.hpp>

namespace ogi_phylo {
using rs_scaffold_spr_spec=rs_scaffold_nni_spec;
using rs_scaffold_spr_budgets=rs_scaffold_nni_budgets;
using rs_scaffold_spr_endpoint=rs_scaffold_nni_endpoint;
struct rs_scaffold_spr_limits {
  rs_context_limits kernel{.tile_classes=64};
  uint64_t max_atoms{64},max_neighborhoods{64},max_candidates{1000000},retain{2};
};
struct rs_scaffold_spr_pair_observation {
  uint64_t neighborhood{},cut{},target{},total{},ua{};
  // Exact current compact basis: preorder (0,input atom ordinal)/(1,0).
  // Cut/target are BFS node indices reconstructed from that canonical key;
  // none of these coordinates are global leaf ranks or native form IDs.
  // This span borrows only the callback. Copy bounded values if needed later.
  const uint64_t* basis_words{};size_t basis_word_count{};
};
struct rs_scaffold_spr_observer {
  // Optional bounded observation only. Callback/context borrow initialize;
  // no reentry, cancellation, mutation of owner/source/providers, or resource
  // control is permitted. Consumer storage/work is the caller's responsibility.
  void* context{};
  void (*completed_pair)(void*,const rs_scaffold_spr_pair_observation&) noexcept{};
  uint64_t max_records{};
};
struct rs_scaffold_spr_counters {
  // Cumulative entered cuts, fully reduced complete legal cuts, encountered
  // legal pairs and completed all-pattern pair objectives. Identity objectives
  // are additional entries in search.candidates, never in pairs_completed.
  uint64_t cuts_attempted{},cuts_completed{},pairs_available{},pairs_completed{};
  uint64_t observations_emitted{},observation_work{};bool observation_saturated{};
};
struct rs_scaffold_spr_metrics {
  rs_scaffold_nni_metrics search{};rs_scaffold_spr_counters spr{};
};
// Exact rooted SPR of immutable complete atoms. The existing typed geometry,
// providers and expanded endpoint format are shared; atom IDs stay private.
// Scalar bounds match the NNI route, but a neighborhood is all legal rooted
// cut/target pairs. No warm or numerical archive continuation is implied.
// spec.whole_envelope explicitly includes every logical leaf and closes only
// the fixed reference-UA boundary; the default remains a proper envelope.
// Noncancelled resource stops may expose only prior complete retained keys;
// they prove no plateau. Every completed objective remains charged on failure.
class rs_scaffold_spr {
  rs_scaffold_nni engine_;
 public:
  rs_scaffold_spr() noexcept=default;
  rs_scaffold_spr(const rs_scaffold_spr&)=delete;
  rs_scaffold_spr& operator=(const rs_scaffold_spr&)=delete;
  bool initialize(const rs_fold&,rs_scaffold_spr_spec,rs_scaffold_spr_budgets,
      rs_scaffold_spr_limits,rs_scaffold_spr_metrics&,error&,rs_scaffold_spr_observer={}) noexcept;
  bool endpoint(uint64_t index,rs_scaffold_spr_endpoint& out,error& err) const noexcept {
    return engine_.endpoint(index,out,err);
  }
  bool inspect(rs_scaffold_spr_metrics&,error&) const noexcept;
  void reset() noexcept {engine_.reset();}
};
} // namespace ogi_phylo
