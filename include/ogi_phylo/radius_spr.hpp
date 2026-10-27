#pragma once

#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/working_fitch.hpp>

namespace ogi_phylo {

// Opt-in search-source condensation only. Every named leaf, its payload and
// every destination remain present. Multiplicity and seeded choices can change.
enum class radius_spr_source_policy : uint8_t { all_nodes = 0, identical_sibling_leaves = 1 };

struct radius_spr_options {
  uint64_t radius{2}, pair_cap{8};
  working_fitch_scoring scoring{working_fitch_scoring::full_tree};
};
// One emitted lateral pair, including native-invalid binary no-ops. attempted
// marks EVERY begin_trial call; valid marks its success. Scores exist only when
// scored is true. Slot counts are AFTER its pending rollback or failed begin.
struct radius_spr_candidate {
  uint64_t src{}, dst{}, lca{}, score{}, ua_score{};
  bool attempted{}, valid{}, scored{};
  errc problem{errc::none};
  uint64_t problem_offset{}, node_slots{}, edge_slots{};
  uint64_t proposal_ns{}, score_ns{}, rollback_ns{};
};
struct radius_spr_report {
  // baseline_scored is an observation, not an assumption that zero is absent.
  bool attempted{}, complete{}, incomplete{}, selected{}, committed{}, cancelled{}, baseline_scored{};
  uint64_t baseline_score{}, baseline_ua_score{}, score{}, ua_score{};
  uint64_t best_score{}, best_ua_score{}, best_index{spr_no_id};
  uint64_t src{spr_no_id}, dst{spr_no_id}, lca{spr_no_id};
  uint64_t pairs{}, invalid_pairs{}, scored_pairs{}, improving{}, ties{}, worse{}, query_count{};
  uint64_t initial_nodes{}, initial_edges{}, initial_node_slots{}, initial_edge_slots{};
  uint64_t live_nodes{}, live_edges{}, node_slots{}, edge_slots{};
  uint64_t baseline_ns{}, scan_ns{}, replay_ns{}, validation_ns{}, query_ns{}, total_ns{};
  uint64_t allocation_delta{}, copy_delta{};
  spr_result move{};
  // Explicit affected-ancestor scans retain one baseline index in SCORE until
  // the scan ends. It is released before any winner replay; capacities and
  // prepare work are separate from cumulative trial-query work.
  working_fitch_index_metrics index{};
};
// Every owner/span survives the call and any enclosing batch join. Working is
// exclusive/nonpending and borrows its frozen source. Scoring memory differs
// from both. Candidate capacity covers ALL pair_cap records, including invalid
// pairs. Plan pair_cap+1 stable graft slots (plus up to four edges each), not
// merely accepted moves. Caller budgets own all records; no cursor is retained.
struct radius_spr_job {
  uint64_t id{};
  working_tree* working{};
  memory_budget* memory{};
  load_options options{};
  fitch_options algorithm{};
  radius_spr_options operation{};
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::stream};
  radius_spr_candidate* candidates{};
  size_t candidate_capacity{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  radius_spr_report report{};
};

// Enumerate original active source IDs, then ascend/sibling-preorder lateral
// destinations within radius+1 edges. Score/rollback EVERY valid candidate on
// ONE baseline. Only a complete scan replays/commits the strict minimum, ties
// by (src,dst). The replay is NOT rescored. No improvement is success. A cap,
// stop or real failure preserves active baseline (but charged inactive history
// may grow); no successful native commit has a later fallible/stop boundary.
// report.score/ua_score describe the active endpoint; best_* may describe an
// uncommitted prefix observation. selected requires completeness; committed
// requires successful replay. Fresh assigned output remains the caller's job.
// affected_ancestors prepares one private scan-local baseline index under the
// same scoring limit. It never survives this call or an accepted replay.
bool run_radius_spr(radius_spr_job&, ogi::stop_token = {}) noexcept;

namespace radius_spr_detail {
// Compiled typed executor preflight, no record/topology mutation. Accounts the
// controller, unique source CURRENT charges, and distinct working/score LIMITs.
bool check_jobs(radius_spr_job*, size_t count, memory_budget* controller,
                uint64_t aggregate, uint64_t& admission, error&) noexcept;
}
} // namespace ogi_phylo
