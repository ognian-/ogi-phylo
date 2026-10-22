#pragma once

#include <ogi_phylo/radius_spr.hpp>

namespace ogi_phylo {

struct radius_spr_walk_options {
  uint64_t radius{2}, pair_cap{20}, max_steps{3}, move_seed{2718};
  // Admit positive per-step deltas up to the threshold. Budget is finite,
  // including UINT64_MAX, and charges only COMMITTED positive deltas.
  uint64_t accept_threshold{}, worsening_budget{};
};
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
};
// Exclusive/nonpending working and its frozen source survive the call/join.
// Score memory differs from working/source. Caller owns the COMPLETE declared
// candidate and step spans. Reuse one pair_cap journal; retain max_steps copied
// reports. Plan max_steps*(pair_cap+1) graft slots and four times that edge
// history on top of ACTUAL existing stable slots, not accepted moves alone.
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
};

// Each COMPLETE CURRENT-baseline scan chooses uniformly among ALL scored
// directed records with score<=baseline or positive delta<=accept_threshold.
// Key with scored_spr_seed(move_seed,id),
// then SplitMix64 (+0x9e3779b97f4a7c15 before mix); rejection below (-bound)%bound
// removes modulo bias. Singleton consumes no draw. Incomplete scans consume no
// selection draw; later replay failure keeps actual RNG advance, not rollback.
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
// Entry/exit RNG and known scores are segment observations; an accepted resume
// retains known score/UA even if cancellation prevents a new baseline query.
// Step spend fields use trajectory totals. Preflight failure or queued-before-
// kernel cancellation leaves continuation unchanged. Disabled is the old path.
bool run_radius_spr_walk(radius_spr_walk_job&, ogi::stop_token = {}) noexcept;

namespace radius_spr_walk_detail {
// Failed batch preflight leaves all caller records/spans/owners untouched.
// Count controller CURRENT, unique frozen-source CURRENT and work/score LIMITs.
bool check_jobs(radius_spr_walk_job*, size_t count, memory_budget* controller,
                uint64_t aggregate, uint64_t& admission, error&) noexcept;
}
} // namespace ogi_phylo
