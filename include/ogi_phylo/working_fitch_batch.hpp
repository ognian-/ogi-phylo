#pragma once

#include <ogi_phylo/working_fitch.hpp>
#include <ogi_phylo/compact_snapshot.hpp>
#include <ogi_phylo/spr_merge.hpp>

namespace ogi_phylo {

enum class working_fitch_mode { direct, snapshot, compact_snapshot };
// A caller-owned read-only query on a retained private working topology. The
// direct path needs neither graph. Both snapshot controls put projection in the
// working budget and output/DP in the distinct scoring budget, as required by
// the existing tree_fitch API. Every owner survives the complete scope join.
struct working_fitch_job {
  uint64_t id{};
  const working_tree* input{};
  memory_budget* memory{};
  load_options options{};
  fitch_options algorithm{};
  working_fitch_mode mode{working_fitch_mode::direct};
  // Explicit direct-score leaf projection; snapshot controls require point.
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::point};
  graph* projection{};
  graph* output{};
  sampling_job_status status{sampling_job_status::pending};
  error problem{};
  working_fitch_metrics direct{};
  compact_snapshot_metrics compact{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  sampling_fitch_generation_metrics parallel_generation{};
  sampling_fitch_verification_metrics parallel_verification{}; // ONE actual opt-in query; default zero.
  uint64_t score{}, ua_score{};
  uint64_t snapshot_ns{}, verification_ns{}, initialize_ns{}, score_ns{}, total_ns{};
  uint64_t allocation_delta{}, copy_delta{};
};
// No runtime creation, source writes, hidden graph control, or interruption
// inside a synchronous scoring kernel. Failed controls are destroy-only.
bool run_working_fitch(working_fitch_job&) noexcept;

}  // namespace ogi_phylo
