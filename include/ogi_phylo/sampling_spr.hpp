#pragma once

#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/spr.hpp>

namespace ogi_phylo {

struct sampling_spr_options {
  uint64_t moves{4}, seed{2718}, attempts{1000};
};
// A typed, bounded consumer of an already joined, verified sample. The sample,
// its frozen source and private budget outlive this call. snapshot is a fresh
// caller-owned graph; its allocations share the sample's PRIVATE quota, which
// must outlive that snapshot (a session's private budget dies with the session).
// Move records are preallocated caller storage, not a worker allocation.
struct sampling_spr_job {
  const sampling_job* sample{};
  graph* snapshot{};
  spr_result* moves{};
  size_t move_capacity{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  spr_metrics spr{};
  sampling_consumer_metrics consumer{};
  uint64_t initial_rng_state{}, final_rng_state{}, completed_moves{};
  uint64_t initialize_ns{}, moves_ns{}, validation_ns{}, snapshot_ns{};
  uint64_t verification_ns{}, consumer_ns{}, total_ns{};
  uint64_t allocation_delta{}, copy_delta{};
};
struct sampling_spr_batch_metrics {
  uint32_t workers_requested{}, workers_used{};
  uint64_t submitted{}, succeeded{}, failed{}, cancelled{};
  uint64_t aggregate_reserved_bytes{}, total_ns{};
  bool started{};
};

// Serial synchronous kernel; no hidden materialization or worker runtime.
// Initializes a private working topology directly from either the owned sample
// or its source-backed view, runs a bounded keyed random SPR sequence, then
// validates, independently snapshots, verifies and fully consumes the result.
// The working owner is destroyed before return, including failure, and total
// time/allocation/copy deltas include that destruction. Successful snapshots
// own all payload/genomes and may outlive the sample/view/source PROVIDED their
// private budget remains alive. Session callers destroy snapshots before the
// session itself, not merely before its next wave. Partial failed
// snapshots are destroy-only. Accepted synchronous work is not interrupted.
bool run_sample_spr(const sampling_spr_options&, sampling_spr_job&) noexcept;

}  // namespace ogi_phylo
