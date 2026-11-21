#pragma once
#include <ogi_phylo/dag_fitch_chart.hpp>
#include <ogi/io/stdio_row.hpp>
#include <stdio.h>

namespace ogi_phylo::larch3::detail {
inline const char* chart_phase_name(dag_fitch_chart_phase phase) noexcept {
  switch(phase){
    case dag_fitch_chart_phase::unavailable:return "unavailable";case dag_fitch_chart_phase::seed:return "seed";
    case dag_fitch_chart_phase::seed_root:return "seed_root";case dag_fitch_chart_phase::relaxation:return "relaxation";
    case dag_fitch_chart_phase::frontier:return "frontier";case dag_fitch_chart_phase::root:return "root";
    case dag_fitch_chart_phase::complete:return "complete";case dag_fitch_chart_phase::stopped:return "stopped";
  }return "invalid";
}
inline bool chart_seed_field(ogi::io::stdio_row& row,const char* prefix,const char* name,uint64_t value) noexcept {
  char label[96];const int count=snprintf(label,sizeof(label),"%s%s",prefix,name);
  return count>=0&&size_t(count)<sizeof(label)&&row.u64(label,value);
}
// Append observations to a live row; the caller retains sole finish/flush ownership.
inline bool chart_seed_fields(ogi::io::stdio_row& row,const dag_fitch_chart_limits& requested,
    const dag_fitch_chart_metrics& m,const char* prefix="",bool consistent=true) noexcept {
  const bool available=m.attempted&&m.owner_current_bytes&&m.status!=dag_fitch_chart_status::unavailable&&
    m.status!=dag_fitch_chart_status::invalid&&m.status!=dag_fitch_chart_status::unsupported;
  const bool reference_fallback=available&&(m.profile_basis||m.objective==dag_fitch_chart_objective::fixed_exterior_graft);
  struct field {const char* name;uint64_t value;};
  const field fields[]{
    {"first_parse_seed_requested",requested.first_parse_seed},{"singleton_reuse_requested",requested.singleton_reuse},
    {"unit_reductions_requested",requested.unit_reductions},{"seed_controls_available",available},
    {"relaxation_requested",requested.relaxation},{"relaxation",m.relaxation},
    {"relaxed_lower_bound_available",consistent&&m.relaxation_complete&&!m.extension.pending},
    {"first_parse_seed",m.first_parse_seed},{"singleton_reuse",m.singleton_reuse},{"unit_reductions",m.unit_reductions},
    {"first_parse_seed_fallback",reference_fallback&&requested.first_parse_seed&&!m.first_parse_seed},
    {"singleton_reuse_fallback",reference_fallback&&requested.singleton_reuse&&!m.singleton_reuse},
    {"seed_plan_ready",m.seed_plan_ready},{"first_parse_value_available",consistent&&m.first_parse_value_available},
    {"first_parse_value",m.first_parse_value},{"seed_planned_nodes",m.seed_planned_nodes},
    {"seed_skipped_nodes",m.seed_skipped_nodes},{"seed_selection_work",m.seed_selection_work},
    {"deterministic_nodes",m.deterministic_nodes},{"deterministic_work",m.deterministic_work},
    {"singleton_frontiers",m.singleton_frontiers},{"binary_join_patterns",m.binary_join_patterns},
    {"unit_edge_reductions",m.unit_edge_reductions},
    {"extension_attempts",m.extension.attempts},{"extension_applied",m.extension.applied},{"extension_generation",m.extension.generation},
    {"extension_mapping_work",m.extension.mapping_work},{"extension_metadata_work",m.extension.metadata_work},
    {"extension_remap_work",m.extension.remap_work},{"extension_repair_work",m.extension.repair_work},
    {"extension_previous_nodes",m.extension.previous_nodes},{"extension_previous_edges",m.extension.previous_edges},
    {"extension_previous_value_available",consistent&&m.extension.previous_value_available},{"extension_previous_value",m.extension.previous_value},
    {"extension_affected_nodes",m.extension.affected_nodes},{"extension_reused_nodes",m.extension.reused_nodes},
    {"extension_folded_nodes",m.extension.folded_nodes},{"extension_repaired_nodes",m.extension.repaired_nodes},
    {"extension_unchanged_nodes",m.extension.unchanged_nodes},{"extension_new_rows",m.extension.new_rows},
    {"extension_cheaper_rows",m.extension.cheaper_rows},{"extension_evaluated_products",m.extension.evaluated_products},
    {"extension_skipped_products",m.extension.skipped_products},{"extension_adopted",m.extension.adopted},
    {"extension_pending",m.extension.pending},{"extension_observations_rebound",m.extension.observations_rebound},
    {"extension_relaxed_invalidated",m.extension.relaxed_invalidated}
  };
  for(const auto& f:fields)if(!chart_seed_field(row,prefix,f.name,f.value))return false;
  return true;
}
} // namespace ogi_phylo::larch3::detail
