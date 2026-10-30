#pragma once

#include <ogi_phylo/rs_fold.hpp>
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo {
// One exhaustive neighborhood of a FIXED rooted binary carrier. A move prunes
// a proper nonroot subtree, suppresses its parent with a unit bridge, and
// subdivides any residual edge except that identity bridge (including UA).
struct rs_spr_limits {
  rs_limits work{100000000000ULL};
  uint64_t max_classes{1000000},tile_classes{16},max_cuts{100000},max_moves{100000000};
  ogi::stop_token cancellation{};
};
struct rs_spr_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t nodes{},classes{},sites{},logical_leaves{},cuts{},moves{};
  // Counts are move pairs, not distinct resulting topologies. A cut with no
  // nonidentity target completes without a class replay. Partial cell counters
  // remain admitted work prefixes; only completed cuts add moves_scored.
  // classes_completed is the largest successful tile prefix of any cut,
  // not a sum across replays. tiles counts attempted per-cut tile evaluations.
  uint64_t cuts_started{},cuts_completed{},moves_scored{},classes_completed{};
  uint64_t tiles{},max_tile_classes{},inside_node_class_cells{},outside_node_class_cells{},target_class_cells{};
  uint64_t work{},prepare_work{},search_work{},seed_work{};
  // Seed totals are valid only when seed_verified; that flag survives a later
  // censored sweep, distinguishing a verified zero from an unscored seed.
  uint64_t seed_score{},seed_ua_score{};
  uint64_t selected_cut{__UINT64_MAX__},selected_target{__UINT64_MAX__};
  // Exhaustive provisional ranks are never pruning bounds. Only the terminal
  // strict winner is temporarily emitted/full-scored before final publication;
  // its output retires to the exact preexisting output-budget baseline.
  uint64_t winner_attempts{},winner_verified{},winner_work{},winner_score_work{};
  uint64_t winner_materialized_nodes{},winner_topology_copy_bytes{};
  uint64_t materialized_nodes{},materialized_clade_members{},topology_copy_bytes{};
  uint64_t score{},ua_score{};
  rs_score_metrics verification{};
  // prepared means the complete fixed-binary neighborhood was admitted; it
  // does not imply a seed score, completed sweep or available output.
  bool prepared{},seed_verified{},completed{},verified{},improved{},plateau{},no_eligible{},cancelled{};
};
enum class rs_spr_descent_outcome : uint8_t { unavailable,retained_incomplete,plateau,no_eligible };
enum class rs_spr_descent_stop : uint8_t { none,sweep_limit,resource_limit,cancelled,invalid };
struct rs_spr_descent_limits {
  // sweep.work is ONE cumulative cap, including controller preparation, seed
  // verification, every completed/failed sweep prefix and owner handoff.
  // Other sweep limits apply to each fresh full neighborhood.
  rs_spr_limits sweep{};uint64_t max_sweeps{1};
};
struct rs_spr_descent_metrics {
  rs_status status{rs_status::unavailable};
  rs_spr_descent_outcome outcome{rs_spr_descent_outcome::unavailable};
  rs_spr_descent_stop stop{rs_spr_descent_stop::none};
  // Retained incomplete is a usable verified checkpoint, not a completed
  // search. Its resource/cancel cause is copied here and cleared from err.
  error stop_error{};
  uint64_t nodes{},classes{},sites{},logical_leaves{};
  uint64_t work{},prepare_work{},seed_work{},controller_work{},sweep_work{};
  uint64_t sweeps_attempted{},sweeps_completed{},improvements{};
  uint64_t cuts_completed{},moves_scored{},target_class_cells{};
  uint64_t seed_score{},seed_ua_score{},score{},ua_score{};
  //0 retains the initial source backing,1 primary output,2 alternate output.
  // Both output budgets outlive the call. Afterwards only the reported live
  // output budget (if1/2), and the original pinned observation/source budget,
  // outlive the returned backing/aliases; an empty losing budget may retire.
  uint64_t retained_budget{};
  rs_spr_metrics last_sweep{};
  // prepared is fixed-binary carrier admission only. seed_verified authorizes
  // seed totals, including zero; retained authorizes current totals/ownership.
  bool prepared{},seed_verified{},retained{},retained_is_seed{},completed{},plateau{},no_eligible{},cancelled{};
};
} // namespace ogi_phylo
