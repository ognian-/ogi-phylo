#pragma once

#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>

namespace ogi_phylo {

struct map_save_metrics {
  uint64_t encoded_bytes{}, bytes_written{}, write_calls{}, buffer_bytes{}, scratch_charge_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{}, total_ns{};
};
struct sample_export_metrics {
  native_save_metrics native{};
  map_save_metrics map{};
  uint64_t total_ns{};
  bool native_complete{}, map_complete{};
};

// Exclusive C23 native + OGISMAP1 paths, without rollback/fsync/atomic rename.
// The verified sample and its immutable source remain alive through the call.
// Path/writer scratch uses its already admitted private job budget. Failure
// preserves actual written-byte counts and may leave new partial files.
bool save_sample_pair(const sampling_job&, uint64_t seed, const char* prefix,
                      error&, sample_export_metrics&) noexcept;
bool save_provenance_map(const sampling_job&, uint64_t seed, const char* path,
                         bool direct, map_save_metrics&, error&) noexcept;

// Caller-owned stable width-bounded records. sample pointers borrow last_wave
// until its next successful retirement; scalar outcomes remain usable later.
// Sampling kernel outcomes are never overwritten by export outcomes.
struct sampling_export_job {
  const sampling_job* sample{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  sample_export_metrics metrics{};
  uint64_t allocation_delta{}, copy_delta{};
};
struct sampling_export_batch_metrics {
  uint32_t workers_requested{}, workers_used{};
  uint64_t submitted{}, succeeded{}, failed{}, cancelled{};
  uint64_t aggregate_reserved_bytes{}, total_ns{};
  // All preflight passed and a one-shot scope was prepared. Can be true with
  // zero submitted jobs if cancellation stopped admission immediately.
  bool started{};
};

}  // namespace ogi_phylo
