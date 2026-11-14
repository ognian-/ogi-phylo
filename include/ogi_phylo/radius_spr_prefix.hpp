#pragma once

#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>

namespace ogi_phylo {
struct radius_spr_retained_prefix_options {
  uint64_t max_commits{1},packets_per_scan{1};
  uint64_t max_scan_ns{};
};
struct radius_spr_retained_prefix_report {
  bool attempted{},score_known{},cancelled{};
  bool converged{},prefix_no_improvement{},commit_limit_reached{};
  bool budget_exhausted{};
  uint64_t max_scan_ns{},scan_elapsed_ns{};
  uint64_t attempted_scans{},completed_scans{},committed_moves{};
  uint64_t initial_score{},initial_ua_score{},score{},ua_score{};
  uint64_t counted_pairs{},scored_pairs{},invalid_pairs{},profitable_pairs{},ties{},worse{};
  uint64_t attempted_packets{},completed_packets{},reserved_bytes{},total_ns{};
  uint64_t index_node_site_cells{},index_edge_site_cells{};
  // Candidate query work is separate from cohort maintenance. Copy bytes
  // include baseline/query/maintenance count copies; old mask bytes are separate.
  uint64_t support_cache_query_cells{},support_cache_delta_cells{},support_cache_copy_bytes{};
  radius_spr_ranked_checkpoint last_checkpoint{};
  // A last winning checkpoint describes its precommit baseline; it has
  // already been consumed and is diagnostic, not a replay capability on MAIN.
  spr_result last_move{};
  // Existing cohort ownership/maintenance observations. No uniform chooser
  // or lookup is run; execution lookup counters and RNG work stay zero.
  radius_spr_walk_retained_packet_metrics cohort{};
  // Actual sparse query work summed across this call's scans, including a
  // failed last packet. Preparation and maintenance remain separate in cohort.
  working_fitch_index_metrics sparse_queries{};
};
// The executor's opt-in retained prefix consumer mutates one restored MAIN.
// packet.scan.logical_work must be &MAIN and source its original frozen owner.
// Indexed scoring, strict K1 and reuse_scratch are required. MAIN and private
// lanes plan max_commits committed grafts plus one scoring trial; source,
// owners and caller packet/rank spans survive the call and joined cleanup.
// The first actual baseline seeds score only after successful preparation/CAP.
// Each prefix chooses its strict best, joins, then replays on MAIN. A full
// no-winner scan converges for the requested radius/source policy; an incomplete
// no-winner prefix does not establish convergence. A commit-limit stop is bounded
// progress. No RNG/cross-call state.
// A positive soft budget covers initial preparation, promotions, joined scans
// and replay across the whole call. Checks occur at joined boundaries; a
// winning joined prefix may commit once after time expires. Final verification
// belongs to the owner and is outside this scan budget. Zero disables time.
// Later failure retains real prior MAIN commits/report score, never the failed
// scan's witness. Final owning output still needs independent Fitch validation.
}
