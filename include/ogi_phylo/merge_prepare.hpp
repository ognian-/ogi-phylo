#pragma once

#include <ogi_phylo/merge.hpp>
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo {

struct merge_preparation_report {
  bool attempted{}, prepared{}, cancelled{};
  uint64_t source_nodes{}, source_edges{}, alternative_scanned_edges{}, alternative_checks{};
  merge_add_projection_work projection_work{}, alternative_work{};
  // payload_bytes is the retained node-handle buffer capacity only. Projected
  // genome backing/index/metadata and scratch are in the whole budget below.
  uint64_t projection_ns{}, alternative_ns{}, total_ns{}, payload_bytes{};
  // Whole owning-budget observations, not a separate artifact charge/peak.
  uint64_t budget_current_bytes{}, budget_peak_bytes{};
  errc problem{errc::none}; uint64_t problem_offset{};
};
struct merge_prepared_add_report {
  bool attempted{}, added{};
  uint64_t source_nodes{}, source_edges{}, transfer_roots{}, transfer_map_bytes{};
  uint64_t transfer_ns{}, total_ns{};
  errc problem{errc::none}; uint64_t problem_offset{};
};

// Owns reconstructed genomes, NOT a canonicalized graph. The EXACT source and
// its store stay immutable through preparation, every import and enclosing join;
// its budget stays alive/accounted. Workers never write that source ledger,
// although a shared source/controller budget records the controller's own work.
// Physical nodes/edges/names keep their original order.
// One-shot: failed/partial preparation is destroy-only. Successful preparation
// may be imported repeatedly; imports never write this owner or source ledger.
class merge_preparation {
  friend class merge_dag;
  const graph* source_{};
  memory_budget* memory_{};
  bool attempted_{}, ready_{};
  storage_pool pool_{};
  genome_store genomes_{};
  buffer<genome_handle> nodes_{};
 public:
  merge_preparation() noexcept = default;
  merge_preparation(const merge_preparation&) = delete;
  merge_preparation& operator=(const merge_preparation&) = delete;
  merge_preparation(merge_preparation&&) = delete;
  merge_preparation& operator=(merge_preparation&&) = delete;
  bool initialize(const graph&, const load_options&, merge_preparation_report&,
                  error&, ogi::stop_token = {}) noexcept;
  bool usable() const noexcept { return ready_; }
  bool fresh() const noexcept { return !attempted_; }
  const graph* source() const noexcept { return ready_ ? source_ : nullptr; }
  memory_budget* memory() const noexcept { return memory_; }
};

enum class merge_preparation_status { pending, running, succeeded, failed, cancelled };
struct merge_preparation_job {
  uint64_t id{};
  const graph* source{};
  merge_preparation* output{};
  load_options options{};
  merge_preparation_status status{merge_preparation_status::pending};
  error problem{};
  merge_preparation_report report{};
};
struct merge_preparation_batch_metrics {
  uint32_t workers_requested{}, workers_used{};
  uint64_t submitted{}, succeeded{}, failed{}, cancelled{};
  uint64_t aggregate_reserved_bytes{}, total_ns{};
  bool started{};
};
namespace merge_preparation_detail {
// Preflight changes neither jobs/artifacts nor sources. Private preparation
// budgets differ from every source/controller/other private budget. Sources
// may repeat; each unique source CURRENT is admitted once with controller
// CURRENT and each preparation LIMIT. Accepted tasks all join/drain.
bool check_jobs(merge_preparation_job*, size_t, memory_budget* controller,
                uint64_t aggregate, uint64_t& admission, error&) noexcept;
}
} // namespace ogi_phylo
