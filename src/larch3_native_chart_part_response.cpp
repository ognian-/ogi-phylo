#include "larch3_native_chart_part_response.hpp"
#include <ogi_phylo/larch3_native_chart_part.hpp>
#include <ogi/io/stdio_row.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct field {const char* name;uint64_t value;};
bool fields(ogi::io::stdio_row& row,const field* values,size_t count) noexcept {
  for(size_t i=0;i<count;++i)if(!row.u64(values[i].name,values[i].value))return false;return row.finish();
}
const char* stop_name(native_chart_part_stop stop) noexcept {
  switch(stop){case native_chart_part_stop::none:return "none";case native_chart_part_stop::source_limit:return "source_limit";
    case native_chart_part_stop::part_limit:return "part_limit";case native_chart_part_stop::work_limit:return "work_limit";
    case native_chart_part_stop::memory_limit:return "memory_limit";case native_chart_part_stop::cancelled:return "cancelled";
    case native_chart_part_stop::invalid:return "invalid";case native_chart_part_stop::unsupported:return "unsupported";}
  return "invalid";
}
const char* chart_stop_name(dag_fitch_chart_stop stop) noexcept {
  switch(stop){case dag_fitch_chart_stop::none:return "none";case dag_fitch_chart_stop::work_limit:return "work_limit";
    case dag_fitch_chart_stop::combination_limit:return "combination_limit";case dag_fitch_chart_stop::state_limit:return "state_limit";
    case dag_fitch_chart_stop::pattern_limit:return "pattern_limit";case dag_fitch_chart_stop::memory_limit:return "memory_limit";
    case dag_fitch_chart_stop::cancelled:return "cancelled";case dag_fitch_chart_stop::invalid:return "invalid";
    case dag_fitch_chart_stop::unsupported:return "unsupported";}
  return "invalid";
}
}
bool write_native_chart_part_plan_response(FILE* output,const char* source,const resident_native_chart_part_plan_report& r,
    bool accepted,const error& problem) noexcept {
  const auto& p=r.plan;ogi::io::stdio_row row{output};
  if(!row.begin("chart_part_plan",source)||fprintf(output," stop=%s scope=source_stored_clades",stop_name(p.stop))<0)return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},{"request_attempted",r.attempted},
    {"source_slot",r.source_slot},{"source_generation",r.source_generation},{"attempted",p.attempted},
    {"source_validated",p.source_validated},{"completed",p.completed},{"truncated",p.truncated},{"cancelled",p.cancelled},
    {"source_nodes",p.source_nodes},{"source_edges",p.source_edges},{"source_leaves",p.source_leaves},
    {"eligible",p.eligible},{"selected",p.count},{"omitted",p.omitted},{"work",p.work},{"scratch_payload_bytes",p.scratch_payload_bytes},
    {"min_leaves",r.policy.min_leaves},{"max_leaves",r.policy.max_leaves},{"max_parts",r.policy.max_parts},
    {"max_source_nodes",r.policy.max_source_nodes},{"max_source_edges",r.policy.max_source_edges},
    {"max_work",r.policy.max_work},{"multiplicity_cap",r.policy.multiplicity_cap},
    {"query_limit_bytes",r.query.limit_bytes},{"query_current_bytes",r.query.current_bytes},{"query_peak_bytes",r.query.peak_bytes},
    {"query_entry_bytes",p.query_entry_bytes},{"query_exit_bytes",p.query_exit_bytes},
    {"source_validation_ns",p.source_validation_ns},{"selection_ns",p.selection_ns},{"native_ns",p.total_ns},
    {"operation_ns",r.total_ns},{"reserved_bytes",r.reserved_bytes},
    {"frontier_prediction_available",0},{"whole_peak_prediction_available",0},{"whole_context_gain_available",0},{"source_bound_available",0}
  };
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  if(!accepted||!p.completed)return true;
  if(p.count>native_chart_part_capacity)return false;
  for(size_t i=0;i<p.count;++i){const auto& part=p.selected[i];ogi::io::stdio_row choice{output};
    if(!choice.begin("chart_part_choice",source))return false;
    const field cells[]{{"ordinal",i},{"source_slot",r.source_slot},{"source_generation",r.source_generation},
      {"source_root",part.source_root},{"leaves",part.leaves},{"child_groups",part.child_groups},{"alternative_edges",part.alternative_edges},
      {"direct_combinations",part.direct_combinations.value},{"direct_combinations_capped",part.direct_combinations.capped},
      {"derivations",part.derivations.value},{"derivations_capped",part.derivations.capped}};
    if(!fields(choice,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  return true;
}
bool write_native_chart_part_extraction_response(FILE* output,const char* name,const resident_native_chart_part_extraction_report& r,
    bool accepted,const error& problem) noexcept {
  const auto& p=r.extraction;ogi::io::stdio_row row{output};
  if(!row.begin("chart_part_extract",name)||fprintf(output," stop=%s objective=local_reference_ua",stop_name(p.stop))<0)return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},{"request_attempted",r.attempted},
    {"attempted",p.attempted},{"published",r.published},{"source_slot",r.source_slot},{"source_generation",r.source_generation},
    {"source_root",p.source_root},{"output_slot",r.output_slot},{"output_generation",r.output_generation},{"local_root",r.local_root},
    {"source_nodes",p.source_nodes},{"source_edges",p.source_edges},{"source_validated",p.source_validated},
    {"selected_nodes",p.selected_nodes},{"selected_edges",p.selected_edges},{"selected_leaves",p.selected_leaves},
    {"output_nodes",p.output_nodes},{"output_edges",p.output_edges},{"root_genome_entries",p.root_genome_entries},
    {"closure_complete",p.closure_complete},{"emitted",p.emitted},{"validated",p.validated},{"completed",p.completed},{"cancelled",p.cancelled},
    {"maps_ready",p.maps_ready},{"node_map_entries",p.node_map_entries},{"edge_map_entries",p.edge_map_entries},
    {"work",p.work},{"closure_work",p.closure_work},{"emission_work",p.emission_work},{"map_work",p.map_work},{"copy_bytes",p.copy_bytes},
    {"scratch_payload_bytes",p.scratch_payload_bytes},{"query_entry_bytes",p.query_entry_bytes},{"query_exit_bytes",p.query_exit_bytes},
    {"max_source_nodes",r.policy.max_source_nodes},{"max_source_edges",r.policy.max_source_edges},
    {"max_part_nodes",r.policy.max_part_nodes},{"max_part_edges",r.policy.max_part_edges},{"max_part_leaves",r.policy.max_part_leaves},{"max_work",r.policy.max_work},
    {"query_limit_bytes",r.query.limit_bytes},{"query_current_bytes",r.query.current_bytes},{"query_peak_bytes",r.query.peak_bytes},
    {"output_limit_bytes",r.output.limit_bytes},{"output_current_bytes",r.output.current_bytes},{"output_peak_bytes",r.output.peak_bytes},
    {"source_validation_ns",p.source_validation_ns},{"part_validation_ns",p.part_validation_ns},{"finalization_ns",p.finalization_ns},
    {"native_ns",p.total_ns},{"operation_ns",r.total_ns},{"reserved_bytes",r.reserved_bytes},
    {"whole_context_gain_available",p.whole_context_gain_available},{"source_bound_available",p.source_bound_available}
  };
  return fields(row,values,sizeof(values)/sizeof(*values));
}
bool write_native_chart_part_summary_response(FILE* output,const char* name,const char* session,
    const resident_native_chart_part_summary_report& r,bool accepted,const error& problem) noexcept {
  const auto& p=r.summary;const auto& c=p.chart;ogi::io::stdio_row row{output};
  if(!row.begin("chart_part_summary",name)||fprintf(output," session=%s stop=%s chart_stop=%s objective=local_reference_ua widths=observed_current_frontiers",
      session,stop_name(p.stop),chart_stop_name(c.stop))<0)return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},{"request_attempted",r.attempted},
    {"part_slot",r.part_slot},{"part_generation",r.part_generation},{"session_generation",r.session_generation},
    {"attempted",p.attempted},{"summary_completed",p.completed},{"cancelled",p.cancelled},
    {"nodes",p.nodes},{"nonua_nodes",p.nonua_nodes},{"started_nodes",p.started_nodes},{"complete_nodes",p.complete_nodes},
    {"unstarted_nodes",p.unstarted_nodes},{"started_zero_width_nodes",p.started_zero_width_nodes},
    {"frontier_rows",p.frontier_rows},{"max_frontier_rows",p.max_frontier_rows},{"heavy_count",p.heavy_count},
    {"all_nonua_frontiers_complete",p.all_nonua_frontiers_complete},{"summary_work",p.work},{"max_summary_nodes",r.policy.max_nodes},{"max_summary_work",r.policy.max_work},
    {"chart_initialized",c.initialized},{"chart_completed",c.completed},{"chart_optimal",c.optimal},{"chart_cancelled",c.cancelled},
    {"chart_status",uint64_t(c.status)},{"chart_phase",uint64_t(c.phase)},{"chart_terminal",c.terminal},{"chart_paused",c.paused},{"chart_quota_reached",c.quota_reached},
    {"chart_patterns",c.patterns},{"chart_work",c.work},{"chart_preparation_work",c.preparation_work},{"chart_seed_work",c.seed_work},
    {"chart_bound_work",c.bound_work},{"chart_frontier_work",c.frontier_work},{"chart_search_work",c.search_work},{"chart_materialization_work",c.materialization_work},
    {"chart_events",c.events},{"chart_combinations",c.combinations},{"chart_states",c.states},{"chart_deduplicated",c.deduplicated},
    {"chart_seeded_nodes",c.seeded_nodes},{"chart_completed_nodes",c.completed_nodes},{"chart_bound_patterns_completed",c.bound_patterns_completed},
    {"chart_max_work",r.chart_policy.limits.max_work},{"chart_max_combinations",r.chart_policy.limits.max_combinations},
    {"chart_max_states",r.chart_policy.limits.max_states},{"chart_max_patterns",r.chart_policy.limits.max_patterns},
    {"chart_max_nodes",r.chart_policy.limits.max_nodes},{"chart_max_edges",r.chart_policy.limits.max_edges},
    {"chart_profile_bytes",c.profile_bytes},{"chart_backpointer_bytes",c.backpointer_bytes},
    {"chart_owner_current_bytes",c.owner_current_bytes},{"chart_owner_peak_bytes",c.owner_peak_bytes},{"chart_copy_bytes",c.copy_bytes},
    {"local_chart_lower_bound_available",c.lower_bound_available},{"local_chart_lower_bound",c.lower_bound},
    {"local_native_upper_bound_available",c.witness_available},{"local_native_upper_bound",c.best_score},
    {"local_chart_optimum_available",c.completed&&c.optimal},
    {"controller_limit_bytes",r.controller.limit_bytes},{"controller_current_bytes",r.controller.current_bytes},{"controller_peak_bytes",r.controller.peak_bytes},
    {"scratch_limit_bytes",r.scratch.limit_bytes},{"scratch_current_bytes",r.scratch.current_bytes},{"scratch_peak_bytes",r.scratch.peak_bytes},
    {"reserved_bytes",r.reserved_bytes},{"native_ns",p.total_ns},{"operation_ns",r.total_ns},
    {"whole_context_gain_available",p.whole_context_gain_available},{"source_bound_available",p.source_bound_available},
    {"future_frontier_prediction_available",p.future_frontier_prediction_available},{"whole_peak_prediction_available",p.whole_peak_prediction_available}
  };
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  if(!accepted||!p.completed)return true;
  if(p.heavy_count>native_chart_part_capacity)return false;
  for(size_t i=0;i<64;++i)if(p.frontier_histogram[i]){ogi::io::stdio_row histogram{output};
    if(!histogram.begin("chart_part_frontier_histogram",name))return false;
    const field cells[]{{"log2_bucket",i},{"nonua_nodes",p.frontier_histogram[i]}};
    if(!fields(histogram,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  for(size_t i=0;i<p.heavy_count;++i){const auto& h=p.heavy[i];ogi::io::stdio_row heavy{output};
    if(!heavy.begin("chart_part_frontier_heavy",name))return false;
    const field cells[]{{"ordinal",i},{"local_node",h.local_node},{"frontier_rows",h.rows},{"frontier_complete",h.complete}};
    if(!fields(heavy,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  return true;
}
} // namespace ogi_phylo::larch3
