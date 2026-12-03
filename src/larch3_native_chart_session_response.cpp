#include "larch3_native_chart_session_response.hpp"
#include "larch3_chart_seed_response.hpp"
#include <ogi_phylo/larch3_native_chart_session.hpp>
#include <ogi/io/stdio_row.hpp>

namespace ogi_phylo::larch3 {
namespace {
const char* phase_name(dag_fitch_chart_phase phase) noexcept {
  switch(phase){
    case dag_fitch_chart_phase::unavailable:return "unavailable";case dag_fitch_chart_phase::seed:return "seed";
    case dag_fitch_chart_phase::seed_root:return "seed_root";case dag_fitch_chart_phase::relaxation:return "relaxation";
    case dag_fitch_chart_phase::frontier:return "frontier";case dag_fitch_chart_phase::root:return "root";
    case dag_fitch_chart_phase::complete:return "complete";case dag_fitch_chart_phase::stopped:return "stopped";
  }return "invalid";
}
const char* stop_name(dag_fitch_chart_stop stop) noexcept {
  switch(stop){
    case dag_fitch_chart_stop::none:return "none";case dag_fitch_chart_stop::work_limit:return "work_limit";
    case dag_fitch_chart_stop::combination_limit:return "combination_limit";case dag_fitch_chart_stop::state_limit:return "state_limit";
    case dag_fitch_chart_stop::pattern_limit:return "pattern_limit";case dag_fitch_chart_stop::memory_limit:return "memory_limit";
    case dag_fitch_chart_stop::cancelled:return "cancelled";case dag_fitch_chart_stop::invalid:return "invalid";
    case dag_fitch_chart_stop::unsupported:return "unsupported";
  }return "invalid";
}
const char* stop_name(native_grammar_outside_stop stop) noexcept {
  switch(stop){
    case native_grammar_outside_stop::none:return "none";
    case native_grammar_outside_stop::work_limit:return "work_limit";
    case native_grammar_outside_stop::product_limit:return "product_limit";
    case native_grammar_outside_stop::row_limit:return "row_limit";
    case native_grammar_outside_stop::context_limit:return "context_limit";
    case native_grammar_outside_stop::memory_limit:return "memory_limit";
    case native_grammar_outside_stop::cancelled:return "cancelled";
    case native_grammar_outside_stop::invalid:return "invalid";
    case native_grammar_outside_stop::unsupported:return "unsupported";
    case native_grammar_outside_stop::stale:return "stale";
  }return "invalid";
}
struct field {const char* name;uint64_t value;};
}
bool write_native_chart_session_response(FILE* output,const char* verb,const char* name,
    const resident_native_chart_session_report& r,bool accepted,const error& problem) noexcept {
  const auto& o=r.operation;const auto& m=o.chart;ogi::io::stdio_row row{output};
  if(!row.begin(verb,name)||fprintf(output,
      " phase=%s stop=%s materialization_stop=%s bound_scope=source_native_topology_family update_route=%s",
      phase_name(m.phase),stop_name(m.stop),stop_name(o.materialization.stop),
      r.extension_attempted?(r.extended?"incremental":"refused"):r.begun?"cold_initialize":"unattempted")<0||
      !detail::chart_seed_fields(row,o.policy.limits,m,"",o.outcome!=native_dag_chart_outcome::invalid&&
        o.outcome!=native_dag_chart_outcome::unsupported))return false;
  const field fields[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},
    {"generation",r.session.generation},{"active",r.active},{"begun",r.begun},{"advanced",r.advanced},{"ended",r.ended},
    {"source_slot",o.source_slot},{"source_generation",o.source_generation},
    {"extension_attempted",r.extension_attempted},{"extended",r.extended},{"extension_work_delta",r.extension_work_delta},
    {"previous_source_slot",r.previous_source_slot},{"previous_source_generation",r.previous_source_generation},
    {"proposed_source_slot",r.proposed_source_slot},{"proposed_source_generation",r.proposed_source_generation},
    {"request_attempted",o.attempted},{"quota",r.quota},{"events_delta",r.events_delta},
    {"combinations_delta",r.combinations_delta},{"bound_patterns_delta",r.bound_patterns_delta},
    {"events",m.events},{"advances",m.advances},{"work",m.work},{"combinations",m.combinations},{"states",m.states},
    {"preparation_work",m.preparation_work},{"seed_work",m.seed_work},{"bound_work",m.bound_work},
    {"frontier_work",m.frontier_work},{"materialization_work",m.materialization_work},
    {"paused",m.paused},{"terminal",m.terminal},{"quota_reached",m.quota_reached},
    {"initialized",m.initialized},{"completed",m.completed},{"exact",o.score_available&&m.completed&&m.optimal},
    {"family_lower_bound_available",r.family_lower_bound_available},{"family_lower_bound",r.family_lower_bound},
    {"relaxed_lower_bound",r.relaxed_lower_bound},{"relaxation_complete",m.relaxation_complete},
    {"bound_patterns_completed",m.bound_patterns_completed},
    {"native_upper_bound_available",r.native_upper_bound_available},{"native_upper_bound",r.native_upper_bound},
    {"checked_upper_bound_available",r.checked_upper_bound_available},{"checked_upper_bound",r.checked_upper_bound},
    {"checked_actual_ua",r.checked_ua},{"checked_witness_current",r.checked_witness_current},
    {"checked_output_slot",r.checked_output_slot},{"checked_output_generation",r.checked_output_generation},
    {"checked_source_slot",r.checked_source_slot},{"checked_source_generation",r.checked_source_generation},
    {"finish_attempted",r.finish_attempted},{"finish_admitted",r.finish_admitted},
    {"checkpoint_attempted",r.checkpoint_attempted},{"checkpoint_admitted",r.checkpoint_admitted},
    {"last_finish_published",o.published},{"last_finish_verified",o.verified},{"last_finish_total",o.verification.score},
    {"last_finish_actual_ua",o.verification.ua_score},{"last_finish_source_verified",o.source_verified},
    {"cancelled",o.cancelled||m.cancelled},{"current_node",m.current_node},{"current_pattern",m.current_pattern},
    {"seeded_nodes",m.seeded_nodes},{"completed_nodes",m.completed_nodes},
    {"nodes",m.nodes},{"edges",m.edges},{"leaves",m.leaves},{"sites",m.sites},{"patterns",m.patterns},
    {"profile_bytes",m.profile_bytes},{"backpointer_bytes",m.backpointer_bytes},
    {"max_work",o.policy.limits.max_work},{"max_combinations",o.policy.limits.max_combinations},
    {"max_states",o.policy.limits.max_states},{"max_patterns",o.policy.limits.max_patterns},
    {"max_nodes",o.policy.limits.max_nodes},{"max_edges",o.policy.limits.max_edges},{"max_outputs",o.policy.max_outputs},
    {"extension_max_nodes",r.extension_policy.max_nodes},{"extension_max_edges",r.extension_policy.max_edges},
    {"extension_max_work",r.extension_policy.max_work},
    {"controller_limit_bytes",o.controller.limit_bytes},{"controller_current_bytes",o.controller.current_bytes},
    {"controller_peak_bytes",o.controller.peak_bytes},{"scratch_limit_bytes",o.scratch.limit_bytes},
    {"scratch_current_bytes",o.scratch.current_bytes},{"scratch_peak_bytes",o.scratch.peak_bytes},
    {"working_limit_bytes",o.working.limit_bytes},{"working_current_bytes",o.working.current_bytes},
    {"working_peak_bytes",o.working.peak_bytes},{"output_limit_bytes",o.output.limit_bytes},
    {"output_current_bytes",o.output.current_bytes},{"output_peak_bytes",o.output.peak_bytes},
    {"reserved_bytes",o.reserved_bytes},{"operation_ns",o.total_ns}
  };
  for(const auto& f:fields)if(!row.u64(f.name,f.value))return false;
  return row.finish()&&(accepted||fflush(output)==0);
}
bool write_native_chart_port_response(FILE* output,const char* name,const resident_native_chart_port_report& r,
    bool accepted,const error& problem) noexcept {
  ogi::io::stdio_row row{output};
  if(!row.begin("chart_port_quote",name)||fprintf(output," stop=%s bound_scope=current_source_through_port",
       stop_name(r.stop))<0)return false;
  const field fields[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},
    {"source_slot",r.source_slot},{"source_generation",r.source_generation},{"session_generation",r.session_generation},
    {"port_parent",r.port.parent},{"port_clade",r.port.clade},
    {"first_child",r.first_child},{"first_edge",r.first_edge},{"alternatives",r.alternatives},
    {"patterns",r.outside.patterns},{"original_columns",r.outside.original_columns},
    {"outside_rows",r.outside.target_rows},{"outside_products",r.outside.products},
    {"outside_context_edges",r.outside.context_edges},{"outside_context_edges_retained",r.outside.context_edges_retained},
    {"outside_work",r.outside.work},
    {"inside_rows",r.inside_rows},{"outside_complete",r.outside_complete},{"inside_complete",r.inside_complete},
    {"through_available",accepted&&r.through_available},{"through_total",r.through_total},{"exact",accepted&&r.exact},
    {"work",r.work},{"work_limit",r.work_limit},{"reserved_bytes",r.reserved_bytes},
    {"owner_peak_bytes",r.owner.peak_bytes},{"scratch_peak_bytes",r.scratch.peak_bytes},
    {"operation_ns",r.total_ns}
  };
  for(const auto& f:fields)if(!row.u64(f.name,f.value))return false;
  return row.finish()&&(accepted||fflush(output)==0);
}
bool write_native_chart_frontier_response(FILE* output,const char* name,const native_chart_frontier_page& page,
    bool accepted,const error& problem) noexcept {
  if(page.row_count>native_chart_page_profiles)return false;
  const auto& n=page.node;ogi::io::stdio_row summary{output};
  if(!summary.begin("chart_frontier",name)||fprintf(output," bound_scope=%s snapshot=1",
      n.is_ua?"source_native_topology_family":"source_qualified_subtree_inside")<0)return false;
  const field fields[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},
    {"node",n.source_node},{"is_ua",n.is_ua},{"child_groups",n.child_groups},{"seed_available",n.seed_available},
    {"seed_state",n.seed_state},{"frontier_started",n.frontier_started},{"frontier_complete",n.frontier_complete},
    {"frontier_rows",n.frontier_rows},{"coherent_inside_available",n.coherent_inside_available},{"coherent_inside",n.coherent_inside},
    {"relaxed_inside_available",n.relaxed_inside_available},{"relaxed_inside",n.relaxed_inside},
    {"combinations",n.combinations},{"deduplicated",n.deduplicated},
    {"row_start",page.row_start},{"row_count",page.row_count},{"next_row",page.next_row},
    {"pattern_start",page.pattern_start},{"pattern_count",page.pattern_count}
  };
  for(const auto& f:fields)if(!summary.u64(f.name,f.value))return false;
  if(!summary.finish())return false;
  if(!accepted)return true;
  for(uint64_t i=0;i<page.row_count;++i){const auto& profile=page.profiles[i];const auto& p=profile.profile;
    if(profile.cell_count>native_chart_page_patterns)return false;
    ogi::io::stdio_row row{output};
    if(!row.begin("chart_profile",name)||!row.u64("node",p.source_node)||!row.u64("row",p.ordinal)||
       !row.u64("state",p.state_id)||!row.u64("aggregate_baseline",p.baseline)||
       !row.u64("child_choices",p.child_choices)||!row.u64("cells",profile.cell_count)||!row.finish())return false;
    for(uint64_t j=0;j<profile.cell_count;++j){const auto& cell=profile.cells[j];ogi::io::stdio_row mask{output};
      if(!mask.begin("chart_mask",name)||!mask.u64("node",p.source_node)||!mask.u64("row",p.ordinal)||
         !mask.u64("pattern",cell.pattern)||!mask.u64("site",cell.representative_site)||!mask.u64("weight",cell.weight)||
         !mask.u64("reference",cell.reference)||!mask.u64("mask",cell.mask)||!mask.finish())return false;
    }
  }return true;
}
} // namespace ogi_phylo::larch3
