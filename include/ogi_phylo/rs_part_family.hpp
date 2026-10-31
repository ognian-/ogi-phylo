#pragma once
#include <ogi_phylo/rs_context.hpp>

namespace ogi_phylo {
struct rs_part_family_limits {
  rs_context_limits kernel{};
  uint64_t max_sources{64},max_options{64},max_derivations{100000};
};
struct rs_part_partition_metrics {
  uint64_t slot_leaves[2]{},slot_options[2]{},derivation_offset{},derivations{};
};
struct rs_part_option_view {
  const rs_fold* source{};uint64_t node{__UINT64_MAX__};
};
struct rs_part_family_metrics {
  rs_status status{rs_status::unavailable};
  rs_context_metrics context{};rs_score_metrics seed_verification{};
  uint64_t anchor_cut{},part_leaves{},slot_leaves[2]{},slot_options[2]{},derivations{};
  // Legacy slot fields describe partition0. Per-partition rows remain owned
  // by the family and are copied through inspect_partition; strict has only p0.
  uint64_t partition_count{};
  uint64_t classes{},sites{},logical_leaves{},sources_checked{},pinned_sources{};
  // Explicit new option/pin/partition-pointer snapshots only. Frozen-context member/row
  // copies and buffer growth remain in the family budget's tracked copies.
  uint64_t work{},context_work{},compatibility_work{},dedup_work{},source_copy_bytes{};
  uint64_t seed_score{},seed_ua_score{};
  bool prepared{},seed_verified{},cancelled{};
};
struct rs_part_display_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t choices[2]{},derivation{},classes{},classes_completed{},sites{},logical_leaves{},part_leaves{};
  uint64_t partition{},partition_derivation{};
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
  // Proper tile-prefix bounds may stop at verified UB using a zero lower
  // bound for all unconsumed classes. Requires BnB and the full RIGHT cache.
  bool bound_early_cut{};
};
struct rs_part_joint_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t choices[2]{},selected_derivation{__UINT64_MAX__},derivations{};
  uint64_t partition_count{},selected_partition{__UINT64_MAX__},selected_partition_derivation{},partition_branches{};
  uint64_t classes{},sites{},logical_leaves{},part_leaves{};
  // Identity ordinal0 is scored once; scored+covered=derivations on completion.
  // A visited left prefix branches over its original ordered right options.
  // Bounds cover ALL weighted classes/right completions and are never scores.
  uint64_t candidates_scored{},left_branches{},right_branches{},bounds{},pruned_prefixes{},covered_derivations{};
  uint64_t work{},score_work{},bound_work{},tiles{},max_tile_classes{},node_class_cells{};
  // Cache payload is C four-state rows; charge includes the actual allocation
  // header. Updates count evaluated response/state comparisons, including ties;
  // lookups count cached state reads in prefix bounds. Work/cells include failed
  // extraction prefixes. One C-row allocation is reset/reused per partition;
  // rows/payload/charge describe its peak, while operation counters aggregate
  // across partitions. All storage retires before final output.
  uint64_t right_cache_rows{},right_cache_payload_bytes{},right_cache_charge_bytes{},right_cache_work{};
  uint64_t right_cache_tiles{},right_cache_node_class_cells{},right_topologies_prepared{},right_cache_options_completed{};
  uint64_t right_cache_response_updates{},right_cache_lookups{};
  uint64_t right_cache_partitions_prepared{};
  // Explicit early mode only: tiles count successful LEFT kernel loads,
  // classes count completed weighted joins, including later failed bounds.
  // Each proper tile-prefix check costs one work unit. Genuine early cuts
  // skip at least one class/tile; all remaining nonnegative costs have LB0.
  // On completed search, consumed+skipped=classes*bounds; tile counts sum
  // to ceil(classes/tile_width)*bounds. These are diagnostics, never scores.
  uint64_t bound_class_cells{},bound_tiles{},bound_checks{},bound_early_cuts{};
  uint64_t bound_skipped_classes{},bound_skipped_tiles{},bound_tail_lower_bound{};
  uint64_t provisional_gains{},identity_verifications{},incumbents_verified{},identity_work{},incumbent_work{};
  // Temporary copy/work counters include failed attempts; node/class cells
  // count completed full verification sweeps only. Final costs are separate.
  uint64_t incumbent_score_work{},incumbent_node_class_cells{},incumbent_materialized_nodes{},incumbent_topology_copy_bytes{};
  uint64_t incumbent_materialized_clade_members{};
  uint64_t output_baseline_bytes{},temporary_restorations{},baseline_total{},score{},ua_score{};
  rs_score_metrics identity_verification{};
  rs_part_display_metrics final_display{};
  bool prepared{},completed{},optimal{},verified{},cancelled{},selected_identity{},improved{},bnb{};
  // cache_prepared means at least one partition completed extraction. BnB
  // skips cache/bound traversal of identity-only p0 after full seed scoring;
  // a singleton-only cached search requests but never prepares its cache.
  bool cache_requested{},cache_prepared{};
  bool bound_early_cut_requested{};
};
// Owned numbers only, published together after a complete search. Verification
// refers to the independent whole seed or strict-incumbent witness; selection
// neither emits an owned display nor performs a fresh final-display score.
struct rs_part_joint_selection {
  uint64_t partition{__UINT64_MAX__},choices[2]{},partition_derivation{},derivation{__UINT64_MAX__};
  uint64_t score{},ua_score{};
  bool completed{},verified{};
};
// Value-only phases of one immediate construction/correspondence/search.
// Preparation constructs the domain/context without a separate whole seed;
// search performs that fresh whole check before any UB. No family escapes.
struct rs_part_prepare_select_metrics {
  rs_part_family_metrics preparation{};rs_part_joint_metrics search{};
  uint64_t work{},correspondence_work{};
  bool correspondence_completed{},completed{},cancelled{};
};
struct rs_part_pair_choice {
  uint64_t partition{},left{},right{},derivation{};
};
struct rs_part_pair_display_metrics {
  uint64_t work{},materialized_nodes{},materialized_clade_members{},topology_copy_bytes{};
  rs_score_metrics verification{};bool cancelled{},completed{},verified{};
  rs_status status{rs_status::unavailable};
};
struct rs_part_pair_metrics {
  rs_status status{rs_status::unavailable};
  rs_part_pair_choice selected[2]{};
  rs_part_partition_metrics selected_row[2]{};
  uint64_t anchor_cut[2]{},side_derivations[2]{},partition_count[2]{};
  uint64_t derivations{},selected_derivation{__UINT64_MAX__},classes{},sites{},logical_leaves{};
  uint64_t candidates_scored{},identity_verifications{},incumbents_verified{};
  uint64_t work{},identity_work{},candidate_work{},final_work{},temporary_restorations{},output_baseline_bytes{};
  // Actual emission/copy counts across temporary candidates and final output.
  uint64_t materialized_nodes{},materialized_clade_members{},topology_copy_bytes{};
  uint64_t baseline_total{},score{},ua_score{};
  rs_score_metrics identity_verification{},verification{};
  bool prepared{},completed{},optimal{},verified{},cancelled{},selected_identity{},improved{};
};
// One proper-clade language with alternative ordered binary root partitions,
// each having two fixed child slots, bound to ONE whole carrier's frozen
// outside D and full original observation domain.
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
  using pair_display=rs_part_pair_display_metrics;
  enum class finish_policy : uint8_t {owned_display,numeric_selection,prepared_numeric_selection};
  enum class seed_policy : uint8_t {verify_preparation,immediate_search};
  bool optimize_selected(finish_policy,rs_fold*,rs_part_joint_selection*,const load_options&,
      memory_budget&,rs_part_joint_limits,rs_part_joint_metrics&,error&) const noexcept;
  bool initialize_selected(const rs_fold&,uint64_t,const rs_fold* const*,size_t,
      memory_budget&,memory_budget&,rs_part_family_limits,rs_part_family_metrics&,bool,seed_policy,error&) noexcept;
  bool materialize_disjoint(const rs_part_family&,const rs_part_pair_choice (&)[2],rs_fold&,
      const load_options&,memory_budget&,rs_context_limits,pair_display&,error&) const noexcept;
 public:
  rs_part_family() noexcept=default;
  ~rs_part_family();
  rs_part_family(const rs_part_family&)=delete;
  rs_part_family& operator=(const rs_part_family&)=delete;
  bool initialize(const rs_fold& anchor,uint64_t anchor_cut,const rs_fold* const* sources,size_t source_count,
      memory_budget& family,memory_budget& query,rs_part_family_limits,rs_part_family_metrics&,error&) noexcept;
  // Opt-in domain: at most64 external donors under the supplied source cap.
  // Exact ordered child-member
  // matches union slot options; different partitions remain alternatives.
  // initialize() retains its strict original ordered-child membership fence.
  bool initialize_partitioned(const rs_fold& anchor,uint64_t anchor_cut,const rs_fold* const* sources,size_t source_count,
      memory_budget& family,memory_budget& query,rs_part_family_limits,rs_part_family_metrics&,error&) noexcept;
  bool inspect(rs_part_family_metrics&,error&) const noexcept;
  bool inspect_partition(uint64_t,rs_part_partition_metrics&,error&) const noexcept;
  // Borrowed fixed source/node, valid only while this family remains alive.
  // Existing fixed accessors expose the exact canonical member identities.
  bool inspect_option(uint64_t partition,uint64_t slot,uint64_t choice,rs_part_option_view&,error&) const noexcept;
  bool usable() const noexcept;
  // RAW I_part=M_left+M_right joins frozen D once over ALL weighted classes.
  // No extra edge/reference closure; contextual_total makes no UA claim.
  bool score_display(uint64_t left,uint64_t right,memory_budget& query,rs_context_limits,
      rs_part_display_metrics&,error&) const noexcept;
  bool score_display(uint64_t partition,uint64_t left,uint64_t right,memory_budget& query,rs_context_limits,
      rs_part_display_metrics&,error&) const noexcept;
  // Splice into the WHOLE scaffold, emit an owned fixed tree and independently
  // verify TOTAL/obtain UA. Result pins observations, not family/option history.
  bool materialize_display(uint64_t left,uint64_t right,rs_fold& destination,const load_options&,
      memory_budget& query,rs_context_limits,rs_part_display_metrics&,error&) const noexcept;
  bool materialize_display(uint64_t partition,uint64_t left,uint64_t right,rs_fold& destination,const load_options&,
      memory_budget& query,rs_context_limits,rs_part_display_metrics&,error&) const noexcept;
  // Exact sum of row-major partition products in first-contributor order.
  // Only p0(0,0) is identity. Legacy display overloads select partition0.
  // Seed and each strict TOTAL gain are fully verified before updating UB/UA.
  // BnB joins a tiled all-right relaxation with frozen D once at each left prefix;
  // OFF visits the identical domain/order without bound pruning. First TOTAL
  // ties persist. All repeated operations share this supplied work cap and
  // existing byte budgets; every censor withdraws destination and totals.
  // Optional RIGHT minima cover all classes in O(C) query storage, prepared
  // once across each partition's right options, never across partitions;
  // uncached ON and OFF retain their old behavior.
  // Explicit early mode may stop a proper class-tile prefix once its weighted
  // LB reaches verified UB; remaining classes stay in scope with tail LB0.
  bool optimize(rs_fold& destination,const load_options&,memory_budget& query,rs_part_joint_limits,
      rs_part_joint_metrics&,error&) const noexcept;
  // Same search/independent seed and strict-incumbent whole verification,
  // finishing with staged numbers instead of a discarded owned display.
  // The output budget is still required for temporary incumbent witnesses.
  // Failure leaves selection untouched. Metrics describe completed search;
  // metrics.verified and final_display remain false without an owned finish.
  bool select(rs_part_joint_selection& selection,const load_options& incumbent_output,
      memory_budget& query,rs_part_joint_limits,rs_part_joint_metrics&,error&) const noexcept;
  // Immediate conditioned BnB: own a private ephemeral family, check its
  // ordered domain against expected, and obtain a fresh whole search seed.
  // Current and expected carriers must delegate the SAME observation backing.
  // One limits.kernel cap covers construction, correspondence and search.
  // Failure leaves selection untouched; no usable/unverified family escapes.
  static bool prepare_and_select(const rs_fold& current,uint64_t cut,const rs_fold* const* sources,size_t source_count,
      const rs_part_family& expected,bool partitioned,bool cache_right,memory_budget& family,memory_budget& query,
      const load_options& incumbent_output,rs_part_family_limits,rs_part_joint_selection&,
      rs_part_prepare_select_metrics&,error&) noexcept;
  // Exhaustive A-major/B-minor product on the SAME immutable carrier and two
  // disjoint proper clades. Simultaneously splice both selections and fully
  // score every whole tuple; contextual whole scores are never added. The
  // identity is fully scored once, strict TOTAL gains alone update the tuple,
  // and final owned emission is independently scored again. No BnB/cache.
  bool optimize_disjoint(const rs_part_family& second,rs_fold& destination,const load_options&,
      memory_budget& query,rs_context_limits,uint64_t max_derivations,rs_part_pair_metrics&,error&) const noexcept;
  // One checked ORIGINAL tuple, emitted through the same simultaneous splicer.
  // Full verification grants a display, never a claim that it is an optimum.
  bool materialize_disjoint_display(const rs_part_family& second,const rs_part_pair_choice (&)[2],
      rs_fold& destination,const load_options&,memory_budget& query,rs_context_limits,
      rs_part_pair_display_metrics&,error&) const noexcept;
};
} // namespace ogi_phylo
