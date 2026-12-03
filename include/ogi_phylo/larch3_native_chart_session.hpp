#pragma once

#include <ogi_phylo/larch3_native_dag_chart.hpp>
#include <ogi_phylo/dag_fitch_chart_extension.hpp>
#include <ogi_phylo/native_grammar_outside.hpp>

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
// Bounds refer to the current checked SOURCE topology family, including reference UA.
// Additive extension changes the Source binding only after Native adoption;
// pending repair grants no stale old-generation lower bound/optimum.
// Native incumbents have no independently checked TREE authority. Historical
// checked UB need not attain a later improved native incumbent; witness_current
// observes whether its independently owned published graph still exists.
struct resident_native_chart_session_report {
  native_chart_session_handle session{};
  resident_native_dag_chart_report operation{};
  dag_fitch_chart_extension_limits extension_policy{};
  uint32_t previous_source_slot{__UINT32_MAX__},proposed_source_slot{__UINT32_MAX__};
  uint64_t previous_source_generation{},proposed_source_generation{},extension_work_delta{};
  uint64_t quota{},events_delta{},combinations_delta{},bound_patterns_delta{};
  uint64_t family_lower_bound{},relaxed_lower_bound{},native_upper_bound{};
  uint64_t checked_upper_bound{},checked_ua{};
  uint32_t checked_output_slot{__UINT32_MAX__};uint64_t checked_output_generation{};
  uint32_t checked_source_slot{__UINT32_MAX__};uint64_t checked_source_generation{};
  bool active{},begun{},advanced{},ended{},finish_attempted{},finish_admitted{};
  bool checkpoint_attempted{},checkpoint_admitted{};
  bool extension_attempted{},extended{};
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
// One current physical child-clade port. THROUGH_TOTAL, when available,
// is an attained bound in the through-port family. Exact requires both
// the coherent outside frontier and all eligible inside rows to close.
struct resident_native_chart_port_report {
  native_grammar_port port{};
  native_grammar_outside_stop stop{native_grammar_outside_stop::none};
  uint32_t source_slot{__UINT32_MAX__};
  uint64_t source_generation{},session_generation{};
  uint64_t first_child{__UINT64_MAX__},first_edge{__UINT64_MAX__},alternatives{};
  uint64_t work_limit{},work{},inside_rows{},through_total{},total_ns{},reserved_bytes{};
  native_grammar_outside_report outside{};
  native_dag_chart_budget owner{},scratch{};
  bool through_available{},outside_complete{},inside_complete{},exact{};
};
} // namespace ogi_phylo::larch3
