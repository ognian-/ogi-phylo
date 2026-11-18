#pragma once
#include <ogi_phylo/rs_conditional_chart.hpp>

namespace ogi_phylo {
// The selected, original unresolved display. Indices address the caller's
// original graph nodes, including UA; source_id retains its external label.
// logical_begin/count index original_members(), in original child/name order.
// normalized_form is an EXACT clade binding; transparent unaries may share it.
// UA has no free-form binding. No graph or graph-provider pointer is retained.
struct rs_local_original_node {
  int64_t source_id{};node_kind kind{};
  uint64_t parent{__UINT64_MAX__},children_begin{},children_count{};
  uint64_t logical_begin{},logical_count{},first_rank{__UINT64_MAX__};
  uint64_t normalized_form{__UINT64_MAX__};
};
struct rs_local_construction_metrics {
  rs_fold_metrics normalization{};
  rs_score_metrics identity{};
  rs_chart_band band{};
  uint64_t original_nodes{},original_edges{},logical_leaves{},parts{},covered_leaves{},frozen_leaves{};
  // Observed provider transfers: normalizer/buffer growth, materialized
  // original-record/list payloads and explicit staging pushes. Generated
  // scalar metadata writes are not counted as separate copies.
  uint64_t work{},selection_work{},normalization_work{},binding_work{},verification_work{},copy_bytes{};
  bool attempted{},completed{},no_ports{},cancelled{},original_unresolved{true},identity_verified{};
};
// Fresh closed-clade family construction, before binary normalization. On the
// validated laminar original tree, inclusion-maximal eligible proper clades
// are exactly largest-first disjoint selection (equal-member unary chains
// select their highest original node). Expanded condensed names count as
// independent terminals. Auxiliary comb clades are NEVER candidates.
//
// Selected parts are ordered by decreasing logical count, then lexical member
// order. The first is PRIMARY; every PLAN part is mandatory. The complement
// is a retained exact frozen-member list. A no-port construction is successful
// and owns a verified carrier, but cannot initialize a proper-part domain.
//
// The output budget is distinct from the original graph's provider and must
// outlive this owner and any carrier alias/domain made from it. Successful
// construction copies the original display and all raw observations; the
// original graph and its provider can retire. Failed first attempts expose no
// views. WORK includes normalization and fresh full-pattern identity scoring.
// The caller supplies the selected ORIGINAL raw-observation TREE display;
// graph format cannot establish whether a caller already normalized its
// topology or replaced raw masks with chosen labels. A naturally binary
// original is valid. This API does not select a display from an arbitrary DAG.
class rs_local_construction {
  rs_fold carrier_{};
  buffer<rs_local_original_node> original_{};
  buffer<uint64_t> children_{},members_{},selected_{},frozen_{};
  buffer<rs_conditional_port_spec> plan_{};
  rs_local_construction_metrics metrics_{};
  uint64_t ua_{__UINT64_MAX__},root_{__UINT64_MAX__};
  bool attempted_{},ready_{};
 public:
  rs_local_construction() noexcept=default;
  rs_local_construction(const rs_local_construction&)=delete;
  rs_local_construction& operator=(const rs_local_construction&)=delete;
  bool initialize(const graph&,const load_options&,rs_normalization,rs_chart_band,
      rs_context_limits,rs_local_construction_metrics&,error&) noexcept;
  bool usable() const noexcept{return ready_;}
  const rs_fold* carrier_view() const noexcept{return ready_?&carrier_:nullptr;}
  const rs_conditional_port_spec* plan() const noexcept{return ready_?plan_.data():nullptr;}
  size_t plan_count() const noexcept{return ready_?plan_.size():0;}
  uint64_t primary_cut() const noexcept{return ready_&&!plan_.empty()?plan_[0].carrier_cut:__UINT64_MAX__;}
  rs_chart_band band() const noexcept{return ready_?metrics_.band:rs_chart_band{};}
  uint64_t original_ua() const noexcept{return ready_?ua_:__UINT64_MAX__;}
  uint64_t original_root() const noexcept{return ready_?root_:__UINT64_MAX__;}
  const rs_local_original_node* original_node(uint64_t i) const noexcept{return ready_&&i<original_.size()?&original_[size_t(i)]:nullptr;}
  const uint64_t* original_children() const noexcept{return ready_?children_.data():nullptr;}
  const uint64_t* original_members() const noexcept{return ready_?members_.data():nullptr;}
  uint64_t selected_original_node(uint64_t i) const noexcept{return ready_&&i<selected_.size()?selected_[size_t(i)]:__UINT64_MAX__;}
  const uint64_t* frozen_members() const noexcept{return ready_?frozen_.data():nullptr;}
  size_t frozen_count() const noexcept{return ready_?frozen_.size():0;}
  bool inspect(rs_local_construction_metrics&,error&) const noexcept;
};

// Exact restriction means R_S(L)={contract_free_unaries(prune(T,S)): T in L},
// with duplicate rooted topologies identified. It removes absent terminals
// and their incident branches, contracts newly free unary nodes including the
// display root, and retains canonical GLOBAL logical ranks; UA is outside it.
// Closed-clade part construction above uses the exact subtree language and
// unchanged frozen scaffold, so it needs no induced-set extraction heuristic.
// General multi-display grammar restriction is not implemented by that API.
} // namespace ogi_phylo
