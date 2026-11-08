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
// Retained/cumulative preparation-origin snapshot, including sources_checked.
// Unchanged-family append preserves it; current roster growth and fresh checks
// are reported separately by rs_part_family_append_metrics below.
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
// Fresh incremental-append execution only. The separate family preparation
// snapshot describes retained/cumulative construction origin; its historical
// context/seed work must not be added to this operation's work allowance.
struct rs_part_family_append_metrics {
  uint64_t work{},compatibility_work{},classification_work{},metadata_copy_bytes{};
  uint64_t sources_before{},sources_after{},new_options{},new_partitions{},context_rows_reused{};
  bool attempted{},completed{},family_reused{},context_reused{},seed_reused{},cancelled{};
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
  // Explicit early mode only: tiles count consumed bound-join tiles; LEFT
  // loads coincide on uncached-LEFT paths. Classes count completed weighted
  // joins, including later failed bounds. Eager LEFT filling is separate.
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
// Three disjoint proper clades; original pair records keep their layout.
struct rs_part_triple_metrics {
  rs_status status{rs_status::unavailable};
  rs_part_pair_choice selected[3]{};
  rs_part_partition_metrics selected_row[3]{};
  uint64_t anchor_cut[3]{},side_derivations[3]{},partition_count[3]{};
  uint64_t derivations{},selected_derivation{__UINT64_MAX__},classes{},sites{},logical_leaves{};
  uint64_t candidates_scored{},identity_verifications{},incumbents_verified{};
  uint64_t work{},identity_work{},candidate_work{},final_work{},temporary_restorations{},output_baseline_bytes{};
  // Actual emission/copy counts across temporary candidates and final output.
  uint64_t materialized_nodes{},materialized_clade_members{},topology_copy_bytes{};
  uint64_t baseline_total{},score{},ua_score{};
  rs_score_metrics identity_verification{},verification{};
  bool prepared{},completed{},optimal{},verified{},cancelled{},selected_identity{},improved{};
};
// A separate source-owned fixed3 global-incumbent search. Phase work fields
// partition work except verification/context/binding diagnostics, which are subsets.
struct rs_part_triple_global_metrics {
  uint64_t prefixes_started{},prefixes_completed{},ab_materializations{},original_ab_reuses{},working_restorations{};
  uint64_t control_work{},ab_work{},ab_verification_work{},c_selector_work{},c_preparation_work{},c_correspondence_work{};
  uint64_t c_rebuilds{},c_preparation_seed_verifications{},c_context_work{},c_context_binding_work{};
  uint64_t c_context_inside_reuses{},c_context_reused_forms{},c_context_evaluated_forms{},c_context_reused_classes{};
  uint64_t bound_work{},bounds{},bound_tiles{},bound_node_class_cells{},left_branches{},right_branches{};
  uint64_t pruned_prefixes{},covered_derivations{},candidate_score_work{},candidate_tiles{},candidate_node_class_cells{};
  uint64_t provisional_gains{},incumbent_work{},incumbent_score_work{},incumbent_node_class_cells{};
  // Active selected-A raw profile; work is already in context/control phases.
  uint64_t a_profile_fills{},a_profile_hits{},a_profile_capture_classes{},a_profile_replay_classes{};
  uint64_t a_profile_work{},a_profile_peak_payload_bytes{},a_profile_peak_charge_bytes{},a_profile_retirements{};
  // One first-nonidentity-B lane; work is also a context/control subset.
  uint64_t b_profile_fills{},b_profile_hits{},b_profile_capture_classes{},b_profile_replay_classes{};
  uint64_t b_profile_work{},b_profile_peak_payload_bytes{},b_profile_peak_charge_bytes{},b_profile_retirements{};
};
// Actual-count fixed-scaffold ports. Native cut IDs are current carrier form
// IDs; each tuple names one correlated partition and its ordered slot choices.
struct rs_scaffold_part {uint64_t cut{},partition{},left{},right{};};
enum class rs_scaffold_outcome : uint8_t {unavailable,retained_incomplete,complete};
enum class rs_scaffold_search_mode : uint8_t {exhaustive,prefix_bnb};
struct rs_scaffold_part_metrics {
  rs_scaffold_part requested{};
  uint64_t ordinal{},part_leaves{},partition_begin{},partition_count{},derivations{};
  uint64_t returned_partition{},returned_left{},returned_right{};
};
struct rs_scaffold_partition_metrics {
  uint64_t part{},partition{},slot_leaves[2]{},slot_options[2]{},derivation_offset{},derivations{};
};
// One actual prefix/leaf attempt. Parent is a row index, never a borrowed
// address. Rank/span describe the original lexical language, including any
// already visited identity; covered counts only newly pruned descendants.
struct rs_scaffold_prefix_metrics {
  uint64_t parent{__UINT64_MAX__},depth{},part{},partition{},left{},right{};
  uint64_t lower_bound{},upper_bound{},work{},tiles{},classes_completed{},node_class_cells{};
  uint64_t ordinal{__UINT64_MAX__},derivations{},covered_derivations{};
  bool completed{},lower_bound_available{},pruned{},leaf{};
  bool ordinal_available{},derivations_available{},covered_count_available{};
};
// Optional value-only rows. The caller's explicit budget outlives this trace
// and differs from domain/query/output/source budgets. A new operation resets
// its previous buffers before preparing rows; no borrowed source pin escapes.
struct rs_scaffold_trace {
  memory_budget* memory{};
  buffer<rs_scaffold_part_metrics> parts;
  buffer<rs_scaffold_partition_metrics> partitions;
  buffer<rs_scaffold_prefix_metrics> prefixes;
  uint64_t copy_bytes{},capacity_bytes{},charge_bytes{};
  bool completed{};
  explicit rs_scaffold_trace(memory_budget& owner) noexcept
    :memory{&owner},parts{owner},partitions{owner},prefixes{owner}{}
  void reset() noexcept {
    if(memory){parts=buffer<rs_scaffold_part_metrics>{*memory};partitions=buffer<rs_scaffold_partition_metrics>{*memory};prefixes=buffer<rs_scaffold_prefix_metrics>{*memory};}
    copy_bytes=capacity_bytes=charge_bytes=0;completed=false;
  }
};
struct rs_scaffold_metrics {
  rs_status status{rs_status::unavailable};
  rs_scaffold_outcome outcome{rs_scaffold_outcome::unavailable};
  error stop_error{};
  uint64_t part_count{},parts_completed{},source_count{},sources_checked{},pinned_sources{};
  uint64_t classes{},sites{},logical_leaves{},partitions{},slot_options{},derivations{};
  uint64_t compiled_nodes{},compiled_partitions{},compiled_slots{},compiled_alternatives{};
  uint64_t work{},binding_work{},compile_work{},seed_work{},envelope_work{},fixed_work{},selected_work{},control_work{};
  // Already included in seed_work/selected_work, never an additional phase.
  uint64_t verification_work{};
  uint64_t envelope_tiles{},envelope_classes_completed{},envelope_node_class_cells{};
  uint64_t fixed_tiles{},fixed_classes_completed{},fixed_node_class_cells{},max_tile_classes{};
  uint64_t lower_bound{},upper_bound{},fixed_total{};
  uint64_t materialized_nodes{},materialized_clade_members{},topology_copy_bytes{},source_copy_bytes{};
  uint64_t trace_copy_bytes{},trace_capacity_bytes{},trace_charge_bytes{};
  rs_score_metrics seed_verification{},selected_verification{},verification{};
  bool domain_complete{},count_available{},lower_bound_available{},fixed_complete{};
  bool requested_identity{},requested_complete{},returned_identity{},witness_verified{};
  bool completed{},equal_bounds{},cancelled{};
};
enum class rs_scaffold_optimize_stop : uint8_t {
  none,root_bound,exhausted,witness_limit,resource_limit,cancelled,invalid
};
// The initial packet is the actual identity bounds operation, including its
// fixed pass. Extra tuple passes and witness attempts are separate executions.
// Work is initial.work+setup_work+control_work+fixed_work+witness_work+
// profile_work+bound_work. The last two phases are zero in exhaustive mode.
// verification_work is a subset, never another phase. Complete final bounds
// certify this finite scaffold grammar; initial.lower_bound stays unchanged.
// Materialization/copy/verification totals include initial; fixed and witness
// counters describe extra tuples only. Visited counts every complete fixed
// TOTAL, including identity and a gain denied a whole-witness allowance.
struct rs_scaffold_optimize_metrics {
  rs_scaffold_metrics initial{};
  rs_scaffold_search_mode mode{rs_scaffold_search_mode::exhaustive};
  rs_status status{rs_status::unavailable};
  rs_scaffold_outcome outcome{rs_scaffold_outcome::unavailable};
  rs_scaffold_optimize_stop stop{rs_scaffold_optimize_stop::none};
  error stop_error{};
  uint64_t max_extra_witnesses{},work{},setup_work{},control_work{},fixed_work{},witness_work{},verification_work{};
  uint64_t fixed_attempts{},fixed_completed{},fixed_tiles{},fixed_classes_completed{},fixed_node_class_cells{};
  uint64_t provisional_gains{},witness_attempts{},emission_attempts{},emissions_completed{};
  uint64_t whole_score_attempts{},whole_scores_completed{},improvements{};
  uint64_t seed_emission_attempts{},seed_emissions_completed{},seed_score_attempts{},seed_scores_completed{};
  uint64_t visited_derivations{},selected_derivation{__UINT64_MAX__},root_pruned_derivations{};
  uint64_t lower_bound{},upper_bound{};
  uint64_t materialized_nodes{},materialized_clade_members{},topology_copy_bytes{},source_copy_bytes{};
  uint64_t trace_copy_bytes{},trace_capacity_bytes{},trace_charge_bytes{};
  uint64_t profile_options{},profile_rows{},profile_payload_bytes{},profile_capacity_bytes{},profile_charge_bytes{};
  uint64_t profile_work{},profile_tiles{},profile_classes_completed{},profile_node_class_cells{};
  uint64_t profile_messages_written{},profile_reads{},profile_copy_bytes{};
  uint64_t bound_work{},bounds_attempted{},bounds_completed{},bound_tiles{},bound_classes_completed{},bound_node_class_cells{};
  uint64_t pruned_prefixes{},prefix_pruned_derivations{},max_prefix_depth{},prefix_trace_rows{},prefix_trace_copy_bytes{};
  rs_score_metrics verification{};
  bool visited_count_available{true},selected_derivation_available{},root_pruned_count_available{};
  bool lower_bound_available{},returned_identity{},witness_verified{};
  bool completed{},optimal{},improved{},cancelled{};
  bool prefix_requested{},profile_ready{},prefix_pruned_count_available{true};
};
struct rs_chart_band {uint64_t min_leaves{},max_leaves{};};
// Score-free complete current common-clade collection. source_count counts
// external donors only; carrier is separate contributor0. Partial output is
// unavailable and cannot authorize a protected-domain draw.
struct rs_chart_common_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t work{},control_work{},compatibility_work{},map_work{},selection_work{},source_copy_bytes{};
  uint64_t source_count{},compatibility_checks{},source_maps{},mapped_nodes{},candidates{},common_ports{};
  uint64_t classes{},sites{},logical_leaves{};
  bool completed{},cancelled{},observations_compatible{};
};
struct rs_chart_hierarchy_metrics {
  uint64_t ordinal{},parent{__UINT64_MAX__},depth{},compiled_node{__UINT64_MAX__};
};
// Separate value trace: the old scaffold trace/row types stay unchanged.
// One explicit owner outlives both buffers; all row links are ordinals.
struct rs_chart_trace {
  rs_scaffold_trace domain;
  buffer<rs_chart_hierarchy_metrics> hierarchy;
  uint64_t hierarchy_copy_bytes{},copy_bytes{},capacity_bytes{},charge_bytes{};
  bool completed{};
  explicit rs_chart_trace(memory_budget& owner) noexcept:domain{owner},hierarchy{owner}{}
  void reset() noexcept {
    domain.reset();if(domain.memory)hierarchy=buffer<rs_chart_hierarchy_metrics>{*domain.memory};
    hierarchy_copy_bytes=copy_bytes=capacity_bytes=charge_bytes=0;completed=false;
  }
};
// Raw local option products count derivations, including projected aliases.
// No distinct whole-topology count is inferred. Work=selection_work+bounds.work;
// hierarchy/map work is a subset of bounds.compile_work, verification a subset
// of bounds.seed_work/selected_work. Trace totals include its domain subset.
struct rs_chart_metrics {
  rs_scaffold_metrics bounds{};
  uint64_t work{},selection_work{},selection_compatibility_work{},selection_copy_bytes{};
  uint64_t min_leaves{},max_leaves{},candidates{},common_ports{},excluded_ports{};
  uint64_t maximal_ports{},nested_ports{},max_depth{},covered_leaves{},outside_leaves{};
  uint64_t carrier_nodes{},source_maps{},source_map_nodes{},source_map_matches{};
  uint64_t hierarchy_work{},source_map_work{},context_nodes{},child_references{};
  uint64_t source_copy_bytes{},trace_copy_bytes{},trace_capacity_bytes{},trace_charge_bytes{};
  uint64_t unique_whole_count{};
  bool selected_by_band{},selection_completed{},unique_whole_count_available{},cancelled{};
};
struct rs_chart_prefix_port_metrics {
  uint64_t ordinal{},cut{},partition{},left{},right{};
};
struct rs_chart_prefix_trace {
  rs_chart_trace initial;
  buffer<rs_chart_prefix_port_metrics> assigned;
  uint64_t assigned_copy_bytes{},copy_bytes{},capacity_bytes{},charge_bytes{};
  bool completed{};
  explicit rs_chart_prefix_trace(memory_budget& owner) noexcept:initial{owner},assigned{owner}{}
  void reset() noexcept {
    initial.reset();if(initial.domain.memory)assigned=buffer<rs_chart_prefix_port_metrics>{*initial.domain.memory};
    assigned_copy_bytes=copy_bytes=capacity_bytes=charge_bytes=0;completed=false;
  }
};
// Initial remains the actual global identity operation. A nonzero raw prefix
// may exclude that known tuple, so its LB and global U are separate scopes.
// Work=initial.work+setup_work+prefix_work+control_work. No new whole score or
// branch witness is produced; returned_prefix_witness requires zero selectors.
struct rs_chart_prefix_metrics {
  rs_chart_metrics initial{};
  rs_status status{rs_status::unavailable};
  rs_scaffold_outcome outcome{rs_scaffold_outcome::unavailable};
  error stop_error{};
  uint64_t prefix_count{},prefix_ordinal{},suffix_derivations{};
  uint64_t prefix_lower_bound{},global_upper_bound{},global_ua_score{};
  uint64_t work{},setup_work{},prefix_work{},control_work{},tiles{},classes_completed{},node_class_cells{};
  uint64_t source_copy_bytes{},extra_copy_bytes{},trace_copy_bytes{},trace_capacity_bytes{},trace_charge_bytes{};
  bool ranked{},prefix_ordinal_available{},suffix_count_available{},prefix_validated{},complete_assignment{};
  bool prefix_lower_bound_available{},prefix_refuted{},returned_prefix_witness{},reused_initial_bound{};
  bool witness_verified{},completed{},cancelled{};
};
enum class rs_chart_fanout_stop : uint8_t {
  none,children_complete,terminal_prefix,child_limit,resource_limit,cancelled
};
// One immediate raw child, in partition/LEFT/RIGHT order. A partial numerical
// pass reports its actual prefixes but grants no lower-bound authority.
struct rs_chart_child_metrics {
  uint64_t ordinal{},partition{},left{},right{},prefix_ordinal{};
  uint64_t lower_bound{},work{},restore_work{},bound_work{},tiles{},classes_completed{},node_class_cells{},source_copy_bytes{};
  bool prefix_ordinal_available{},lower_bound_available{},refuted{},returned_prefix_witness{};
  bool dp_started{},completed{},cancelled{};
};
struct rs_chart_fanout_trace {
  rs_chart_prefix_trace parent;
  buffer<rs_chart_child_metrics> children;
  uint64_t child_copy_bytes{},copy_bytes{},capacity_bytes{},charge_bytes{};
  bool completed{};
  explicit rs_chart_fanout_trace(memory_budget& owner) noexcept:parent{owner},children{owner}{}
  void reset() noexcept {
    parent.reset();if(parent.initial.domain.memory)children=buffer<rs_chart_child_metrics>{*parent.initial.domain.memory};
    child_copy_bytes=copy_bytes=capacity_bytes=charge_bytes=0;completed=false;
  }
};
// Parent is the actual ordinary prefix query, including its global identity
// packet once. Fanout never changes that packet or the owned point. Work is
// parent.work+setup_work+control_work+child_work; child_work=restore_work+
// bound_work. Only ALL complete siblings authorize min(full weighted child LB)
// as a parent split bound. Partial minima and empty terminal fanouts do not.
struct rs_chart_fanout_metrics {
  rs_chart_prefix_metrics parent{};
  rs_status status{rs_status::unavailable};
  rs_scaffold_outcome outcome{rs_scaffold_outcome::unavailable};
  rs_chart_fanout_stop stop{rs_chart_fanout_stop::none};
  error stop_error{};
  uint64_t max_children{},next_port{__UINT64_MAX__},children{},child_transactions{},dp_attempts{},children_completed{},children_refuted{};
  uint64_t split_lower_bound{},global_upper_bound{},global_ua_score{};
  uint64_t work{},setup_work{},control_work{},child_work{},restore_work{},bound_work{};
  uint64_t tiles{},classes_completed{},node_class_cells{},source_copy_bytes{},extra_copy_bytes{};
  uint64_t child_trace_rows{},trace_copy_bytes{},trace_capacity_bytes{},trace_charge_bytes{};
  bool terminal{},children_count_available{},split_lower_bound_available{},split_refuted{};
  bool witness_verified{},completed{},cancelled{};
};
enum class rs_chart_optimize_stop : uint8_t {
  none,root_bound,exhausted,prefix_limit,witness_limit,resource_limit,cancelled,invalid
};
// A started nonroot DFS transaction. Only a completed full-class pass grants
// lower_bound authority. Exact leaf rows remain provisional until whole-score
// verification; upper_bound is the verified incumbent BEFORE this transaction.
struct rs_chart_search_prefix_metrics {
  uint64_t depth{},parent_row{__UINT64_MAX__},ordinal{},partition{},left{},right{},prefix_ordinal{};
  uint64_t lower_bound{},upper_bound{},work{},restore_work{},bound_work{},tiles{},classes_completed{},node_class_cells{};
  uint64_t source_copy_bytes{};
  bool prefix_ordinal_available{},lower_bound_available{},dp_started{},completed{},pruned{},exact{},cancelled{};
};
struct rs_chart_optimize_trace {
  rs_chart_trace initial;
  buffer<rs_chart_search_prefix_metrics> prefixes;
  buffer<rs_chart_prefix_port_metrics> selected;
  uint64_t prefix_copy_bytes{},selected_copy_bytes{},copy_bytes{},capacity_bytes{},charge_bytes{};
  bool completed{};
  explicit rs_chart_optimize_trace(memory_budget& owner) noexcept:initial{owner},prefixes{owner},selected{owner}{}
  void reset() noexcept {
    initial.reset();if(initial.domain.memory){prefixes=buffer<rs_chart_search_prefix_metrics>{*initial.domain.memory};
      selected=buffer<rs_chart_prefix_port_metrics>{*initial.domain.memory};}
    prefix_copy_bytes=selected_copy_bytes=copy_bytes=capacity_bytes=charge_bytes=0;completed=false;
  }
};
// One immutable actual identity operation, then one-chart nested DFS. Work is
// initial.work+setup_work+control_work+restore_work+bound_work+witness_work.
// Verification is a subset of seed/witness work. Final complete lower_bound
// certifies the coherent finite grammar; initial's relaxed bound never changes.
// No product-sized storage or numeric covered-derivation count is implied.
struct rs_chart_optimize_metrics {
  rs_chart_metrics initial{};
  rs_status status{rs_status::unavailable};rs_scaffold_outcome outcome{rs_scaffold_outcome::unavailable};
  rs_chart_optimize_stop stop{rs_chart_optimize_stop::none};error stop_error{};
  uint64_t max_prefixes{},max_extra_witnesses{},work{},setup_work{},control_work{},restore_work{},bound_work{},witness_work{};
  uint64_t prefix_transactions{},dp_attempts{},bounds_completed{},pruned_prefixes{},exact_leaves_completed{},identity_skipped{},max_prefix_depth{};
  uint64_t bound_tiles{},bound_classes_completed{},bound_node_class_cells{};
  uint64_t provisional_gains{},witness_attempts{},emission_attempts{},emissions_completed{},whole_score_attempts{},whole_scores_completed{},improvements{};
  uint64_t seed_emission_attempts{},seed_emissions_completed{},seed_score_attempts{},seed_scores_completed{};
  uint64_t verification_work{},lower_bound{},upper_bound{},selected_derivation{__UINT64_MAX__};
  uint64_t materialized_nodes{},materialized_clade_members{},topology_copy_bytes{},source_copy_bytes{},extra_copy_bytes{};
  uint64_t prefix_trace_rows{},trace_copy_bytes{},trace_capacity_bytes{},trace_charge_bytes{};
  rs_score_metrics verification{};
  bool selected_derivation_available{},lower_bound_available{},returned_identity{},witness_verified{};
  bool completed{},optimal{},improved{},cancelled{};
};
// Admission inspection only: no context, objective or retained chart authority.
// Source ordinals are0 carrier,1..source_count existing donors, then incoming.
// A completed negative observation/clade result is distinct from a work censor.
struct rs_chart_source_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t min_leaves{},max_leaves{},source_count{},classes{},sites{},logical_leaves{};
  uint64_t compatibility_checks{},incompatible_source{__UINT64_MAX__},source_maps{},mapped_nodes{};
  uint64_t candidates{},common_ports{},preserved_ports{},missing_cut{__UINT64_MAX__},duplicate_source{__UINT64_MAX__};
  uint64_t work{},control_work{},compatibility_work{},map_work{},selection_work{},preservation_work{},duplicate_work{},source_copy_bytes{};
  bool observations_compatible{},selection_completed{},preservation_completed{},whole_duplicate{},admissible{},completed{},cancelled{};
};
} // namespace ogi_phylo
