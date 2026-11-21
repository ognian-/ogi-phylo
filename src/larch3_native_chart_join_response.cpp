#include "larch3_native_chart_join_response.hpp"
#include "larch3_chart_seed_response.hpp"
#include <ogi_phylo/larch3_native_chart_join.hpp>
#include <ogi/io/stdio_row.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct field {const char* name;uint64_t value;};
bool fields(ogi::io::stdio_row& row,const field* values,size_t count) noexcept {
  for(size_t i=0;i<count;++i)if(!row.u64(values[i].name,values[i].value))return false;return row.finish();
}
bool semantic_error(errc code) noexcept {return code==errc::invalid_graph||code==errc::malformed;}
const char* stage_name(native_context_joint_stage stage) noexcept {
  switch(stage){case native_context_joint_stage::none:return "none";case native_context_joint_stage::baseline:return "baseline";
    case native_context_joint_stage::scaffold:return "scaffold";case native_context_joint_stage::active:return "active";
    case native_context_joint_stage::profiles:return "profiles";case native_context_joint_stage::chart:return "chart";
    case native_context_joint_stage::expansion:return "expansion";case native_context_joint_stage::verification:return "verification";
    case native_context_joint_stage::publication:return "publication";case native_context_joint_stage::complete:return "complete";}
  return "invalid";
}
const char* stop_name(dag_fitch_chart_stop stop) noexcept {
  switch(stop){case dag_fitch_chart_stop::none:return "none";case dag_fitch_chart_stop::work_limit:return "work_limit";
    case dag_fitch_chart_stop::combination_limit:return "combination_limit";case dag_fitch_chart_stop::state_limit:return "state_limit";
    case dag_fitch_chart_stop::pattern_limit:return "pattern_limit";case dag_fitch_chart_stop::memory_limit:return "memory_limit";
    case dag_fitch_chart_stop::cancelled:return "cancelled";case dag_fitch_chart_stop::invalid:return "invalid";
    case dag_fitch_chart_stop::unsupported:return "unsupported";}
  return "invalid";
}
}
bool write_native_chart_join_response(FILE* output,const char* name,const resident_native_chart_join_report& r,
    bool accepted,const error& problem) noexcept {
  const auto& j=r.joint;const auto& c=j.chart;const auto& p=r.policy;
  const bool consistent=!semantic_error(problem.code)&&!semantic_error(j.deferred_error.code);
  const bool family_available=consistent&&j.family_value_available;
  const bool family_exact=family_available&&j.family_value_exact;
  const bool whole_available=consistent&&r.published&&j.published&&j.whole_verified;
  const bool baseline_kept=whole_available&&j.baseline_kept;
  const char* producer=!whole_available?"none":baseline_kept?"baseline":"chart";
  ogi::io::stdio_row row{output};
  if(!row.begin("chart_join",name)||fprintf(output,
      " scope=fixed_scaffold_whole_family producer=%s stage=%s chart_stop=%s expansion_stop=%s",
      producer,stage_name(j.stage),stop_name(c.stop),stop_name(j.materialization.stop))<0||
      !detail::chart_seed_fields(row,p.chart,c,"chart_",consistent))return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},{"request_attempted",r.attempted},{"attempted",j.attempted},
    {"published",r.published},{"native_published",j.published},{"completed",j.completed},{"cancelled",r.cancelled||j.cancelled},
    {"requested_carriers",r.requested_carrier_count},{"carriers_validated",j.scaffold_verified?j.requested:0},
    {"family_slot",r.family_slot},{"family_generation",r.family_generation},{"witness_slot",r.witness_slot},{"witness_generation",r.witness_generation},
    {"output_slot",r.output_slot},{"output_generation",r.output_generation},{"output_nodes",r.output_nodes},{"output_edges",r.output_edges},
    {"baseline_total_available",consistent&&j.baseline_verified},{"baseline_verified",j.baseline_verified},
    {"baseline_total",j.baseline_total},{"baseline_actual_ua",j.baseline_ua},
    {"baseline_assignment_total",j.baseline_assignment.score},{"baseline_assignment_actual_ua",j.baseline_assignment.ua_score},
    {"baseline_verification_total",j.baseline_verification.score},{"baseline_verification_actual_ua",j.baseline_verification.ua_score},
    {"baseline_assignment_ns",j.baseline_assignment.total_ns},{"baseline_verification_ns",j.baseline_verification.total_ns},
    {"scaffold_verified",j.scaffold_verified},{"profiles_ready",j.profiles_ready},
    {"family_value_available",family_available},{"family_value_exact",family_exact},{"lifted_family_value",j.lifted_family_value},
    {"reduced_family_value_available",consistent&&j.reduced_family_value_available},{"reduced_family_value",j.reduced_family_value},
    {"active_baseline_cost",j.active_baseline_cost},{"inactive_cost",j.inactive_cost},{"fixed_offset",j.fixed_offset},
    {"exact_nonwinner",family_exact&&j.exact_nonwinner},{"strict_winner",whole_available&&j.strict_winner},{"baseline_kept",baseline_kept},
    {"whole_total_available",whole_available},{"total",j.best_total},{"actual_ua",j.best_ua},{"whole_verified",whole_available},
    {"output_family_member_verified",whole_available&&j.output_family_member_verified},
    {"baseline_family_membership_available",consistent&&j.baseline_family_membership_available},
    {"family_bound_available",consistent&&j.family_bound_available},{"expanded",j.expanded},
    {"winner_assignment_total",j.winner_assignment.score},{"winner_assignment_actual_ua",j.winner_assignment.ua_score},
    {"winner_verification_total",j.winner_verification.score},{"winner_verification_actual_ua",j.winner_verification.ua_score},
    {"winner_assignment_ns",j.winner_assignment.total_ns},{"winner_verification_ns",j.winner_verification.total_ns},
    {"family_nodes",j.source_nodes},{"family_edges",j.source_edges},{"witness_nodes",j.witness_nodes},{"witness_edges",j.witness_edges},
    {"active_nodes",j.active_nodes},{"terminals",j.terminals},{"fixed_roots",j.fixed_roots},{"hidden_nodes",j.hidden_nodes},
    {"original_classes",j.original_classes},{"active_classes",j.active_classes},{"active_columns",j.active_columns},
    {"chart_initialized",c.initialized},{"chart_completed",c.completed},{"chart_optimal",c.optimal},{"chart_witness_available",c.witness_available},
    {"chart_best_score",c.best_score},{"chart_closure_gap",c.closure_gap},{"chart_lower_bound_available",consistent&&j.family_bound_available&&c.lower_bound_available},
    {"chart_lower_bound",c.lower_bound},{"chart_relaxed_lower_bound",c.relaxed_lower_bound},
    {"chart_nodes",c.nodes},{"chart_edges",c.edges},{"chart_patterns",c.patterns},{"chart_work",c.work},
    {"chart_preparation_work",c.preparation_work},{"chart_search_work",c.search_work},{"chart_materialization_work",c.materialization_work},
    {"chart_seed_work",c.seed_work},{"chart_bound_work",c.bound_work},{"chart_frontier_work",c.frontier_work},
    {"chart_seeded_nodes",c.seeded_nodes},{"chart_completed_nodes",c.completed_nodes},
    {"chart_phase",uint64_t(c.phase)},{"chart_terminal",c.terminal},{"chart_paused",c.paused},{"chart_quota_reached",c.quota_reached},
    {"chart_profile_bytes",c.profile_bytes},{"chart_backpointer_bytes",c.backpointer_bytes},
    {"chart_combinations",c.combinations},{"chart_states",c.states},{"chart_deduplicated",c.deduplicated},
    {"chart_profile_offset",c.profile_offset},{"chart_active_nodes",c.active_source_nodes},{"chart_active_edges",c.active_source_edges},
    {"chart_profile_terminals",c.profile_terminals},{"chart_profile_columns",c.profile_columns},{"chart_profile_basis_ready",c.profile_basis_ready},
    {"chart_profile_bytes",c.profile_bytes},{"chart_backpointer_bytes",c.backpointer_bytes},{"chart_copy_bytes",c.copy_bytes},
    {"chart_validation_ns",c.validation_ns},{"chart_owner_peak_bytes",c.owner_peak_bytes},
    {"preparation_work",j.preparation_work},{"profile_work",j.profile_work},{"expansion_work",j.expansion_work},{"validation_ns",j.validation_ns},
    {"materialization_attempted",j.materialization.attempted},{"materialization_completed",j.materialization.completed},
    {"materialization_work",j.materialization.work},{"materialization_copy_bytes",j.materialization.copy_bytes},
    {"materialization_validation_ns",j.materialization.validation_ns},{"materialization_finalization_ns",j.materialization.finalization_ns},
    {"max_preparation_work",p.preparation_work},{"max_profile_work",p.profile_work},{"max_expansion_work",p.expansion_work},
    {"max_assignment_work",p.assignment.max_node_site_work},{"max_active_nodes",p.max_active_nodes},{"max_terminals",p.max_terminals},
    {"max_chart_nodes",p.chart.max_nodes},{"max_chart_edges",p.chart.max_edges},{"max_chart_work",p.chart.max_work},
    {"max_chart_combinations",p.chart.max_combinations},{"max_chart_states",p.chart.max_states},{"max_chart_patterns",p.chart.max_patterns},
    {"role_limit_bytes",p.role_bytes},{"retained_limit_bytes",p.retained_bytes},{"aggregate_limit_bytes",p.aggregate_bytes},
    {"output_allowance",r.output_allowance},{"output_limit_bytes",r.output.limit_bytes},{"output_current_bytes",r.output.current_bytes},
    {"output_peak_bytes",r.output.peak_bytes},{"output_copy_bytes",r.output.tracked_copy_bytes},
    {"private_reserved_bytes",r.private_reserved_bytes},{"reserved_bytes",r.reserved_bytes},{"native_reserved_bytes",j.reserved_bytes},
    {"private_peak_bytes",j.private_peak_bytes},{"private_copy_bytes",j.private_copy_bytes},{"native_total_ns",j.total_ns},{"total_ns",r.total_ns},
    {"deferred_code",uint64_t(j.deferred_error.code)},{"deferred_offset",j.deferred_error.offset},
    {"source_bound_available",0},{"unrestricted_optimum_claim",0}
  };
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  for(size_t i=0;i<r.carrier_count&&i<native_context_joint_capacity;++i){
    ogi::io::stdio_row carrier_row{output};
    if(!carrier_row.begin("chart_join_carrier",name))return false;
    const field carrier[]{
      {"ordinal",i},{"witness_root",r.carriers[i]},{"witness_slot",r.witness_slot},{"witness_generation",r.witness_generation},
      {"family_slot",r.family_slot},{"family_generation",r.family_generation},{"scaffold_verified",j.scaffold_verified}
    };
    if(!fields(carrier_row,carrier,sizeof(carrier)/sizeof(*carrier)))return false;
  }
  return accepted||fflush(output)==0;
}
} // namespace ogi_phylo::larch3
