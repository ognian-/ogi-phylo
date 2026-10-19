#pragma once

#include <ogi_phylo/sampling_spr.hpp>

namespace ogi_phylo {

enum class spr_merge_mode { direct, snapshot };
struct spr_merge_options {
  sampling_spr_options spr{};
  spr_merge_mode mode{spr_merge_mode::direct};
  // Additional stable slots for later retained trials, including rejections.
  // Initialization reserves max(this hint, initial permanent move count).
  spr_capacity_plan capacity{};
};
// Typed preparation of a private SPR variant. All pointees are caller-owned
// stable records and survive dispatch/join. Working topology and the optional
// snapshot share the sample's exclusive private budget. The frozen source
// survives preparation AND subsequent serial merge ingestion. Destroy working
// and projection before that private budget (and source) is retired.
struct spr_merge_job {
  const sampling_job* sample{};
  working_tree* working{};
  graph* projection{};
  spr_result* moves{};
  size_t move_capacity{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  spr_metrics spr{};
  uint64_t initial_rng_state{}, final_rng_state{}, completed_moves{};
  uint64_t initialize_ns{}, moves_ns{}, validation_ns{}, snapshot_ns{}, verification_ns{}, total_ns{};
  uint64_t allocation_delta{}, copy_delta{};
};
// Synchronous kernel, no hidden runtime. Source-view samples only. Direct mode
// retains a validated mutable working owner with NO graph materialization;
// snapshot mode additionally constructs/verifies an independent graph control.
// Neither path consumes intermediate variants: the workload consumes the ONE
// common final MergeDAG snapshot after deterministic serial additions. Accepted
// synchronous kernels are not interrupted. Failed owners are destroy-only.
bool run_prepare_spr_merge(const spr_merge_options&, spr_merge_job&) noexcept;

}  // namespace ogi_phylo
