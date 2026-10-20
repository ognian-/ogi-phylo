#pragma once

#include <ogi_phylo/anchored_retained.hpp>
#include <ogi_phylo/anchored_session.hpp>

namespace ogi_phylo {

struct anchored_retained_session_options {
  // Source and its budget outlive the session. Source and controller budgets
  // must differ, matching prepared-executor borrowed-owner isolation.
  // Roots are copied once and stay
  // bound to the same source generation/attachment and merger for every wave.
  load_options graphs{};
  fitch_options algorithm{};
  sampling_batch_options batch{.aggregate_owned_bytes=uint64_t{10} << 30};
  const uint64_t* roots{};
  size_t root_count{};
  // groups is opt-in. Roots are group-major, root_count == groups * width;
  // waves are per trajectory, while run_wave/journal wave IDs are global steps.
  // Only width private working owners exist, even with more planned groups.
  uint64_t waves{4}, width{4}, groups{1}, trajectory_start{12}, event_start{}, generation{1};
  retained_spr_options operation{};
  // Local active topology/leaf bounds, independent of graphs' global source
  // and cumulative merger caps. Private local options use these bounds rather
  // than the global ones. Stable inactive trial slots are not live nodes.
  uint64_t max_nodes{4096}, max_leaves{2048};
  anchored_working_initialization initialization{anchored_working_initialization::borrowed};
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::stream};
  uint64_t seed_bytes{uint64_t{128} << 20}, working_bytes{uint64_t{128} << 20};
  uint64_t score_bytes{uint64_t{128} << 20}, merge_bytes{uint64_t{2} << 30};
  // Publish every stride-th (one-based) wave of EACH trajectory, and always its
  // final wave. All search waves still run. The default preserves all variants;
  // a larger stride deliberately changes the merged variants/multiplicities.
  uint64_t publication_stride{1};
};

enum class anchored_retained_publication_phase : uint8_t {
  not_requested, pending, succeeded, failed, cancelled
};

// Pointer-free outcomes survive graph retirement; each event owns a disjoint
// permanent trial slice. Budget observations are cumulative per persistent
// slot, while allocation/copy deltas describe this wave only.
struct anchored_retained_session_job_record {
  uint64_t wave{}, id{}, trajectory_id{}, source_node{}, source_parent{}, source_edge{}, generation{};
  uint64_t group{}, trajectory_wave{}, physical_slot{};
  uint64_t preorder_begin{}, preorder_end{}, trial_begin{}, trial_capacity{};
  sampling_job_status status{sampling_job_status::pending};
  // Legacy publication_status is meaningful only when publication_requested;
  // publication_phase explicitly distinguishes an absent phase from pending.
  sampling_job_status search_status{sampling_job_status::pending}, publication_status{sampling_job_status::pending};
  anchored_retained_publication_phase publication_phase{anchored_retained_publication_phase::not_requested};
  anchored_error_record problem{};
  bool publication_requested{}, publication_eligible{}, committed{}, trial_pending{};
  uint64_t original_score{}, original_ua_score{}, prior_score{}, prior_ua_score{};
  uint64_t initial_rng_state{}, final_rng_state{}, initial_node_slots{}, initial_edge_slots{};
  uint64_t final_score{}, final_ua_score{}, completed_trials{}, accepted{}, ties{}, worse{}, query_count{}, exhausted{};
  retained_spr_query initial{};
  compact_snapshot_metrics compact{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  spr_metrics working{}; // Cumulative persistent-owner observations, NOT wave deltas.
  // Graphs: owned seed, compact projection, assigned publication.
  anchored_graph_observation graphs[3]{};
  // Budgets: owned seed, retained working+projection, scoring+assignment.
  anchored_budget_observation budgets[3]{};
  uint64_t allocation_delta[3]{}, copy_delta[3]{};
  uint64_t search_initial_score_ns{}, search_trials_ns{}, search_validation_ns{}, search_allocation_delta{}, search_copy_delta{};
  uint64_t publication_snapshot_ns{}, publication_verification_ns{}, publication_initialize_ns{}, publication_score_ns{};
  uint64_t publication_allocation_delta{}, publication_copy_delta{};
  uint64_t trajectory_ns{}, publication_ns{}, total_ns{};
};
struct anchored_retained_session_wave_record {
  uint64_t wave{}, job_begin{}, job_count{}, merge_graphs_before{}, merge_graphs_after{}, committed{};
  uint64_t group{}, trajectory_wave{};
  bool publication_requested{}, completed{};
  anchored_error_record problem{};
  sampling_spr_batch_metrics search{}, publication{};
  uint64_t retirement_ns{}, group_retirement_ns{}, group_prepare_ns{}, dispatch_ns{}, publication_ns{}, commit_ns{}, total_ns{};
  uint64_t aggregate_admission_bytes{}, owned_live_bytes{}, retained_virtual_bytes{};
};
struct anchored_retained_session_metrics {
  uint64_t attempted_waves{}, completed_waves{}, evaluated_jobs{}, succeeded{}, failed{}, cancelled{};
  uint64_t completed_trials{}, accepted{}, ties{}, worse{}, query_count{}, exhausted{}, generation{};
  uint64_t publication_eligible{}, committed{}, published_better{}, published_equal{}, published_worse{};
  // Counts individual trajectory events, not waves. Requested includes a phase
  // cancelled by a failed search; skipped means explicitly not requested.
  uint64_t planned_publications{}, requested_publications{}, skipped_publications{};
  uint64_t current_group{}, initialized_trajectories{}, retired_working_owners{}, live_working_owners{}, peak_live_working_owners{};
  uint64_t initialize_ns{}, source_prepare_ns{}, merger_prepare_ns{}, executor_prepare_ns{}, slot_prepare_ns{};
  uint64_t dispatch_ns{}, publication_ns{}, commit_ns{}, retirement_ns{}, group_retirement_ns{}, group_prepare_ns{}, final_snapshot_ns{}, final_validation_ns{};
  // Unique budgets once; independent high-water sums are conservative
  // envelopes, not simultaneous observations or process RSS.
  uint64_t owned_live_bytes{}, owned_peak_upper_bound_bytes{}, scratch_peak_upper_bound_bytes{};
  uint64_t allocation_count{}, tracked_copy_bytes{}, aggregate_admission_bytes{};
  uint64_t retained_virtual_bytes{}, retained_index_bytes{};
  uint64_t acquired_planned_bytes{}, acquired_reserved_bytes{}, acquired_metadata_bytes{};
  uint64_t acquired_index_bytes{}, acquired_working_index_bytes{}, acquired_virtual_bytes{};
  uint64_t virtual_peak_upper_bound_bytes{}, runtime_virtual_bytes{};
  anchored_budget_observation merge_budget{};
  sampling_batch_metrics runtime{};
};

struct anchored_retained_session_impl;
// Synchronous bounded frozen-source controller: source/atlas/merger, prepared
// executor and private working incumbents persist across repeated-anchor waves.
// Every successful chosen fragment is independently source[anchor:=fragment],
// NOT cumulative editing of the source or simultaneous mutation of a merger.
class anchored_retained_session {
  memory_budget* memory_{};
  anchored_retained_session_impl* impl_{};
 public:
  anchored_retained_session() noexcept = default;
  ~anchored_retained_session();
  anchored_retained_session(const anchored_retained_session&) = delete;
  anchored_retained_session& operator=(const anchored_retained_session&) = delete;
  bool initialize(const graph&, const anchored_retained_session_options&, error&) noexcept;
  // First wave of EACH trajectory uses configured RNG policy; later waves in
  // its group continue the exact prior state (including zero), and re-score the
  // incumbent. New groups retire all prior working/seed owners before creating
  // replacements in the same physical slots; borrowed node pointers expire.
  // The next VALID invocation retires previous projection/output views; consume
  // them first. Invalid phase/admission preflight preserves records and views.
  bool run_wave(error&) noexcept;
  const graph* source() const noexcept;
  const anchored_source* atlas() const noexcept;
  const anchor_handle* anchors(size_t& count) const noexcept;
  // Physical slot identity changes only on a valid group-boundary invocation.
  // anchors() returns ALL roots; active_anchor() returns the current slot root.
  uint64_t current_group() const noexcept;
  uint64_t slot_trajectory(size_t slot) const noexcept;
  const anchor_handle* active_anchor(size_t slot) const noexcept;
  const working_tree* working(size_t slot) const noexcept;
  const graph* seed(size_t slot) const noexcept;
  const graph* projection(size_t slot) const noexcept;
  const graph* output(size_t slot) const noexcept;
  const retained_spr_job* last_search(size_t& count) const noexcept;
  // No publication jobs/views exist on a non-checkpoint wave: count is zero,
  // and projection/output are fresh empty graphs rather than failed jobs.
  const working_fitch_job* last_publication(size_t& count) const noexcept;
  const anchored_retained_session_wave_record* wave_journal(size_t& count) const noexcept;
  const anchored_retained_session_job_record* job_journal(size_t& count) const noexcept;
  const retained_spr_trial* trials(size_t& count) const noexcept;
  anchored_retained_session_metrics metrics() const noexcept;
  anchored_budget_observation graph_budget(size_t slot, unsigned phase) const noexcept;
  const merge_metrics& merge_observations() const noexcept;
  const merge_dag* merge_owner() const noexcept;
  bool terminal() const noexcept;
  // At least one fully successful wave, with no failed/in-flight wave. Only
  // already committed checkpoints are included: this does not publish a pending
  // incumbent, even when the completed prefix precedes its first checkpoint.
  // This finalizes the session at any completed prefix while keeping the SAME full
  // planned trial reservation. Fresh independent destination/budget; reserve
  // its LIMIT against retained CURRENT and account it externally once.
  bool snapshot_merged(graph&, const load_options&, error&) const noexcept;
  // Failed/cancelled batches publish none of their wave. Earlier accepted
  // local commits survive failure diagnostically, but the session is terminal.
  // Serial publication checks cancellation once then is noninterruptible;
  // partial add failure keeps exact committed-prefix flags and poisons owner.
};

} // namespace ogi_phylo
