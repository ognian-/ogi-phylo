#pragma once

#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/sampling_export.hpp>
#include <ogi_phylo/sampling_spr.hpp>

namespace ogi_phylo {

struct sampling_session_options {
  // Source and its budget outlive this owner. graphs.memory is null or equal
  // to batch.memory; each output gets a separate persistent private budget.
  load_options graphs{};
  sampling_batch_options batch{};
  uint64_t waves{4}, width{4}, start{}, seed{1979};
  uint64_t job_bytes{uint64_t{128} << 20};
  sampling_output_mode mode{sampling_output_mode::owned};
  bool consume{};
  // 1 keeps caller-serial export. >1 must equal the prepared batch workers;
  // export_wave then uses that SAME runtime before the next wave may retire.
  uint32_t export_workers{1};
  // Require one joined typed SPR phase before each sampled wave retires.
  bool spr_enabled{};
};
struct sampling_budget_observation {
  uint64_t limit{}, current{}, peak{}, scratch_peak{}, allocations{}, copies{};
};
struct sampling_graph_observation {
  uint64_t nodes{}, edges{}, mutations{}, alleles{};
  uint64_t planned_bytes{}, reserved_bytes{}, metadata_bytes{}, index_bytes{}, virtual_bytes{};
};
struct sampling_error_record { errc code{errc::none}; uint64_t offset{}; };
// Pointer-free history survives output retirement. Budget observations are
// CUMULATIVE stable-slot values, not summable per-job storage. Deltas describe
// this kernel use only; caller export work can subsequently change the budget.
struct sampling_session_job_record {
  uint64_t wave{}, slot{}, id{};
  sampling_job_status status{sampling_job_status::pending};
  sampling_error_record problem{};
  sampling_metrics sampling{};
  sampling_validation_metrics validation{};
  sampling_graph_observation output{};
  sampling_budget_observation budget{};
  uint64_t allocation_delta{}, copy_delta{};
  sampling_output_mode mode{sampling_output_mode::owned};
  sampling_graph_observation view{};
  sampling_consumer_metrics consumer{};
  sampling_metrics materialization{};
  sampling_validation_metrics projection_validation{};
  sampling_stage_metrics view_stage{}, materialization_stage{};
};
struct sampling_session_wave_record {
  uint64_t wave{}, job_begin{}, job_count{};
  bool completed{};
  sampling_error_record problem{};
  sampling_batch_metrics batch{};
  uint64_t retirement_ns{}, dispatch_ns{}, total_ns{};
  uint64_t aggregate_admission_bytes{}, owned_live_bytes{}, retained_virtual_bytes{};
};
struct sampling_session_metrics {
  uint64_t attempted_waves{}, completed_waves{}, evaluated_jobs{}, succeeded{}, failed{}, cancelled{};
  uint64_t source_preparations{}, executor_preparations{};
  uint64_t initialize_ns{}, source_prepare_ns{}, executor_prepare_ns{}, dispatch_ns{}, retirement_ns{};
  // Each distinct source/controller/setup/private budget is visited ONCE.
  // Sums of independent peaks are envelopes, not simultaneous high-water/RSS.
  uint64_t owned_live_bytes{}, owned_peak_upper_bound_bytes{}, scratch_peak_upper_bound_bytes{};
  uint64_t allocation_count{}, tracked_copy_bytes{}, aggregate_admission_bytes{};
  // Geometry is SAMPLING source/output/runtime, not caller-owned SPR outputs
  // or already destroyed SPR working owners. Their geometry is separate in
  // typed SPR records; their budget charges DO enter the unique private budget
  // live/peak/counters above. Acquired sampling geometry
  // includes all retired outputs but source and runtime exactly ONCE. General
  // controller records/setup scratch are budgeted storage, not graph arenas.
  uint64_t retained_virtual_bytes{}, retained_index_bytes{};
  uint64_t acquired_planned_bytes{}, acquired_reserved_bytes{}, acquired_metadata_bytes{};
  uint64_t acquired_index_bytes{}, acquired_virtual_bytes{}, virtual_peak_upper_bound_bytes{};
  uint64_t runtime_virtual_bytes{};
  sampling_budget_observation preparation_budget{};
  // Geometry/control and preparation timing for ONE persistent executor.
  sampling_batch_metrics executor{};
};

struct sampling_session_impl;
// Finite frozen-source sampling controller: prepare source and worker executor
// once, reuse width stable graph/view objects and private budgets, retain a
// bounded full journal.
// No graph/budget moves. This is local-choice sampling, not uniform full trees.
class sampling_session {
  memory_budget* memory_{};
  sampling_session_impl* impl_{};
 public:
  sampling_session() noexcept = default;
  ~sampling_session();
  sampling_session(const sampling_session&) = delete;
  sampling_session& operator=(const sampling_session&) = delete;
  bool initialize(const graph&, const sampling_session_options&, error&) noexcept;
  // IDs are start+wave*width+slot, with the UNCHANGED sampler seed/id stream.
  // A valid NEXT call invalidates prior last_wave graphs AND source views:
  // finish proof,
  // export and every other consumer first. Invalid state calls preserve views.
  // Every accepted job is joined/reclaimed before return, including failure.
  bool run_wave(error&) noexcept;
  // Explicit per-wave native/map phase; caller records need exactly width
  // stable elements and are filled only after valid state/span preflight.
  // Invalid calls preserve current owners and allow a later correct call.
  // Accepted failure is terminal; successful export is allowed only once per
  // wave, including the last sampled wave when terminal() is already true.
  // Prefix is borrowed only until return. Pair writes are synchronous kernels:
  // cancellation stops admission/starting pairs, not a running pair/syscall.
  bool export_wave(const char* prefix, sampling_export_job*, size_t count,
                   sampling_export_batch_metrics&, error&) noexcept;
  // Caller provides fresh snapshots and bounded transcripts under each sample
  // slot's private quota. Invalid preflight preserves records/current samples;
  // accepted failure is terminal. Destroy all caller snapshots before the next
  // run_wave. Only scalar metrics/transcripts survive sample retirement.
  bool spr_wave(const sampling_spr_options&, sampling_spr_job*, size_t count,
                sampling_spr_batch_metrics&, error&) noexcept;
  const graph* source() const noexcept;
  const sampling_job* last_wave(size_t& count) const noexcept;
  const sampling_session_wave_record* wave_journal(size_t& count) const noexcept;
  const sampling_session_job_record* job_journal(size_t& count) const noexcept;
  sampling_session_metrics metrics() const noexcept;
  // One private quota per slot: in bridge mode it covers BOTH owning pools.
  sampling_budget_observation graph_budget(size_t slot) const noexcept;
  bool terminal() const noexcept;
  // Any failed/cancelled wave is terminal, with accurate independent sibling
  // outcomes and partial outputs retained for consume/destroy only. No retry
  // and no rollback. Destruction stops the executor before reclaiming owners.
};

}  // namespace ogi_phylo
