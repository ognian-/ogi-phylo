#pragma once

#include <ogi_phylo/larch3_native_dag_chart.hpp>

namespace ogi_phylo::larch3 {
class workspace;
struct native_chart_session_handle {uint64_t generation{};const workspace* owner{};};
inline constexpr uint64_t native_chart_page_profiles=16,native_chart_page_patterns=64;
struct native_chart_profile_page {
  dag_fitch_chart_frontier_row profile{};
  dag_fitch_chart_profile_cell cells[native_chart_page_patterns]{};
  uint64_t cell_count{};
};
struct native_chart_frontier_page {
  // Oversized capacities reject. The workspace adapts at/past-end starts to
  // empty copies; this is broader than the core's exact-end-only empty slice.
  dag_fitch_chart_node_metrics node{};
  uint64_t row_start{},row_count{},pattern_start{},pattern_count{},next_row{};
  native_chart_profile_page profiles[native_chart_page_profiles]{};
};
// Bounds refer to the unchanged SOURCE topology family, including reference UA.
// Native incumbents have no independently checked TREE authority. Historical
// checked UB need not attain a later improved native incumbent; witness_current
// observes whether its independently owned published graph still exists.
struct resident_native_chart_session_report {
  native_chart_session_handle session{};
  resident_native_dag_chart_report operation{};
  uint64_t quota{},events_delta{},combinations_delta{},bound_patterns_delta{};
  uint64_t family_lower_bound{},relaxed_lower_bound{},native_upper_bound{};
  uint64_t checked_upper_bound{},checked_ua{};
  uint32_t checked_output_slot{__UINT32_MAX__};uint64_t checked_output_generation{};
  bool active{},begun{},advanced{},ended{},finish_attempted{},finish_admitted{};
  bool family_lower_bound_available{},native_upper_bound_available{};
  bool checked_upper_bound_available{},checked_witness_current{};
};
struct workspace_native_chart_row {
  char name[64]{};native_chart_session_handle handle{};
  uint32_t source_slot{__UINT32_MAX__};uint64_t source_generation{};
  dag_fitch_chart_metrics chart{};
  native_dag_chart_budget controller{},scratch{};
  bool finish_attempted{};
};
} // namespace ogi_phylo::larch3
