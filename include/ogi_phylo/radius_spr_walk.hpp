#pragma once

#include <ogi_phylo/radius_spr.hpp>

namespace ogi_phylo {

enum class radius_spr_walk_selection : uint8_t { random_uniform = 0, random_weighted = 1 };
enum class radius_spr_walk_main_history : uint8_t { all_trials = 0, commits_only = 1 };
struct radius_spr_walk_options {
  uint64_t radius{2}, pair_cap{20}, max_steps{3}, move_seed{2718};
  // Admit positive per-step deltas up to the threshold. Budget is finite,
  // including UINT64_MAX, and charges only COMMITTED positive deltas.
  uint64_t accept_threshold{}, worsening_budget{};
  // Explicit selection, never inferred from temperature. Old aggregate
  // initializers/defaults remain uniform; these doubles matter only weighted.
  radius_spr_walk_selection selection{radius_spr_walk_selection::random_uniform};
  double initial_temperature{1.0}, cooling_rate{0.9};
};
// Pure policy guard shared by native preflight and retained PREWORK. Geometry
// and owner/journal validation remain with their existing callers.
bool validate_radius_spr_walk_selection(const radius_spr_walk_options&, error&,
                                       uint64_t offset = 0) noexcept;
struct radius_spr_walk_step {
  // This is the unchanged STRICT scan observation, not the random selection.
  radius_spr_report scan{};
  bool attempted{}, completed{}, selected{}, committed{}, cancelled{};
  uint64_t eligible{}, chosen_ordinal{spr_no_id}, chosen_index{spr_no_id};
  uint64_t src{spr_no_id}, dst{spr_no_id}, lca{spr_no_id}, chosen_score{}, chosen_ua_score{};
  uint64_t initial_rng_state{}, final_rng_state{}, rng_draws{};
  uint64_t selection_ns{}, replay_ns{}, validation_ns{}, total_ns{};
  errc problem{errc::none}; uint64_t problem_offset{};
  spr_result move{};
  bool budget_blocked{};
  uint64_t worsening_delta{}, worsening_spent_before{}, worsening_spent_after{};
  // Actual effective temperature and committed-move index for THIS step.
  // Uniform selection leaves these weighted-only observations zero.
  double temperature{};
  uint64_t cooling_step{};
  // Coordinator parallel-step path only: actual ordered MAIN trials, with no
  // Fitch queries. On failure only this attempted prefix has MAIN geometry;
  // the unvisited journal suffix remains physical scoring diagnostics. The
  // scored flag/score retain joined worker facts even if a MAIN trial fails.
  uint64_t history_attempted{}, history_completed{}, history_ns{};
  bool history_complete{};
  // commits_only is coordinator-only: candidate records retain physical
  // scoring-lane observations, while scan geometry describes actual MAIN.
  // No MAIN trial pass ran when this mode's history counters stay zero.
  radius_spr_walk_main_history main_history{radius_spr_walk_main_history::all_trials};
};
struct radius_spr_walk_report {
  bool attempted{}, no_eligible{}, step_limit_reached{}, cancelled{}, score_known{};
  uint64_t attempted_steps{}, completed_steps{}, accepted_steps{}, profitable_commits{}, neutral_commits{};
  uint64_t initial_score{}, initial_ua_score{}, score{}, ua_score{};
  uint64_t pairs{}, invalid_pairs{}, scored_pairs{}, improving{}, ties{}, worse{}, query_count{};
  uint64_t initial_nodes{}, initial_edges{}, initial_node_slots{}, initial_edge_slots{};
  uint64_t live_nodes{}, live_edges{}, node_slots{}, edge_slots{};
  uint64_t initial_rng_state{}, final_rng_state{}, rng_draws{};
  uint64_t baseline_ns{}, scan_ns{}, selection_ns{}, replay_ns{}, validation_ns{}, query_ns{}, total_ns{};
  uint64_t allocation_delta{}, copy_delta{};
  radius_spr_walk_step last{};
  bool worsening_budget_exhausted{};
  uint64_t worsening_commits{}, worsening_spent{}, blocked_worsening{};
  // Work/counts/draws and worsening_spent above belong to THIS segment.
  uint64_t trajectory_spent_before{}, trajectory_spent_after{};
  double temperature_before{}, temperature_after{};
  uint64_t cooling_step_before{}, cooling_step_after{};
};
// Separate coordinator execution observations; existing logical WALK reports
// and resident copies do not grow. Scan calls/tasks are actual SUMs; workers
// used, admitted bytes and remap bytes are peaks. Refresh costs cover only
// INTERNAL compact snapshots, including failed attempts, not caller FIRST
// CURRENT preparation. Copy deltas are budget tracked copies, not all stores.
struct radius_spr_walk_trajectory_metrics {
  uint64_t scan_calls{}, refresh_attempted{}, refresh_completed{};
  uint32_t workers_requested{}, workers_used{};
  uint64_t submitted{}, succeeded{}, failed{}, cancelled{};
  uint64_t aggregate_reserved_bytes{}, scan_ns{}, refresh_ns{}, total_ns{};
  uint64_t refresh_allocations{}, refresh_copy_bytes{}, refresh_remap_bytes{};
};
// Logical WALK reports retain the complete FIRST scientific scan per step.
// trajectory counts actual tasks/wall work from both scoring passes; scan_calls
// counts first passes. Lookup counters below are the additional physical work,
// including each joined packet's suffix beyond the selected eligible witness.
// physical_queries is WALK.query_count + lookup_queries, with no repeated
// baseline/cache preparation. Packet job/lanes hold ONE actual LAST pass; its
// complete flag is false for an intentionally prefix-only lookup. CURRENT is
// refreshed only before another step and remains precommit scratch on return.
struct radius_spr_walk_uniform_packet_metrics {
  radius_spr_walk_trajectory_metrics trajectory{};
  uint64_t scan_packets{},lookup_attempted{},lookup_completed{},lookup_packets{};
  uint64_t lookup_pairs{},lookup_scored_pairs{},lookup_queries{},lookup_ns{},physical_queries{};
  bool last_lookup{};
};
// No compact CURRENT snapshots. Each private WORK forks once and survives
// joined scans. Rebuild policy recreates caches per step; incremental policy
// maintains masks and optional support rows after joined queries. Source
// filters still rebuild per step and retire before MAIN replay.
// A later promotion failure keeps the earlier committed MAIN and physical LAST.
enum class radius_spr_walk_cache_policy : uint8_t { rebuild, incremental };
struct radius_spr_walk_retained_packet_metrics {
  radius_spr_walk_uniform_packet_metrics execution{};
  uint64_t forks_attempted{},forks_completed{},fork_ns{};
  uint64_t promotions_attempted{},promotions_completed{},promoted_lanes{},promotion_ns{};
  uint64_t last_promotion_lane{spr_no_id};
  bool promotion_failed{};
  uint64_t failure_live_nodes{},failure_live_edges{},failure_node_slots{},failure_edge_slots{};
  radius_spr_walk_cache_policy cache_policy{radius_spr_walk_cache_policy::rebuild};
  uint64_t cache_build_attempts{},cache_builds{},cache_reuses{},cache_promotion_attempts{},cache_promotions{};
  // Preparation work/timers are SUMs, geometry/storage are maxima. Maintenance
  // counts dirty DP and writes only; it is never added to candidate queries.
  working_fitch_index_metrics cache_preparation{};
  working_fitch_index_promotion_metrics cache_maintenance{};
};
// Optional caller-owned progress, embedded in one job; no additional owner or
// journal. Saved pointers are binding comparisons, never dereferenced. Once
// initialized, preserve these fields between calls; explicitly reset the value
// to start a NEW trajectory. Enable it before the first accepted execution.
struct radius_spr_walk_continuation {
  bool enabled{}, initialized{}, score_known{};
  const working_tree* owner{};
  const graph* source{};
  uint64_t id{}, move_seed{}, worsening_budget{};
  uint64_t rng_state{}, worsening_spent{}, score{}, ua_score{};
  radius_spr_walk_selection selection{radius_spr_walk_selection::random_uniform};
  double initial_temperature{}, cooling_rate{}, temperature{};
  uint64_t cooling_step{};
  radius_spr_walk_main_history main_history{radius_spr_walk_main_history::all_trials};
  // Bound from the parallel descriptor, never inferred from a prior journal.
  // An initialized condensed trajectory cannot resume through serial APIs.
  radius_spr_source_policy source_policy{radius_spr_source_policy::all_nodes};
};
// Exclusive/nonpending working and its frozen source survive the call/join.
// Score memory differs from working/source. Caller owns the COMPLETE declared
// candidate and step spans. Reuse one pair_cap journal; retain max_steps copied
// reports. Default all_trials plans max_steps*(pair_cap+1) graft slots and
// four times that edge history on top of ACTUAL existing stable slots.
// Coordinator commits_only plans max_steps grafts/4*max_steps edges; scoring
// lanes still need their full pair ranges. A failed chosen replay can consume
// its advertised step's append slots even without a committed topology.
struct radius_spr_walk_job {
  uint64_t id{};
  working_tree* working{};
  memory_budget* memory{};
  load_options options{};
  fitch_options algorithm{};
  radius_spr_walk_options operation{};
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::stream};
  radius_spr_candidate* candidates{};
  size_t candidate_capacity{};
  radius_spr_walk_step* steps{};
  size_t step_capacity{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  radius_spr_walk_report report{};
  radius_spr_walk_continuation continuation{};
  // Exact implementation policy for EACH complete inner scan. Its cache is
  // rebuilt from current WORK and retires before selection/replay. It may
  // change between joined continuation segments without changing objective.
  working_fitch_scoring scoring{working_fitch_scoring::full_tree};
  // Only the coordinator APIs admit commits_only. Pre-existing MAIN IDs and
  // addresses survive; newly appended graft IDs intentionally differ from
  // all_trials, with no placeholder tombstones. Selection still uses the
  // complete original-coordinate journal and real chosen replay/validation.
  radius_spr_walk_main_history main_history{radius_spr_walk_main_history::all_trials};
};

// Each COMPLETE CURRENT-baseline scan admits ALL scored directed records with
// score<=baseline or positive delta<=accept_threshold. Default UNIFORM selection
// retains its original unbiased integer chooser and exact RNG/draw contract.
// Key with scored_spr_seed(move_seed,id),
// then SplitMix64 (+0x9e3779b97f4a7c15 before mix); rejection below (-bound)%bound
// removes modulo bias. Singleton consumes no draw. Incomplete scans consume no
// selection draw; later replay failure keeps actual RNG advance, not rollback.
// Explicit WEIGHTED selection uses cost=max(score-baseline,0) and relative
// weights exp(-(cost-min_cost)/T), subtracting uint64 costs BEFORE conversion.
// T<1e-10 selects minimum SCORE, ties lex(src,dst), with zero draws. At positive
// T an eligible singleton/sole positive support also consumes zero draws; equal
// costs use the old integer chooser. Otherwise ONE SplitMix top53-bit draw maps
// to [0,1), scanning positive cumulative weights in original candidate order;
// last-positive fallback handles rounding only. Individual underflow is zero
// support; normalization guarantees at least one weight1. No cross-libm or
// reference std::discrete_distribution bit-identical promise.
// No eligible records is success; max_steps after a commit is bounded progress,
// NOT convergence/escape. Prior private commits/known endpoint survive later
// failure, but every current pending trial resolves. No fallible/stop boundary
// follows a successful terminal commit. Fresh final Fitch output is REQUIRED.
// Native max_steps is any positive value fitting explicit spans/history/budgets.
// Draw BEFORE checking remaining worsening_budget, never prefilter by budget.
// A selected positive delta exceeding that budget completes the step normally
// without replay/commit: budget_blocked and worsening_budget_exhausted are true,
// no_eligible/step_limit_reached remain false, and actual RNG advance is retained.
// blocked_worsening is that chosen cost, not spending or global impossibility.
// Improvements/neutral moves do not refund accumulated committed spending.
// With continuation enabled, calls/joins are sequential on the SAME working
// owner/source/id/move_seed/fixed budget and unchanged scoring objective. Only
// these segments may mutate the working topology; frozen source and owners
// survive all segments. Reset job.status to pending before the next call/join.
// Radius/pair_cap/threshold/max_steps may change between joins. Reserve history
// for ALL advertised segments, not just one segment or the accepted commits.
// Selection and MAIN-history policies are fixed; weighted T0/rate are fixed
// too. Weighted cooling counts COMMITTED moves (neutral/profitable/worse): T*=rate only after a
// commit, never for scan/block/replay failure/segment boundaries. Continuation
// saves actual T/index; entry/exit reports are segment observations. Preflight
// bounds index+advertised steps before mutation, not at a postcommit fence.
// Entry/exit RNG and known scores are segment observations; an accepted resume
// retains known score/UA even if cancellation prevents a new baseline query.
// Step spend fields use trajectory totals. Preflight failure or queued-before-
// kernel cancellation leaves continuation unchanged. Disabled is the old path.
bool run_radius_spr_walk(radius_spr_walk_job&, ogi::stop_token = {}) noexcept;

namespace radius_spr_walk_detail {
// Actual post-scan selection leaf, not a topology/scoring operation. Caller
// provides a validated running job/options, COMPLETE step.scan matching the
// candidate prefix [0,scan.pairs), nonzero accurate step.eligible and freshly
// cleared selection observations. report.final_rng_state and step.temperature
// are initialized. Only chosen_ordinal/RNG/draws (or stop diagnostics/status)
// change; no owner is interpreted, replayed or allocated here.
bool select(radius_spr_walk_job&, radius_spr_walk_step&, ogi::stop_token = {}) noexcept;
// Failed batch preflight leaves all caller records/spans/owners untouched.
// Count controller CURRENT, unique frozen-source CURRENT and work/score LIMITs.
bool check_jobs(radius_spr_walk_job*, size_t count, memory_budget* controller,
                uint64_t aggregate, uint64_t& admission, error&,
                bool coordinator = false,bool packets = false) noexcept;
}
} // namespace ogi_phylo
