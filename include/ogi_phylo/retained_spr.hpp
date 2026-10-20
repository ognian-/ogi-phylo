#pragma once

#include <ogi_phylo/working_fitch_batch.hpp>

namespace ogi_phylo {

enum class retained_spr_mode { direct, snapshot, compact_snapshot };
enum class retained_spr_rng_start { keyed, continued };
struct retained_spr_options {
  uint64_t trials{8}, seed{2718}, attempts{1000};
  // Keyed preserves the original seed/trajectory-ID stream. Continued accepts
  // the exact already-keyed state, including zero; its first random draw alone
  // performs the working-tree generator's existing zero-state normalization.
  retained_spr_rng_start rng_start{retained_spr_rng_start::keyed};
  uint64_t rng_state{};
};
// All per-query graph owners in either snapshot mode are fresh and destroyed before
// the next query. Geometry is acquired history, NOT retained output storage.
struct retained_spr_query {
  uint64_t score{}, ua_score{};
  working_fitch_metrics direct{};
  compact_snapshot_metrics compact{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  uint64_t snapshot_ns{}, verification_ns{}, initialize_ns{}, score_ns{}, total_ns{};
  uint64_t allocation_delta{}, copy_delta{};
  uint64_t projection_planned_bytes{}, projection_reserved_bytes{}, projection_index_bytes{}, projection_virtual_bytes{};
  uint64_t output_planned_bytes{}, output_reserved_bytes{}, output_index_bytes{}, output_virtual_bytes{};
};
struct retained_spr_trial {
  uint64_t state_before{}, state_after{}, attempts{}, invalid_proposals{};
  uint64_t incumbent_score{}, incumbent_ua_score{}, candidate_score{}, candidate_ua_score{};
  bool accepted{};
  spr_result move{};
  uint64_t node_slots{}, edge_slots{}, candidate_nodes{}, candidate_edges{}, retained_nodes{}, retained_edges{};
  uint64_t proposal_ns{}, decision_ns{};
  retained_spr_query query{};
};
// Caller retains every owner and record through the full scope join. The
// kernel never initializes or reconstructs the working tree. The campaign
// starts from a sampled view with NO warm-up moves; later callers may continue
// a previously retained incumbent. Only the private working owner is mutated.
// Topology retention alone does not continue RNG: keyed remains the default on
// EVERY call. Use continued plus the preceding final_rng_state to resume draws.
// This kernel never emits the chosen publication.
struct retained_spr_job {
  uint64_t id{};
  working_tree* working{};
  memory_budget* memory{};
  load_options options{};
  fitch_options algorithm{};
  retained_spr_options operation{};
  retained_spr_mode mode{retained_spr_mode::direct};
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::point};
  retained_spr_trial* trials{};
  size_t trial_capacity{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  retained_spr_query initial{};
  uint64_t initial_rng_state{}, final_rng_state{}, initial_node_slots{}, initial_edge_slots{};
  uint64_t final_score{}, final_ua_score{}, completed_trials{}, accepted{}, ties{}, worse{}, query_count{}, exhausted{};
  uint64_t initial_score_ns{}, trials_ns{}, validation_ns{}, total_ns{}, allocation_delta{}, copy_delta{};
};
// Strict score decrease commits; ties/worse roll back exactly. Eight requested
// trials means eight VALID candidate topologies, not eight pair draws.
// Exhaustion/failure blocks publication. Completed earlier commits survive;
// every pending edit is rolled back before a failed/cancelled return. Stops are
// observed before scoring, after proposal/query and between trials, never
// inside a synchronous query. A stop after the last query still rolls it back.
bool run_retained_spr(retained_spr_job&, ogi::stop_token = {}) noexcept;

}  // namespace ogi_phylo
