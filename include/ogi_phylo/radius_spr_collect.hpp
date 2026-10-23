#pragma once

#include <ogi_phylo/radius_spr.hpp>

namespace ogi_phylo {

enum class radius_spr_collect_acceptance : uint8_t {
  strict_profitable = 0,
  nonworsening = 1,
};
enum class radius_spr_collect_mode : uint8_t { ranked = 0, all_profitable = 1 };
struct radius_spr_collect_options {
  uint64_t radius{2}, pair_cap{8}, max_moves{1};
  radius_spr_collect_acceptance acceptance{radius_spr_collect_acceptance::strict_profitable};
  radius_spr_collect_mode mode{radius_spr_collect_mode::ranked};
};
struct radius_spr_rank {
  uint64_t candidate_index{spr_no_id}, src{spr_no_id}, dst{spr_no_id}, lca{spr_no_id};
  uint64_t score{}, ua_score{};
};
struct radius_spr_collect_report {
  bool attempted{}, baseline_scored{}, complete{}, incomplete{}, cancelled{};
  uint64_t baseline_score{}, baseline_ua_score{};
  uint64_t pairs{}, invalid_pairs{}, scored_pairs{}, profitable_pairs{}, ties{}, worse{}, query_count{};
  uint64_t ranked_moves{};
  uint64_t initial_nodes{}, initial_edges{}, initial_node_slots{}, initial_edge_slots{};
  uint64_t live_nodes{}, live_edges{}, node_slots{}, edge_slots{};
  uint64_t baseline_ns{}, scan_ns{}, rank_ns{}, query_ns{}, total_ns{};
  uint64_t allocation_delta{}, copy_delta{};
};
// Exclusive working topology and its frozen source survive this call/join.
// Score memory differs from both owners. Caller owns ALL pair_cap candidate
// records and max_moves rank records (pair_cap ranks in ALL); their complete
// declared spans are checked. Plan pair_cap+max_moves stable graft slots in
// ranked mode, or 2*pair_cap in ALL, and four times that edge history:
// collection itself never commits; the extra slots permit caller rank replay.
struct radius_spr_collect_job {
  uint64_t id{};
  working_tree* working{};
  memory_budget* memory{};
  load_options options{};
  fitch_options algorithm{};
  radius_spr_collect_options operation{};
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::stream};
  radius_spr_candidate* candidates{};
  size_t candidate_capacity{};
  radius_spr_rank* ranks{};
  size_t rank_capacity{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  radius_spr_collect_report report{};
};

// Scan ONE frozen active baseline with the same lateral cursor/query/rollback
// kernel as radius-best. Only a complete successful scan publishes ranks, in
// (score,src,dst) order, strictly below baseline_score by default. Explicit
// nonworsening acceptance also admits equal scores; scan counts stay unchanged.
// Equal output topologies are NOT deduplicated. Failure/stop leaves no consumable
// rank prefix and never commits a working trial; charged inactive slot history
// remains observable.
// Explicit ALL requires max_moves==0 and strict_profitable acceptance. It emits
// EVERY profitable directed record in original candidate/traversal order, not
// score order; no topology deduplication or topK truncation. Both caller spans
// must hold at least pair_cap records. Only a complete successful call publishes
// ranked_moves; raw partial rank writes on failure/stop are not consumable.
bool run_radius_spr_collect(radius_spr_collect_job&, ogi::stop_token = {}) noexcept;

namespace radius_spr_collect_detail {
bool check_jobs(radius_spr_collect_job*, size_t count, memory_budget* controller,
                uint64_t aggregate, uint64_t& admission, error&) noexcept;
}
} // namespace ogi_phylo
