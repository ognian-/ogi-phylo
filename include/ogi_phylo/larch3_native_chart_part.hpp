#pragma once
#include <ogi_phylo/native_chart_part.hpp>
#include <ogi_phylo/larch3_native_chart_session.hpp>

namespace ogi_phylo::larch3 {
struct resident_native_chart_part_plan_report {
  native_chart_part_selection_limits policy{};
  native_chart_part_selection_report plan{};
  native_dag_chart_budget query{};
  uint32_t source_slot{__UINT32_MAX__};uint64_t source_generation{};
  uint64_t reserved_bytes{},total_ns{};bool attempted{};
};
// PUBLISHED transfers an independently owned complete ordinary graph. The
// source can retire immediately. Source ROOT is a runtime ID in the reported
// generation; LOCAL_ROOT is an output runtime ID below its fresh reference UA.
// The fixed report contains no retained source views or map-array borrows.
struct resident_native_chart_part_extraction_report {
  native_chart_part_extraction_limits policy{};
  native_chart_part_extraction_report extraction{};
  native_dag_chart_budget query{},output{};
  uint32_t source_slot{__UINT32_MAX__},output_slot{__UINT32_MAX__};
  uint64_t source_generation{},output_generation{},local_root{__UINT64_MAX__};
  uint64_t reserved_bytes{},total_ns{};bool attempted{},published{};
};
// A copied observation of the SAME retained chart source/observation graph.
// Summary completion is separate from chart completion. No numerical chart
// work, bound transfer to an exterior or future frontier prediction occurs.
struct resident_native_chart_part_summary_report {
  native_chart_frontier_summary_limits policy{};
  native_dag_chart_policy chart_policy{};
  native_chart_frontier_summary summary{};
  native_dag_chart_budget controller{},scratch{};
  uint32_t part_slot{__UINT32_MAX__};uint64_t part_generation{},session_generation{};
  uint64_t reserved_bytes{},total_ns{};bool attempted{};
};
} // namespace ogi_phylo::larch3
