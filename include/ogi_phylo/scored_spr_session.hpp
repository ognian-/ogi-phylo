#pragma once

#include <ogi_phylo/scored_spr.hpp>
#include <ogi_phylo/merge.hpp>

namespace ogi_phylo {

// The legacy one-round seed and API are unchanged. Session rounds are zero-based.
uint64_t scored_spr_session_seed(uint64_t campaign, uint64_t round,
                                 uint64_t logical_id) noexcept;

struct scored_spr_session_options {
  // graphs.memory is null or equal to batch.memory; all private graph budgets
  // are installed by the session. The original source may use another budget.
  load_options graphs{};
  fitch_options algorithm{};
  // memory is the serial controller budget; aggregate_owned_bytes caps ALL
  // owners, including a distinct original-source budget and the merge quota.
  scored_spr_batch_options batch{};
  uint64_t rounds{3}, candidates{4}, seed{1979}, max_attempts{64};
  uint64_t job_bytes{uint64_t{128} << 20}, merge_bytes{uint64_t{512} << 20};
};
struct scored_spr_session_candidate {
  uint64_t id{};
  const scored_spr_pair* prescribed{};
  size_t prescribed_count{};
};
struct scored_spr_budget_observation {
  uint64_t limit{}, current{}, peak{}, scratch_peak{}, allocations{}, copies{};
};
struct scored_spr_graph_observation {
  uint64_t nodes{}, edges{}, mutations{}, alleles{};
  uint64_t planned_bytes{}, reserved_bytes{}, metadata_bytes{}, index_bytes{}, virtual_bytes{};
};
struct scored_spr_error_record { errc code{errc::none}; uint64_t offset{}; };
// Historical records contain no graph/budget/proposal pointers. Budget peaks,
// allocations and copies are cumulative observations of the persistent slot;
// they must not be summed across repeated uses of that slot.
struct scored_spr_candidate_record {
  uint64_t round{}, id{}, source_generation{}, source_score{};
  uint64_t proposal_begin{}, proposal_capacity{};
  scored_spr_status status{scored_spr_status::pending};
  scored_spr_metrics metrics{};
  scored_spr_error_record problem{};
  scored_spr_budget_observation work_budget{}, output_budget{};
  scored_spr_graph_observation snapshot{}, output{};
};
struct scored_spr_round_record {
  uint64_t round{}, generation_before{}, generation_after{}, score_before{}, score_after{};
  uint64_t candidate_begin{}, candidate_count{}, merge_graphs_before{}, merge_graphs_after{};
  scored_spr_selection selection{};
  scored_spr_batch_metrics batch{};
  scored_spr_error_record problem{};
  bool completed{}, promoted{};
  uint64_t retirement_ns{}, selection_ns{}, merge_ns{}, total_ns{};
  uint64_t aggregate_admission_bytes{}, owned_live_bytes{}, retained_virtual_bytes{};
};
struct scored_spr_session_metrics {
  uint64_t attempted_rounds{}, completed_rounds{}, promotions{}, generation{};
  uint64_t initial_score{}, score{}, normalization_ns{};
  fitch_metrics normalization{};
  fitch_validation_metrics normalization_validation{};
  // These totals visit each persistent budget ONCE. Peak sums are conservative
  // independent high-water bounds, never observed simultaneous peaks.
  uint64_t owned_live_bytes{}, owned_peak_upper_bound_bytes{}, scratch_peak_upper_bound_bytes{};
  uint64_t allocation_count{}, tracked_copy_bytes{}, aggregate_admission_bytes{};
  // Live graph/merge arenas and indexes exclude retired graph generations.
  // Acquired history includes released working/runtime/generation arenas.
  // Working geometry is complete after successful initialization; inherited
  // failed-init geometry may be incomplete. Budget live/peaks remain actual.
  uint64_t retained_virtual_bytes{}, retained_index_bytes{};
  uint64_t acquired_planned_bytes{}, acquired_reserved_bytes{}, acquired_metadata_bytes{};
  uint64_t acquired_virtual_bytes{}, virtual_peak_upper_bound_bytes{};
  uint64_t runtime_virtual_bytes{}, candidate_ns{}, merge_ns{}, retirement_ns{};
  uint64_t final_snapshot_ns{}, final_validation_ns{};
  scored_spr_budget_observation merge_budget{};
};

struct scored_spr_session_impl;
// Synchronous bounded controller. Source AND its budget outlive this owner.
// Normalize exactly once, use N+1 stable output slots and N work/snapshot slots,
// and add initial plus each strict winner once to one serial merge accumulator.
// No graph or budget moves. Private budgets persist when graph slots retire.
class scored_spr_session {
  memory_budget* memory_{};
  scored_spr_session_impl* impl_{};
 public:
  scored_spr_session() noexcept = default;
  ~scored_spr_session();
  scored_spr_session(const scored_spr_session&) = delete;
  scored_spr_session& operator=(const scored_spr_session&) = delete;
  bool initialize(const graph&, const scored_spr_session_options&, error&) noexcept;
  // Optional specs have exactly candidates entries, distinct IDs, and optional
  // prescribed pairs valid through this synchronous call. Null selects IDs 0..N-1.
  // The NEXT invocation invalidates prior last_round graph views, after the
  // caller has finished all proof consumers. Jobs are joined before return.
  // Exhaustion/no improvement still completes a round; all bounded rounds run.
  bool run_round(error&, const scored_spr_session_candidate* = nullptr,
                 size_t count = 0) noexcept;
  const graph* incumbent() const noexcept;
  uint64_t score() const noexcept;
  uint64_t generation() const noexcept;
  bool terminal() const noexcept;
  const graph* last_round_source() const noexcept;
  const scored_spr_job* last_round(size_t& count) const noexcept;
  const scored_spr_round_record* round_journal(size_t& count) const noexcept;
  const scored_spr_candidate_record* candidate_journal(size_t& count) const noexcept;
  const scored_spr_proposal* proposals(size_t& count) const noexcept;
  scored_spr_session_metrics metrics() const noexcept;
  // Stable slot indices permit independent once-per-budget final accounting.
  scored_spr_budget_observation output_budget(size_t slot) const noexcept;
  scored_spr_budget_observation work_budget(size_t slot) const noexcept;
  const merge_metrics& merge_observations() const noexcept;
  // All configured rounds must have completed. Fresh independently owned
  // destination with a fresh DISTINCT budget; reserve its LIMIT against all
  // retained CURRENT charges before snapshot/validation. Failure leaves a
  // destroy-only partial destination. The caller performs application-specific
  // leaf checks/export before claiming success. Output can outlive the session.
  bool snapshot_merged(graph&, const load_options&, error&) const noexcept;
  // Any candidate/cancellation/commit failure is terminal. Failed merge.add
  // poisons the accumulator; previous incumbent and prior committed journal
  // stay accessible, but no further snapshot/retry or rollback is promised.
  // Serial add+promotion is one noninterruptible commit phase; cancellation is
  // observed before it, and next round/final boundary after a successful commit.
};

}  // namespace ogi_phylo
