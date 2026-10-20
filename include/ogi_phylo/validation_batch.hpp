#pragma once

#include <ogi_phylo/graph.hpp>
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo {

inline constexpr size_t validation_batch_max_jobs = 4;

enum class validation_job_status { pending, running, succeeded, failed, cancelled };
struct validation_budget_metrics {
  uint64_t limit_bytes{}, current_bytes{}, peak_bytes{}, scratch_peak_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{};
};
struct validation_job {
  const graph* source{};
  // Retain the caller's exact root boundary and collision policy. memory is a
  // distinct, initially empty PRIVATE budget, never the source's budget.
  load_options options{};
  validation_metrics validation{};
  validation_budget_metrics scratch{};
  error problem{};
  validation_job_status status{validation_job_status::pending};
  uint64_t validation_ns{};
};
struct validation_batch_options {
  // Dedicated runtime controller; distinct from ALL source/private budgets.
  memory_budget* memory{};
  uint32_t workers{1};
  uint64_t aggregate_owned_bytes{uint64_t{4} << 30};
  uint64_t worker_stack_bytes{uint64_t{256} << 10};
  uint64_t maximum_frame_bytes{4096};
  ogi::stop_token cancellation{};
};
struct validation_batch_metrics {
  uint32_t workers_requested{}, workers_used{};
  uint64_t submitted{}, succeeded{}, failed{}, cancelled{};
  // Overlapping synchronous job-body lifetimes, NOT CPU concurrency or
  // parallelism within validate_semantics. No minimum overlap is promised.
  uint64_t peak_active_job_lifetimes{};
  // Both queue fields are BYTES. Control charges include aligned roots,
  // allocation headers, worker stacks, frames and scope storage.
  uint64_t queue_capacity{}, queue_bytes{}, stack_bytes{}, frame_bytes{}, scope_bytes{}, control_bytes{};
  // Unique source/controller CURRENT + each private LIMIT + exact control.
  uint64_t aggregate_reserved_bytes{}, owned_live_bytes{};
  // Conservative sums of independent budget histories, not simultaneous RSS.
  uint64_t owned_peak_upper_bound_bytes{}, scratch_peak_upper_bound_bytes{};
  uint64_t allocation_count{}, tracked_copy_bytes{};
  // Unique graph backing plus acquired runtime backing, even after release.
  uint64_t planned_bytes{}, reserved_bytes{}, metadata_bytes{}, index_bytes{}, virtual_bytes{};
  uint64_t prepare_ns{}, batch_ns{};
};

// Count and requested workers are 1..4; effective workers=min(workers,count).
// Sources may repeat, but all source objects/storage are frozen through join.
// Private budgets are mutually distinct, empty, and distinct from controller
// and ALL source budgets. Caller records/budgets outlive the full call.
//
// Invalid plans are rejected before allocation. A pre-requested stop cancels
// all jobs without allocating/entering a validator. Later cancellation only
// prevents entry: a started synchronous validator preserves its real result.
// All jobs are joined and runtime/scratch is released before return. Completed
// sibling reports survive failure; outer error is the first FAILED input slot,
// otherwise the first cancelled slot. There is no rollback or dense fallback.
//
// scratch and batch budget observations are COPIED LIFETIME histories: an empty
// reused budget can have old peak/allocation/copy values. Fresh descriptors give
// request-only histories. Total private peak need not equal scratch-tagged peak.
bool validation_batch(validation_job*, size_t count, const validation_batch_options&,
                      validation_batch_metrics&, error&) noexcept;

}  // namespace ogi_phylo
