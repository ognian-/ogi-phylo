#pragma once

#include <ogi_phylo/radius_spr.hpp>

namespace ogi_phylo {

struct radius_spr_descent_options {
  uint64_t radius{2}, pair_cap{20}, max_epochs{3};
};
struct radius_spr_descent_report {
  bool attempted{}, converged{}, epoch_limit_reached{}, cancelled{}, score_known{};
  // Calls attempted, calls returning success, and accepted private winners.
  // last.complete can still be true on a later replay/stop failure.
  uint64_t attempted_epochs{}, completed_epochs{}, committed_epochs{};
  uint64_t initial_score{}, initial_ua_score{}, score{}, ua_score{};
  uint64_t pairs{}, invalid_pairs{}, scored_pairs{}, improving{}, ties{}, worse{}, query_count{};
  uint64_t initial_nodes{}, initial_edges{}, initial_node_slots{}, initial_edge_slots{};
  uint64_t live_nodes{}, live_edges{}, node_slots{}, edge_slots{};
  uint64_t baseline_ns{}, scan_ns{}, replay_ns{}, validation_ns{}, query_ns{}, total_ns{};
  uint64_t allocation_delta{}, copy_delta{};
  radius_spr_report last{};
};
// The candidate journal is reused for the latest epoch; epochs retains each
// actual leaf call's complete/partial copied report. Both caller-owned spans
// and every referenced owner survive the call and any enclosing batch join.
// Working is exclusive and nonpending; source stays frozen. Score memory is
// distinct from working/source. Plan max_epochs*(pair_cap+1) stable graft slots
// and four times that edge history, in addition to ACTUAL historical slots.
struct radius_spr_descent_job {
  uint64_t id{};
  working_tree* working{};
  memory_budget* memory{};
  load_options options{};
  fitch_options algorithm{};
  radius_spr_descent_options operation{};
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::stream};
  radius_spr_candidate* candidates{};
  size_t candidate_capacity{};
  radius_spr_report* epochs{};
  size_t epoch_capacity{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  radius_spr_descent_report report{};
};

// Serial complete best-improvement epochs on ONE private topology. Only a
// successful complete no-improvement epoch converges; a last permitted winner
// is successful bounded progress. Later failure/cancellation keeps prior
// private commits and the current epoch baseline, never a partial winner.
// score_known distinguishes an actual endpoint from an unscored first failure;
// a later unscored failure cannot erase a previously known endpoint. The last
// partial report and epoch prefix remain truthful. No successful terminal
// commit has a subsequent fallible finalization or cancellation fence.
bool run_radius_spr_descent(radius_spr_descent_job&, ogi::stop_token = {}) noexcept;

namespace radius_spr_descent_detail {
// No caller record/journal/topology mutation on failed batch preflight. Count
// controller CURRENT, each unique source CURRENT and private work/score LIMITs.
bool check_jobs(radius_spr_descent_job*, size_t count, memory_budget* controller,
                uint64_t aggregate, uint64_t& admission, error&) noexcept;
}
} // namespace ogi_phylo
