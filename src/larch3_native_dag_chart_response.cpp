#include "larch3_native_dag_chart_response.hpp"
#include "larch3_chart_seed_response.hpp"
#include <ogi_phylo/larch3_native_dag_chart.hpp>
#include <ogi/io/stdio_row.hpp>

namespace ogi_phylo::larch3 {
namespace {
const char* outcome_name(native_dag_chart_outcome outcome) noexcept {
  switch(outcome){
    case native_dag_chart_outcome::unavailable:return "unavailable";
    case native_dag_chart_outcome::exact_score_only:return "exact_score_only";
    case native_dag_chart_outcome::exact_witness:return "exact_witness";
    case native_dag_chart_outcome::incomplete_witness:return "incomplete_witness";
    case native_dag_chart_outcome::incomplete_no_witness:return "incomplete_no_witness";
    case native_dag_chart_outcome::invalid:return "invalid";
    case native_dag_chart_outcome::unsupported:return "unsupported";
  }return "invalid";
}
const char* stop_name(dag_fitch_chart_stop stop) noexcept {
  switch(stop){
    case dag_fitch_chart_stop::none:return "none";
    case dag_fitch_chart_stop::work_limit:return "work_limit";
    case dag_fitch_chart_stop::combination_limit:return "combination_limit";
    case dag_fitch_chart_stop::state_limit:return "state_limit";
    case dag_fitch_chart_stop::pattern_limit:return "pattern_limit";
    case dag_fitch_chart_stop::memory_limit:return "memory_limit";
    case dag_fitch_chart_stop::cancelled:return "cancelled";
    case dag_fitch_chart_stop::invalid:return "invalid";
    case dag_fitch_chart_stop::unsupported:return "unsupported";
  }return "invalid";
}
}
bool write_native_dag_chart_response(FILE* output,const char* name,const resident_native_dag_chart_report& r,
    bool accepted,const error& problem) noexcept {
  ogi::io::stdio_row row{output};
  if(!row.begin("chart_free",name)||fprintf(output,
      " outcome=%s stop=%s materialization_stop=%s phase=%s score_domain=free_native_topology_family",
      outcome_name(r.outcome),stop_name(r.chart.stop),stop_name(r.materialization.stop),detail::chart_phase_name(r.chart.phase))<0||
      !detail::chart_seed_fields(row,r.policy.limits,r.chart,"",r.outcome!=native_dag_chart_outcome::invalid&&
        r.outcome!=native_dag_chart_outcome::unsupported))return false;
  struct field {const char* name;uint64_t value;};
  const field fields[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},
    {"attempted",r.attempted},{"score_available",r.score_available},
    {"exact",r.score_available&&r.chart.completed&&r.chart.optimal},
    {"chart_completed",r.chart.completed},{"chart_optimal",r.chart.optimal},
    {"chart_score",r.chart.best_score},{"chart_closure_gap",r.chart.closure_gap},
    {"native_witness_available",r.chart.witness_available},{"source_verified",r.source_verified},
    {"reassigned",r.reassigned},{"verified",r.verified},{"published",r.published},{"cancelled",r.cancelled},
    {"whole_total_available",r.verified},{"total",r.verification.score},{"actual_ua",r.verification.ua_score},
    {"source_slot",r.source_slot},{"source_generation",r.source_generation},
    {"output_slot",r.output_slot},{"output_generation",r.output_generation},
    {"max_work",r.policy.limits.max_work},{"max_combinations",r.policy.limits.max_combinations},
    {"max_states",r.policy.limits.max_states},{"max_patterns",r.policy.limits.max_patterns},
    {"max_nodes",r.policy.limits.max_nodes},{"max_edges",r.policy.limits.max_edges},{"max_outputs",r.policy.max_outputs},
    {"nodes",r.chart.nodes},{"edges",r.chart.edges},{"leaves",r.chart.leaves},{"sites",r.chart.sites},
    {"patterns",r.chart.patterns},{"observation_entries",r.chart.observation_entries},
    {"work",r.chart.work},{"preparation_work",r.chart.preparation_work},{"search_work",r.chart.search_work},
    {"seed_work",r.chart.seed_work},{"bound_work",r.chart.bound_work},{"frontier_work",r.chart.frontier_work},
    {"seeded_nodes",r.chart.seeded_nodes},{"completed_nodes",r.chart.completed_nodes},
    {"initialized",r.chart.initialized},{"terminal",r.chart.terminal},{"paused",r.chart.paused},{"quota_reached",r.chart.quota_reached},
    {"materialization_work",r.chart.materialization_work},{"combinations",r.chart.combinations},
    {"states",r.chart.states},{"deduplicated",r.chart.deduplicated},
    {"profile_bytes",r.chart.profile_bytes},{"backpointer_bytes",r.chart.backpointer_bytes},
    {"materialized_nodes",r.materialization.nodes},{"materialized_edges",r.materialization.edges},
    {"materialization_attempted",r.materialization.attempted},{"materialization_completed",r.materialization.completed},
    {"native_validation_ns",r.chart.validation_ns},{"materialization_finalization_ns",r.materialization.finalization_ns},
    {"materialization_validation_ns",r.materialization.validation_ns},{"source_embedding_ns",r.embedding.total_ns},
    {"fitch_assignment_ns",r.reassignment.total_ns},{"fitch_verification_ns",r.verification.total_ns},
    {"fitch_node_site_cells",r.reassignment.node_site_cells},{"verify_node_site_cells",r.verification.node_site_cells},
    {"reserved_bytes",r.reserved_bytes},{"controller_limit_bytes",r.controller.limit_bytes},
    {"controller_current_bytes",r.controller.current_bytes},{"controller_peak_bytes",r.controller.peak_bytes},
    {"scratch_limit_bytes",r.scratch.limit_bytes},{"scratch_current_bytes",r.scratch.current_bytes},
    {"scratch_peak_bytes",r.scratch.peak_bytes},{"working_limit_bytes",r.working.limit_bytes},
    {"working_current_bytes",r.working.current_bytes},{"working_peak_bytes",r.working.peak_bytes},
    {"output_limit_bytes",r.output.limit_bytes},{"output_current_bytes",r.output.current_bytes},
    {"output_peak_bytes",r.output.peak_bytes},{"output_scratch_peak_bytes",r.output.scratch_peak_bytes},
    {"total_ns",r.total_ns}
  };
  for(const auto& field:fields)if(!row.u64(field.name,field.value))return false;
  return row.finish()&&(accepted||fflush(output)==0);
}
} // namespace ogi_phylo::larch3
