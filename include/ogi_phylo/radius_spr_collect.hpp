#pragma once

#include <ogi_phylo/radius_spr.hpp>
#include <ogi_phylo/sampling_spr.hpp>

namespace ogi_phylo {

enum class radius_spr_collect_acceptance : uint8_t {
  strict_profitable = 0,
  nonworsening = 1,
};
enum class radius_spr_collect_mode : uint8_t { ranked = 0, all_profitable = 1 };
// Ranked native jobs accept K1..50 in caller-owned complete spans. Application
// facades may retain smaller copied histories and impose their own K bound.
inline constexpr uint64_t radius_spr_rank_capacity = 50;
struct radius_spr_collect_options {
  uint64_t radius{2}, pair_cap{8}, max_moves{1};
  radius_spr_collect_acceptance acceptance{radius_spr_collect_acceptance::strict_profitable};
  radius_spr_collect_mode mode{radius_spr_collect_mode::ranked};
  working_fitch_scoring scoring{working_fitch_scoring::full_tree};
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
  working_fitch_index_metrics index{};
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

// One fresh private topology and scratch owner. The caller supplies stable
// objects/budgets and destroys WORK before the frozen source. begin/end are
// GLOBAL candidate ordinals, not source IDs. Unused advertised lanes stay
// pending/uninitialized, except lane0 initializes for the baseline even when
// there are no pairs. report contains range-only work (no baseline query);
// slot histories and timings are lane-local, not serial-scan equivalents.
struct radius_spr_parallel_lane {
  working_tree* working{};
  memory_budget* working_memory{};
  memory_budget* memory{}; // Distinct scoring scratch.
  uint64_t begin{}, end{}, initialize_ns{}, allocation_delta{}, copy_delta{};
  bool initialized{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  // Indexed lanes report trial work/private query scratch only; shared cache
  // preparation, dimensions and mask capacity belong to report.scan.index.
  radius_spr_report report{};
};
struct radius_spr_source_metrics {
  bool prepared{};
  uint64_t leaf_sources{}, representative_sources{}, condensed_sources{};
  // Descriptor payload only, excluding allocator headers; charged to lane0
  // SCORE until the joined epoch closes. Preparation runs once across passes.
  uint64_t workspace_bytes{}, preparation_ns{};
};
struct radius_spr_parallel_report {
  // Global pairs/ranks, no aggregate slot IDs. scan_ns is joined scoring wall;
  // query_ns is SUM query work, including the ONE coordinator baseline.
  // Indexed preparation is counted once. Query work is the lane SUM;
  // workspace_bytes bounds the retained cache plus all private query peaks,
  // or the larger baseline-build bound. It is not an observed budget peak.
  radius_spr_collect_report scan{};
  bool journal_complete{};
  spr_trial_history trial_history{spr_trial_history::retain_history};
  uint64_t initialized_lanes{}, active_lanes{}, initialize_ns{}, enumeration_ns{};
  uint64_t source_current_bytes{}, controller_current_bytes{}, reserved_bytes{};
  radius_spr_source_policy source_policy{radius_spr_source_policy::all_nodes};
  radius_spr_source_metrics sources{};
};
// Every private WORK initializes from the fresh immutable source, preserving
// its dense node/edge IDs and fixed UA. Default enumeration uses that domain;
// optional checked logical_work below supplies evolved coordinates only.
// options is an initialization template: memory must be null; each lane
// supplies its real WORK/SCORE owners. All advertised lanes/limits/spans are
// checked before writes. Source CURRENT and controller CURRENT count once.
// As in direct graph WORK initialization, a nonreference UA requires an
// explicit matching options.root_boundary in source->genome_storage; external
// boundary stores are not accepted. A boundary never reseeds source.
// One baseline query and complete CAP+lookahead enumeration precede scoring;
// Ranked mode publishes strict topK1..50 after every range joins successfully.
// Explicit all_profitable requires max_moves0 and a pair_cap rank span. It
// publishes every strict directed record in global traversal order; the full
// scored journal still contains neutral/worse records in BOTH modes.
// No trial commits, graph outputs, source mutation or RNG work. Candidate
// records on failure are diagnostic only; ranked_moves remains zero. All
// objects/source/caller spans survive the enclosing call and worker drain.
// affected_ancestors prepares one shared immutable baseline under lane0 SCORE.
// All active fresh lanes bind to that exact baseline before dispatch and use
// their own SCORE scratch. The cache survives join/drain and is released before
// ranks are published. No cache or mutable query binding escapes this call.
struct radius_spr_parallel_job {
  uint64_t id{};
  const graph* source{};
  // Optional evolved coordinate domain. The coordinator checks its live
  // topology/weights, leaf identities/genomes and fixed UA against source's
  // increasing source_id map, then enumerates ONLY this restored WORK. Range
  // trials use fresh dense source coordinates; journal/rank/error node IDs
  // remain logical. Interior genomes may differ after fresh Fitch assignment.
  // Both trees, their stores and budgets stay immutable/live through drain.
  // Null preserves the original fresh-source enumeration contract above.
  const working_tree* logical_work{};
  // Actual restored logical score, active only with logical_work. The fresh
  // SOURCE baseline must agree before any scoring range is submitted.
  uint64_t logical_score{}, logical_ua_score{};
  load_options options{};
  fitch_options algorithm{};
  radius_spr_options operation{};
  uint64_t max_moves{1};
  radius_spr_collect_mode mode{radius_spr_collect_mode::ranked};
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::stream};
  radius_spr_parallel_lane* lanes{};
  size_t lane_count{}; // 1..64, no greater than prepared executor capacity.
  radius_spr_candidate* candidates{};
  size_t candidate_capacity{}; // At least pair_cap, including invalid pairs.
  radius_spr_rank* ranks{};
  size_t rank_capacity{}; // max_moves in ranked mode, pair_cap in ALL.
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  radius_spr_parallel_report report{};
  // Explicit private scoring policy. Reuse keeps at most one trial graft and
  // four edges beyond the fresh baseline. Successful rollback records contain
  // that baseline's actual slot counts; transient graft IDs repeat. Query/cache
  // borrows end before reclamation. A failed begin can retain an unpublished
  // partial tail and stops its range. Logical CAP journals/ranks are unchanged.
  spr_trial_history trial_history{spr_trial_history::retain_history};
  // Keep the first ordered child in each exact-genome sibling-leaf group as
  // a SOURCE. Other leaves remain destinations; inner sources are unchanged.
  // The filtered neighborhood defines CAP, candidate ordinals and ranks.
  // Preparation is O(L) scratch and O(L log L) comparisons, not sibling pairs.
  radius_spr_source_policy source_policy{radius_spr_source_policy::all_nodes};
};

struct radius_spr_ranked_packet_report {
  bool enumeration_complete{};
  uint64_t attempted_packets{}, completed_packets{}, last_begin{}, last_end{}, peak_packet_pairs{};
  sampling_spr_batch_metrics last_batch{};
};
// Opt-in finite packet-boundary checkpoint, separate from complete ranks.
// An available rank is strict-profitable on the same immutable SOURCE/baseline
// and uses that scan's coordinates. Keep that SOURCE/baseline unchanged until
// replay/materialization. This is a scored witness, not an owned TREE: replay
// and independent exact Fitch verification are required before publication.
// Error/cancellation before the requested fence exposes no available rank;
// in-flight/failed-packet salvage is deliberately outside this first contract.
struct radius_spr_ranked_checkpoint {
  bool attempted{},available{},prefix_limited{},neighborhood_complete{},cancelled{};
  uint64_t max_completed_packets{},completed_packets{},counted_pairs{},scored_pairs{};
  uint64_t baseline_score{},baseline_ua_score{};
  radius_spr_rank best{};
  // Soft scan budget includes preparation; observed only before packets and
  // after joined reductions. Full completion wins. No hard wall-time bound:
  // preparation/a packet may overrun; independent verification is separate.
  uint64_t max_scan_ns{},scan_elapsed_ns{};
  bool budget_exhausted{};
};
// Explicit strict ranked collection with bounded caller storage. scan contains
// the existing source/logical-coordinate, lane, K and scoring configuration.
// Its candidate span is a reusable packet, independent of operation.pair_cap;
// mode must be ranked and trial_history must explicitly be reuse_scratch.
// A complete CAP+lookahead counting pass precedes packet writes/worker tasks.
// Each joined packet is reduced locally in (score,src,dst) order using GLOBAL
// candidate ordinals. No rank prefix is consumable before complete success.
// scan.report.scan contains global counted/scored work; journal_complete stays
// false because no full journal exists. Lanes and candidates hold actual LAST
// packet observations; initialized WORK and the shared cache persist between
// packets. Unused LAST lanes can remain initialized with empty range reports.
// Every query/cache borrow ends before return, while caller WORK still borrows
// source until destroyed. Failure keeps genuine partial trial tails and no ranks.
// Existing full-journal APIs and their default storage/policies are unchanged.
struct radius_spr_ranked_packet_job {
  radius_spr_parallel_job scan{};
  radius_spr_ranked_packet_report packets{};
  radius_spr_ranked_checkpoint checkpoint{};
};

namespace radius_spr_collect_detail {
bool check_jobs(radius_spr_collect_job*, size_t count, memory_budget* controller,
                uint64_t aggregate, uint64_t& admission, error&) noexcept;
}
} // namespace ogi_phylo
