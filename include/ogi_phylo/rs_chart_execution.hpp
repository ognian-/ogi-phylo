#pragma once
#include <ogi_phylo/base.hpp>

namespace ogi_phylo {
class sampling_executor;
struct rs_chart_execution_limits {
  uint32_t max_lanes{4};
  uint64_t max_scratch_bytes{uint64_t{128}<<20};
};
// Per synchronous call, never durable search authority. workers_used is the
// prepared executor concurrency ceiling used, not measured CPU overlap.
// runtime_control_bytes includes all executor ownership and stack backing;
// runtime_stack_bytes is its included subset, not an additional charge.
struct rs_chart_execution_metrics {
  uint64_t workers_requested{},workers_used{},lanes_peak{};
  uint64_t parallel_tiles{},serial_tiles{},serial_tail_tiles{};
  uint64_t submitted{},succeeded{},failed{},peak_active_jobs{};
  uint64_t planning_work{},kernel_work{},reduction_work{};
  uint64_t scratch_peak_bytes{},runtime_control_bytes{},runtime_stack_bytes{};
  uint64_t joins{},drains{},total_ns{};
  bool attempted{},prepared{},completed{},cancelled{},serial_fallback{},joined{},drained{};
};
} // namespace ogi_phylo
