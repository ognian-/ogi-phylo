#pragma once
#include <ogi_phylo/rs_context.hpp>

namespace ogi_phylo {
struct rs_part_family_limits {
  rs_context_limits kernel{};
  uint64_t max_sources{64},max_options{64},max_derivations{100000};
};
struct rs_part_family_metrics {
  rs_status status{rs_status::unavailable};
  rs_context_metrics context{};rs_score_metrics seed_verification{};
  uint64_t anchor_cut{},part_leaves{},slot_leaves[2]{},slot_options[2]{},derivations{};
  uint64_t classes{},sites{},logical_leaves{},sources_checked{},pinned_sources{};
  // Explicit new option/pin-pointer snapshots only. Frozen-context member/row
  // copies and buffer growth remain in the family budget's tracked copies.
  uint64_t work{},context_work{},compatibility_work{},dedup_work{},source_copy_bytes{};
  uint64_t seed_score{},seed_ua_score{};
  bool prepared{},seed_verified{},cancelled{};
};
struct rs_part_display_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t choices[2]{},derivation{},classes{},classes_completed{},sites{},logical_leaves{},part_leaves{};
  uint64_t work{},tiles{},max_tile_classes{},node_class_cells{},contextual_total{};
  uint64_t materialized_nodes{},materialized_clade_members{},topology_copy_bytes{},score{},ua_score{};
  rs_score_metrics verification{};
  bool completed{},materialized{},verified{},cancelled{};
};
struct rs_part_joint_limits {
  rs_context_limits kernel{};
  bool bnb{};
  // Query-local all-class RIGHT attached-response minima; requires BnB.
  bool cache_right{};
};
struct rs_part_joint_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t choices[2]{},selected_derivation{__UINT64_MAX__},derivations{};
  uint64_t classes{},sites{},logical_leaves{},part_leaves{};
  // Identity ordinal0 is scored once; scored+covered=derivations on completion.
  // A visited left prefix branches over its original ordered right options.
  // Bounds cover ALL weighted classes/right completions and are never scores.
  uint64_t candidates_scored{},left_branches{},right_branches{},bounds{},pruned_prefixes{},covered_derivations{};
  uint64_t work{},score_work{},bound_work{},tiles{},max_tile_classes{},node_class_cells{};
  // Cache payload is C four-state rows; charge includes the actual allocation
  // header. Updates count evaluated response/state comparisons, including ties;
  // lookups count cached state reads in prefix bounds. Work/cells include failed
  // extraction prefixes. All storage is query-local and retires before final.
  uint64_t right_cache_rows{},right_cache_payload_bytes{},right_cache_charge_bytes{},right_cache_work{};
  uint64_t right_cache_tiles{},right_cache_node_class_cells{},right_topologies_prepared{},right_cache_options_completed{};
  uint64_t right_cache_response_updates{},right_cache_lookups{};
  uint64_t provisional_gains{},identity_verifications{},incumbents_verified{},identity_work{},incumbent_work{};
  // Temporary copy/work counters include failed attempts; node/class cells
  // count completed full verification sweeps only. Final costs are separate.
  uint64_t incumbent_score_work{},incumbent_node_class_cells{},incumbent_materialized_nodes{},incumbent_topology_copy_bytes{};
  uint64_t output_baseline_bytes{},temporary_restorations{},baseline_total{},score{},ua_score{};
  rs_score_metrics identity_verification{};
  rs_part_display_metrics final_display{};
  bool prepared{},completed{},optimal{},verified{},cancelled{},selected_identity{},improved{},bnb{};
  bool cache_requested{},cache_prepared{};
};
// One proper-clade language with two ordered fixed child slots, bound to ONE
// whole carrier's frozen outside D and full original observation domain.
// This is not a partial rs_fold. Anchor choices are first; exact ordered fixed
// topology duplicates keep their first option. Native cut IDs are live form
// indices, never checkpoint wire IDs. Family and pinned source/observation
// budgets outlive this owner; source wrappers may retire. Mutation is serial.
// Failed initialization may retain private partial allocations/pins until
// destruction, while remaining unusable and publishing no family/display.
// Each native operation has its own supplied work cap; materialize includes
// its tuple DP and full verification. The authored command passes remaining
// limits across selector, initialization and materialization cumulatively.
class rs_part_family {
  struct state;state* data_{};bool attempted_{};
 public:
  rs_part_family() noexcept=default;
  ~rs_part_family();
  rs_part_family(const rs_part_family&)=delete;
  rs_part_family& operator=(const rs_part_family&)=delete;
  bool initialize(const rs_fold& anchor,uint64_t anchor_cut,const rs_fold* const* sources,size_t source_count,
      memory_budget& family,memory_budget& query,rs_part_family_limits,rs_part_family_metrics&,error&) noexcept;
  bool inspect(rs_part_family_metrics&,error&) const noexcept;
  bool usable() const noexcept;
  // RAW I_part=M_left+M_right joins frozen D once over ALL weighted classes.
  // No extra edge/reference closure; contextual_total makes no UA claim.
  bool score_display(uint64_t left,uint64_t right,memory_budget& query,rs_context_limits,
      rs_part_display_metrics&,error&) const noexcept;
  // Splice into the WHOLE scaffold, emit an owned fixed tree and independently
  // verify TOTAL/obtain UA. Result pins observations, not family/option history.
  bool materialize_display(uint64_t left,uint64_t right,rs_fold& destination,const load_options&,
      memory_budget& query,rs_context_limits,rs_part_display_metrics&,error&) const noexcept;
  // Exact row-major product over these two fixed ordered slots. Seed and each
  // strict TOTAL gain are fully verified before updating the bound/UA. BnB
  // joins a tiled all-right relaxation with frozen D once at each left prefix;
  // OFF visits the identical domain/order without bound pruning. First TOTAL
  // ties persist. All repeated operations share this supplied work cap and
  // existing byte budgets; every censor withdraws destination and totals.
  // Optional RIGHT minima cover all classes in O(C) query storage, prepared
  // once across right options; uncached ON and OFF retain their old behavior.
  bool optimize(rs_fold& destination,const load_options&,memory_budget& query,rs_part_joint_limits,
      rs_part_joint_metrics&,error&) const noexcept;
};
} // namespace ogi_phylo
