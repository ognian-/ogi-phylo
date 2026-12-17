#pragma once

#include <larch3/radius_spr.hpp>

namespace matsen {
// A productive pass has a different selection policy from K1 ranked prefix:
// frozen per-source candidates, serial exact CURRENT revalidation and several
// committed SPR edits before one owned publication. No stale score authorizes a move.
enum class radius_spr_optimizer_stop : uint8_t {
  none,full_plateau,pass_limit,commit_limit,source_limit,pair_limit,time_limit,cancelled,resource_limit,invalid,neutral_pulse_limit,neutral_pair_limit,regional_plateau
};
enum class radius_spr_edit_mode : uint8_t { splice,grammar };
struct radius_spr_optimizer_options {
  uint64_t radius{2},max_passes{8},max_commits{1000},source_batch{256};
  uint64_t max_source_visits{1000000},max_pairs{100000000};
  uint64_t max_publication_work{1000000000};
  uint64_t max_scan_ns{}; // Soft joined/coordinator boundary; zero disables.
  // Filtered rounds revisit the radius neighborhood of actual move paths.
  // This is scheduling, not a bound. A filtered no-gain pass cannot converge;
  // the next pass is full, and only a completed full no-gain pass is plateau.
  bool changed_neighborhood{true};
  bool event_baseline{true}; // False retains the dense/tiled preparation control.
  // After a pass snapshot, search one frozen generation of its new active grafts.
  // Tail-born grafts wait for a later pass; all ordinary limits remain inclusive.
  bool new_graft_tail{};
  // Canonical ancestor child B is at source distance1..radius; names L=parent(B).
  // UA/whole-root and removed binary-parent destinations remain excluded.
  bool include_ancestors{};
  // Ordinary unconstrained profile only: initial boundary0 and pass boundaries.
  // Trace/splice and final publication share max_publication_work cumulatively.
  bool normalize_zero_edges{};
  // Zero pulses preserves strict selection. Enabled pulses sample a seeded
  // proper-source snapshot without replacement, at most one source per lane
  // per cohort. Seeded per-source equal-TOTAL representatives are NOT uniform
  // over all neutral pairs. No positive worsening is admitted. ALL edits use
  // existing commit/growth/work limits. Steps limits equal edits per pulse;
  // pairs is cumulative across ALL pulses AND also consumes max_pairs.
  // Enabled pulse/step/pair counts must be positive finite (<UINT64_MAX).
  uint64_t neutral_pulses{},neutral_steps{1},neutral_pairs{1000000},neutral_seed{2718};
  // Zero fixes radius. Otherwise grow by bounded doubling at strict FULL
  // plateaus, only BEFORE the first pulse. Growth never refills other caps.
  uint64_t max_radius{};
  // Optional O(N) exact-subtree shape metadata for wider destination-region
  // bounds. Default false preserves the existing preparation/memory profile.
  // Only current, fully depth-covered clades with admitted raw pair caps skip.
  bool wide_regions{};
  // Optional bounded reuse of a COMPLETE neutral cohort that hit no limit.
  // Keep its first winner/draw, then try each other found representative once
  // in ascending cohort index, with fresh current TOTAL/UA and no new draws or
  // source searches. A fresh strict gain exits immediately to FULL descent.
  // This changes the seeded trajectory; it is not uniform over neutral pairs.
  bool neutral_cohort_reuse{};
  // Select the transaction used for the same exactly revalidated SPR move.
  // Grammar transactions use the typed production rewrite on private MAIN.
  radius_spr_edit_mode edit_mode{radius_spr_edit_mode::splice};
  // Optional early handoff at a FULL strict plateau after this many
  // completed neutral pulses without a score decrease. Zero disables it.
  // The result is a capped, checked worker endpoint, never convergence.
  uint64_t neutral_stagnation{};
};
struct radius_spr_optimizer_lane {
  // Read-only source searches share the immutable current index/topology.
  // Each lane alone allocates/writes this SCORE budget until join. Lane0
  // also owns the shared index; the coordinator mutates it only after join.
  memory_budget* memory{};
};
struct radius_spr_optimizer_report {
  bool attempted{},score_known{},completed{},converged{},cancelled{},published{},improved{};
  radius_spr_optimizer_stop stop{radius_spr_optimizer_stop::none};
  error stop_error{};
  uint64_t initial_score{},initial_ua_score{},score{},ua_score{};
  uint64_t passes_started{},passes_completed{},full_passes{},filtered_passes{},source_batches{};
  uint64_t sources_visited{},sources_skipped{},sources_pruned{};
  // Complete no-gain FILTERED scans reused only by the immediate FULL fallback
  // on the exact same MAIN/index basis; excluded from fresh query/work counts.
  uint64_t sources_reused{};
  uint64_t pairs_considered{},pairs_exact{},pairs_pruned{},pairs_invalid{};
  // Whole destination regions proven and legal pairs not individually visited.
  // Skipped pairs also count as pruned, with no exact/query credit.
  uint64_t regions_pruned{},pairs_region_skipped{};
  uint64_t candidates_retained{},candidates_revalidated{},candidates_invalid{},candidates_rejected{},candidates_recycled{};
  // Inclusive of EVERY real SPR edit, including equal-TOTAL edits.
  uint64_t accepted_moves{},promotions{},changed_nodes{},changed_sources{};
  uint64_t strict_improvements{},neutral_commits{},strict_plateaus{};
  // Attempts begin after the exact CURRENT acceptance gate. Commits are
  // subsets of accepted_moves and neutral_commits and exclude normalization.
  uint64_t grammar_trials{},grammar_commits{},grammar_neutral_commits{};
  uint64_t effective_radius{},radius_growths{};
  uint64_t neutral_pulses_started{},neutral_pulses_completed{};
  uint64_t neutral_sources_visited{},neutral_pairs_considered{},neutral_escapes{};
  // Coordinator SplitMix64 state/draws; no draws when pulses are disabled.
  uint64_t neutral_rng_state{},neutral_rng_draws{};
  uint64_t neighborhood_visits{};
  uint64_t ancestor_revalidated{},ancestor_accepted_moves{};
  uint64_t normalization_attempts{},normalization_completed{},normalization_planned_edges{};
  uint64_t normalization_contractions{},normalization_initial_contractions{},normalization_reparented_edges{};
  // Disjoint actual work prefixes: normalization_work includes trace, splice
  // and event-leaf detach/reattach metadata;
  // materialization_work is final owned publication only, including failures.
  // Their sum shares max_publication_work; reprepare has separate metrics.
  uint64_t normalization_work{},materialization_work{},normalization_trace_copy_bytes{},normalization_copy_bytes{};
  uint64_t normalization_ns{},normalization_splice_ns{},normalization_reprepare_attempts{},normalization_reprepares{},normalization_reprepare_ns{};
  uint64_t normalization_before_score{},normalization_before_ua{},normalization_after_score{},normalization_after_ua{};
  working_fitch_index_metrics normalization_preparation{};
  genome_work normalization_genome{};
  // Subsets of the inclusive source/pair/accept counts. Empty snapshots complete.
  uint64_t graft_tail_snapshots{},graft_tail_sources{},graft_tail_sources_visited{};
  uint64_t graft_tail_pairs{},graft_tail_accepted_moves{},graft_tail_completed{};
  uint64_t source_jobs{},joins{},drains{},reserved_bytes{};
  uint64_t prepare_ns{},search_ns{},revalidation_ns{},promotion_ns{},publication_ns{},total_ns{};
  working_fitch_index_metrics preparation{},search{},revalidation{};
  working_fitch_index_promotion_metrics maintenance{};
  fitch_metrics assignment{};
  fitch_validation_metrics verification{};
  spr_result last_move{};
  // Extra representatives actually submitted to current accept(), after its
  // boundary gate; commits counts returned1, including a newly strict gain.
  // Both are zero with neutral_cohort_reuse OFF; failed prefixes are retained.
  uint64_t neutral_cohort_reuse_attempts{},neutral_cohort_reuse_commits{};
  // Initial-list ordering only; SOURCES counts entries placed before the full
  // ordinary tail, not source visits, numerical objectives or certified gain.
  bool initial_priority_applied{};
  uint64_t initial_priority_sources{};
  // A regional plateau certifies only the requested inside domain. CONVERGED
  // stays false; original whole TOTAL/UA and publication remain exact.
  // Node/leaf counts describe the initial frozen subtree, including carrier.
  bool regional{},regional_converged{};
  uint64_t initial_region_root{spr_no_id},region_root{spr_no_id},region_nodes{},region_leaves{},region_rebases{};
};
struct radius_spr_optimizer_accepted_event {
  // Stable WORK slot IDs, not SOURCE graph IDs. old_parent can become inactive;
  // new_parent is the appended graft slot. No node/edge borrow escapes the call.
  spr_result move{};
  uint64_t ordinal{},before_score{},before_ua_score{},score{},ua_score{},elapsed_ns{};
  // TOTAL-neutral may change UA. pulse0 is strict descent; otherwise pulse
  // is the attempted pulse ordinal, including an opportunistic strict gain.
  bool neutral{};uint64_t pulse{};
};
using radius_spr_optimizer_accepted_observer =
  void (*)(void*,const radius_spr_optimizer_accepted_event&) noexcept;
struct radius_spr_optimizer_normalization_event {
  uint64_t retired_child{},ordinal{},boundary{},before_score{},before_ua_score{},score{},ua_score{};
};
using radius_spr_optimizer_normalization_observer =
  void (*)(void*,const radius_spr_optimizer_normalization_event&) noexcept;
struct radius_spr_optimizer_job {
  // MAIN is a usable nonpending private working topology over an immutable
  // original SOURCE. All owners/budgets survive this synchronous call.
  working_tree* working{};
  fitch_options algorithm{};
  radius_spr_optimizer_options operation{};
  radius_spr_optimizer_lane* lanes{};size_t lane_count{};
  // Fresh independently owned output. Publication occurs after all source
  // jobs join and all query borrows retire, while the exact final index lives.
  graph* output{};load_options output_options{};
  // Optional synchronous observation immediately after an actual SPR commit,
  // with all source jobs joined. Caller-owned context/storage must outlive run.
  // The callback cannot mutate/reenter the optimizer or influence its decisions;
  // it has no graph publication, ownership or output-verification authority.
  radius_spr_optimizer_accepted_observer accepted{};void* accepted_context{};
  // Same caller context. Observe each actual atomic contraction BEFORE later
  // reprepare failure; scalar fields are preserved by the completed zero
  // witness, not a substitute for the mandatory later fresh rebase gate.
  // boundary0 is initial, pass boundaries are1-based. No mutation/feedback/reentry.
  radius_spr_optimizer_normalization_observer normalized{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  radius_spr_optimizer_report report{};
  // Optional call-borrowed source ordering, at most64 distinct proper WORK IDs.
  // Count0 disables it and ignores both pointers. Nonempty guidance names this
  // WORK's frozen source graph and requires its complete initial direct-ID
  // topology/genomes/weights, with zero-edge normalization disabled. Callers
  // keep the graph and ordered IDs immutable through the synchronous run.
  // Only the first strict pass puts these sources before its ordinary eligible
  // tail; later strict passes and neutral shuffles retain their normal policy.
  // All existing caps and exact CURRENT revalidation remain in force.
  const graph* priority_source{};
  const uint64_t* initial_priority_sources{};
  size_t initial_priority_count{};
  // Optional INSIDE domain on the same fresh direct whole SOURCE basis as
  // priority guidance. spr_no_id disables it and ignores region_source; otherwise
  // root is a proper active INNER clade and normalization must be disabled.
  // Sources and destination incoming edges stay strictly under its current
  // carrier. Initial subtree members plus subsequent inside grafts retain
  // exact membership; binary carrier suppression rebinds to its bridge child.
  // The collapsed exterior topology/attachment parent stay fixed. A replaced
  // incoming edge receives ordinary SPR's unit weight. Ancestral states and
  // actual UA may reassign globally: acceptance uses whole exact CURRENT
  // TOTAL/UA. Supplied priorities must also be inside. Neutral pulses shuffle
  // only regional proper sources with the same seeded per-source law and
  // nonworsening gate; no global neutral law/plateau is claimed. All job caps
  // remain shared across strict/neutral/tail work.
  const graph* region_source{};
  uint64_t region_root{spr_no_id};
};
} // namespace matsen
