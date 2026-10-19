#pragma once

#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/merge.hpp>

namespace ogi_phylo {

enum class anchored_publication_policy { strict_improvement, collect_scored_variant };
enum class anchored_publication_kind { none, normalized, scored_candidate };
enum class anchored_root_schedule { repeated, wave_major };
struct anchored_session_options {
  // graphs.memory is null or batch.memory. Source and its budget outlive the
  // session. Roots are copied during initialize. Repeated uses exactly width
  // entries every wave; wave_major uses width*waves entries at wave*width+slot.
  load_options graphs{};
  fitch_options algorithm{};
  // Four default slots reserve sixteen128 MiB graph quotas plus2 GiB merge;
  // leave room for source, atlas and control rather than defaulting to4 GiB.
  anchored_batch_options batch{.aggregate_owned_bytes=uint64_t{8} << 30};
  const uint64_t* roots{};
  size_t root_count{};
  anchored_root_schedule root_schedule{anchored_root_schedule::repeated};
  uint64_t waves{4}, width{4}, job_start{}, generation{1}, seed{1979}, max_attempts{64};
  uint64_t job_bytes{uint64_t{128} << 20}, merge_bytes{uint64_t{2} << 30};
  // Collection is explicit benchmark enrichment, not optimization: publish a
  // valid scored SPR candidate even on equal/worse score; exhaustion skips.
  anchored_publication_policy publication_policy{anchored_publication_policy::strict_improvement};
};
struct anchored_session_candidate {
  const scored_spr_pair* prescribed{};
  size_t prescribed_count{};
};
struct anchored_budget_observation {
  uint64_t limit{}, current{}, peak{}, scratch_peak{}, allocations{}, copies{};
};
struct anchored_graph_observation {
  uint64_t nodes{}, edges{}, mutations{}, alleles{};
  uint64_t planned_bytes{}, reserved_bytes{}, metadata_bytes{}, index_bytes{}, virtual_bytes{};
};
struct anchored_error_record { errc code{errc::none}; uint64_t offset{}; };
// Pointer-free history survives slot retirement. Budget observations are
// CUMULATIVE persistent-slot observations, not summable per-wave storage.
// allocation_delta/copy_delta describe only this use of each phase slot.
struct anchored_session_job_record {
  uint64_t wave{}, id{}, source_node{}, source_parent{}, source_edge{}, generation{};
  uint64_t preorder_begin{}, preorder_end{}, proposal_begin{}, proposal_capacity{};
  anchored_job_status status{anchored_job_status::pending};
  scored_spr_status candidate_status{scored_spr_status::pending};
  anchored_error_record problem{};
  uint64_t original_score{}, normalized_score{}, selected_score{};
  bool improved{}, selected_candidate{}, committed{};
  // Eligible publication intent, NOT evidence that the irreversible add ran.
  // Whole-wave failure/cancellation leaves none; a later serial add failure
  // retains intents and exact committed flags. Optimizer selection is separate.
  anchored_publication_kind publication_kind{anchored_publication_kind::none};
  uint64_t publication_score{};
  anchored_extraction_metrics extraction{};
  fitch_metrics normalization{};
  fitch_validation_metrics normalization_validation{};
  scored_spr_metrics candidate{};
  anchored_graph_observation graphs[4]{};
  anchored_budget_observation budgets[4]{};
  uint64_t allocation_delta[4]{}, copy_delta[4]{};
  uint64_t extraction_ns{}, normalization_ns{}, total_ns{};
};
struct anchored_session_wave_record {
  uint64_t wave{}, job_begin{}, job_count{}, merge_graphs_before{}, merge_graphs_after{}, committed{};
  bool completed{};
  anchored_error_record problem{};
  anchored_batch_metrics batch{};
  uint64_t retirement_ns{}, dispatch_ns{}, commit_ns{}, total_ns{};
  uint64_t aggregate_admission_bytes{}, owned_live_bytes{}, retained_virtual_bytes{};
};
struct anchored_session_metrics {
  uint64_t attempted_waves{}, completed_waves{}, evaluated_jobs{}, succeeded{}, failed{}, cancelled{};
  uint64_t improved{}, committed{}, exhausted{}, generation{};
  // Eligible intents include any uncommitted tail after a serial add failure.
  // Score tiers count ACTUAL committed inputs versus each ORIGINAL fragment.
  // skipped_exhausted counts no-candidate jobs after a collection batch joins
  // successfully and passes cancellation, even if a later serial add fails.
  uint64_t publication_eligible{}, published_better{}, published_equal{}, published_worse{}, skipped_exhausted{};
  uint64_t initialize_ns{}, dispatch_ns{}, commit_ns{}, retirement_ns{};
  uint64_t final_snapshot_ns{}, final_validation_ns{};
  // Each persistent budget is visited once. Sums of independent high-water
  // marks are conservative envelopes, not simultaneous observations or RSS.
  uint64_t owned_live_bytes{}, owned_peak_upper_bound_bytes{}, scratch_peak_upper_bound_bytes{};
  uint64_t allocation_count{}, tracked_copy_bytes{}, aggregate_admission_bytes{};
  uint64_t retained_virtual_bytes{}, retained_index_bytes{};
  uint64_t acquired_planned_bytes{}, acquired_reserved_bytes{}, acquired_metadata_bytes{};
  uint64_t acquired_index_bytes{}, acquired_working_index_bytes{}, acquired_virtual_bytes{};
  uint64_t virtual_peak_upper_bound_bytes{}, runtime_virtual_bytes{};
  anchored_budget_observation merge_budget{};
};

struct anchored_session_impl;
// Bounded synchronous frozen-source controller. Owns one atlas and merger and
// four fresh graph phases per reusable slot; no source generation ever evolves.
// Every publication is source[anchor := publication], independently of prior
// jobs. Collection never changes selected/improved optimizer observations.
class anchored_session {
  memory_budget* memory_{};
  anchored_session_impl* impl_{};
 public:
  anchored_session() noexcept = default;
  ~anchored_session();
  anchored_session(const anchored_session&) = delete;
  anchored_session& operator=(const anchored_session&) = delete;
  bool initialize(const graph&, const anchored_session_options&, error&) noexcept;
  // Null specs select the keyed random stream. Otherwise exactly width inputs
  // borrow prescribed pairs only through this synchronous call. IDs are always
  // job_start + wave*width + slot, seeds scored_spr_seed(seed, ID).
  // Invalid specs do not retire prior live views. A valid NEXT invocation
  // invalidates last_wave graph views, after callers finish proof consumers.
  bool run_wave(error&, const anchored_session_candidate* = nullptr, size_t count = 0) noexcept;
  const graph* source() const noexcept;
  const anchored_source* atlas() const noexcept;
  // Complete immutable owned schedule, bound to one source generation and
  // merge owner before any dispatch: width repeated or width*waves wave-major.
  const anchor_handle* anchors(size_t& count) const noexcept;
  const anchored_job* last_wave(size_t& count) const noexcept;
  const anchored_session_wave_record* wave_journal(size_t& count) const noexcept;
  const anchored_session_job_record* job_journal(size_t& count) const noexcept;
  const scored_spr_proposal* proposals(size_t& count) const noexcept;
  anchored_session_metrics metrics() const noexcept;
  // Phase0 fragment,1 normalization,2 snapshot/work,3 candidate output.
  anchored_budget_observation graph_budget(size_t slot, unsigned phase) const noexcept;
  const merge_metrics& merge_observations() const noexcept;
  // Borrowed read-only canonical records and exact occurrence multiplicities.
  // This view is lifetime-bound to the session; failed publication may leave
  // a poisoned, partially updated owner, as identified by the journals.
  const merge_dag* merge_owner() const noexcept;
  bool terminal() const noexcept;
  // All waves successful; fresh destination and distinct fresh budget. Its
  // LIMIT is admitted against retained CURRENT. The result is independently
  // owned and excluded from session metrics; callers account it once.
  bool snapshot_merged(graph&, const load_options&, error&) const noexcept;
  // Failed/cancelled batches publish none of their wave. Serial publication
  // checks cancellation once, then is noninterruptible. Partial add failures
  // retain accurate committed flags and poison this session: earlier additions
  // cannot be rolled back and no final snapshot/retry is promised.
};

}  // namespace ogi_phylo
