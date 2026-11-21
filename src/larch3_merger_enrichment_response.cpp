#include "larch3_merger_enrichment_response.hpp"
#include "larch3_retained_enrichment_response.hpp"
#include <ogi_phylo/larch3_merger_enrichment.hpp>
#include <ogi/io/stdio_row.hpp>
namespace ogi_phylo::larch3 {
namespace {
struct field {const char* name;uint64_t value;};
bool semantic_error(errc code) noexcept {return code==errc::invalid_graph||code==errc::malformed;}
bool fields(ogi::io::stdio_row& row,const field* values,size_t count) noexcept {
  for(size_t i=0;i<count;++i)if(!row.u64(values[i].name,values[i].value))return false;return row.finish();
}
const char* stop_name(native_enrichment_admission_stop stop) noexcept {
  switch(stop){
    case native_enrichment_admission_stop::none:return "none";
    case native_enrichment_admission_stop::round_limit:return "round_limit";
    case native_enrichment_admission_stop::no_growth:return "no_growth";
    case native_enrichment_admission_stop::neutral_limit:return "neutral_limit";
    case native_enrichment_admission_stop::growth_limit:return "growth_limit";
    case native_enrichment_admission_stop::work_limit:return "work_limit";
    case native_enrichment_admission_stop::incomplete:return "incomplete";
    case native_enrichment_admission_stop::failed:return "failed";
    case native_enrichment_admission_stop::cancelled:return "cancelled";
  }return "invalid";
}
}
bool write_merger_enrichment_response(FILE* output,const char* family_name,const char* best_name,
    const resident_merger_enrichment_report& r,bool accepted,const error& problem) noexcept {
  const auto& a=r.admission;const auto& p=a.last_round;const auto& producer=r.producer;const auto& k=r.keeper;
  const auto& rf=p.retained_joint;
  const bool retained_union_fallback=accepted&&r.published&&a.checkpoint_available&&a.family_available&&p.retained_path&&
    p.checkpoint_available&&p.family_available&&p.source_family_fallback&&p.stage==native_enrichment_stage::retained_union&&
    !p.union_complete&&p.deferred_error.code==errc::invalid_graph;
  const bool copied_union_cause=retained_union_fallback&&a.deferred_error.code==p.deferred_error.code&&
    a.deferred_error.offset==p.deferred_error.offset&&a.deferred_error.message==p.deferred_error.message;
  const bool consistent=!semantic_error(problem.code)&&(!semantic_error(p.deferred_error.code)||retained_union_fallback)&&
    (!semantic_error(a.deferred_error.code)||copied_union_cause);
  const bool rf_consistent=consistent&&!semantic_error(rf.deferred_error.code)&&!semantic_error(p.retained_enrichment.preparation.deferred_error.code);
  ogi::io::stdio_row row{output};
  if(!row.begin("merger_enrich",family_name)||fprintf(output,
    " best=%s stop=%s family_scope=retained_admitted_native_grammar last_round_scope=last_attempted_candidate global_best_scope=checked_observations keeper_budget_scope=producer_capture_history snapshot_budget_scope=handoff_history",
    best_name,stop_name(a.stop))<0)return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},
    {"request_attempted",r.attempted},{"published",r.published},{"completed",r.completed},
    {"candidate_retained_path",p.retained_path},{"eager_reference",r.policy.round.eager_reference},{"response_diversity",r.policy.round.response_diversity},
    {"producer_completed",r.producer_completed},{"snapshot_available",r.snapshot_available},{"handoff_attempted",r.handoff_attempted},
    {"start",r.start},{"count",r.count},{"merger_generation",r.merger_generation},
    {"incumbent_supplied",r.incumbent_supplied},{"incumbent_slot",r.incumbent_slot},{"incumbent_generation",r.incumbent_generation},
    {"reference_identity_preserved",r.reference_identity_preserved},{"original_reference_id_bytes",r.original_reference_id_bytes},
    {"family_slot",r.family_slot},{"family_generation",r.family_generation},{"best_slot",r.best_slot},{"best_generation",r.best_generation},
    {"producer_attempted",producer.attempted},{"producer_cancelled",producer.cancelled},
    {"producer_attempted_iterations",producer.attempted_iterations},{"producer_completed_iterations",producer.completed_iterations},
    {"producer_baseline_added",producer.baseline_added},{"producer_alternatives_added",producer.alternatives_added},
    {"producer_public_add_attempts",producer.public_add_attempts},{"producer_completed_stages",producer.completed_stages},
    {"productive_attempted",producer.productive.attempted},{"productive_completed",producer.productive.completed},
    {"productive_stages_started",producer.productive.stages_started},{"productive_stages_completed",producer.productive.stages_completed},
    {"productive_commits",producer.productive.spent.commits},{"productive_strict_improvements",producer.productive.spent.strict_improvements},
    {"productive_neutral_commits",producer.productive.spent.neutral_commits},{"productive_pairs",producer.productive.spent.pairs},
    {"keeper_available",k.available},{"keeper_failed",k.failed},{"keeper_baselines_seen",k.baselines_seen},
    {"keeper_endpoints_seen",k.endpoints_seen},{"keeper_replacements",k.replacements},{"keeper_total",k.total},{"keeper_actual_ua",k.actual_ua},
    {"keeper_from_endpoint",k.from_endpoint},{"keeper_from_incumbent",k.from_incumbent},{"keeper_incumbent_verified",k.incumbent_verified},
    {"admission_attempted",a.attempted},{"admission_completed",a.completed},{"admission_cancelled",a.cancelled},
    {"initial_fresh_checks",a.initial_fresh_checks},{"initial_assignment_total",a.initial_assignment.score},
    {"initial_assignment_actual_ua",a.initial_assignment.ua_score},{"initial_assignment_ns",a.initial_assignment.total_ns},
    {"initial_verification_total",a.initial_verification.score},{"initial_verification_actual_ua",a.initial_verification.ua_score},
    {"initial_verification_ns",a.initial_verification.total_ns},{"candidate_retained_fresh_checks",p.retained_fresh_checks},
    {"candidate_baseline_check_reused",p.baseline_check_reused},
    {"rounds_attempted",a.rounds_attempted},{"rounds_admitted",a.rounds_admitted},{"gain_admissions",a.gain_admissions},
    {"neutral_admissions",a.neutral_admissions},{"initial_best",a.initial_best},{"best_global_total",a.best_total},{"best_global_actual_ua",a.best_ua},
    {"checkpoint_available",a.checkpoint_available},{"family_available",a.family_available},{"source_span_preserved",a.source_span_preserved},
    {"whole_total_available",consistent&&r.published&&a.checkpoint_available},{"published_family_optimum_available",0},
    {"best_member_verified",a.best_member_verified},{"retained_next_steering_ready",a.retained_next_steering_ready},
    {"source_nodes",a.source_nodes},{"source_edges",a.source_edges},{"family_nodes",a.family_nodes},{"family_edges",a.family_edges},
    {"family_payload_bytes",a.family_payload_bytes},{"family_from_trial",a.family_from_trial},{"best_from_trial",a.best_from_trial},
    {"round_limit",r.policy.max_rounds},{"neutral_round_limit",r.policy.max_neutral_rounds},
    {"added_nodes_limit",r.policy.max_added_nodes},{"added_edges_limit",r.policy.max_added_edges},
    {"family_payload_limit",r.policy.max_family_payload_bytes},{"metered_work_limit",r.policy.max_total_metered_work},
    {"work_bound_per_round",a.work_bound_per_round},{"metered_work",a.metered_work},
    {"candidate_family_limit_bytes",r.policy.candidate_family_bytes},{"candidate_best_limit_bytes",r.policy.candidate_best_bytes},
    {"candidate_initial_chart_attempted",p.initial_chart.attempted},{"candidate_initial_chart_complete",p.initial_chart.completed},{"candidate_initial_chart_optimal",p.initial_chart.optimal},
    {"candidate_final_chart_attempted",p.final_chart.attempted},{"candidate_final_chart_complete",p.final_chart.completed},{"candidate_final_chart_optimal",p.final_chart.optimal},
    {"candidate_final_span_optimum_available",consistent&&!p.retained_path&&p.final_span_optimum_available},{"candidate_final_family_total",p.final_family_witness_total},
    {"candidate_chart_gain_available",consistent&&!p.retained_path&&p.chart_gain_available},{"candidate_additional_chart_gain",p.additional_chart_gain},
    {"candidate_rf_value_available",rf_consistent&&rf.family_value_available},
    {"candidate_rf_value_exact",rf_consistent&&rf.family_value_available&&rf.family_value_exact},{"candidate_rf_total",rf.lifted_family_value},
    {"candidate_rf_exact_nonwinner",rf_consistent&&rf.family_value_available&&rf.family_value_exact&&rf.exact_nonwinner},
    {"candidate_rf_strict_winner",rf_consistent&&rf.published&&rf.whole_verified&&rf.strict_winner},
    {"candidate_round_complete",p.round_complete},{"candidate_all_contexts_complete",p.all_contexts_complete},
    {"candidate_next_steering_ready",p.next_steering_ready},{"candidate_selected",p.selected},{"candidate_attempted_targets",p.attempted_targets},
    {"candidate_initial_chart_work",p.initial_chart.work},{"candidate_final_chart_work",p.final_chart.work},{"candidate_map_work",p.map_work},
    {"candidate_initial_tension_work",p.initial_tension.work},{"candidate_next_tension_work",p.next_tension.work},
    {"candidate_initial_tension_attempted",p.initial_tension.attempted},{"candidate_next_tension_attempted",p.next_tension.attempted},
    {"candidate_initial_plan_work",p.initial_plan.work},{"candidate_next_plan_work",p.next_plan.work},
    {"candidate_initial_lower_bound",p.initial_tension.initial_lower_bound},{"candidate_initial_tau_sum",p.initial_tension.tau_sum},
    {"candidate_next_lower_bound",p.next_tension.initial_lower_bound},{"candidate_next_tau_sum",p.next_tension.tau_sum},
    {"deferred_code",uint64_t(a.deferred_error.code)},{"deferred_offset",a.deferred_error.offset},
    {"candidate_deferred_code",uint64_t(p.deferred_error.code)},{"candidate_deferred_offset",p.deferred_error.offset},
    {"private_reserved_bytes",r.private_reserved_bytes},{"reserved_bytes",r.reserved_bytes},{"admission_reserved_bytes",a.reserved_bytes},
    {"snapshot_limit_bytes",r.snapshot.limit_bytes},{"snapshot_current_bytes",r.snapshot.current_bytes},{"snapshot_peak_bytes",r.snapshot.peak_bytes},
    {"family_limit_bytes",r.family.limit_bytes},{"family_current_bytes",r.family.current_bytes},{"family_peak_bytes",r.family.peak_bytes},
    {"best_limit_bytes",r.best.limit_bytes},{"best_current_bytes",r.best.current_bytes},{"best_peak_bytes",r.best.peak_bytes},
    {"planned_snapshot_limit_bytes",r.snapshot_limit_bytes},{"keeper_reserved_bytes",k.reserved_bytes},
    {"keeper_checkpoint_limit_bytes",k.checkpoint_limit_bytes},
    {"keeper_checkpoint0_limit_bytes",k.checkpoints[0].limit_bytes},{"keeper_checkpoint0_current_bytes",k.checkpoints[0].current_bytes},
    {"keeper_checkpoint0_peak_bytes",k.checkpoints[0].peak_bytes},
    {"keeper_checkpoint1_limit_bytes",k.checkpoints[1].limit_bytes},{"keeper_checkpoint1_current_bytes",k.checkpoints[1].current_bytes},
    {"keeper_checkpoint1_peak_bytes",k.checkpoints[1].peak_bytes},
    {"keeper_query_limit_bytes",k.query.limit_bytes},{"keeper_query_current_bytes",k.query.current_bytes},{"keeper_query_peak_bytes",k.query.peak_bytes},
    {"keeper_clone_ns",k.clone_ns},{"producer_ns",producer.total_ns},{"admission_ns",a.total_ns},{"operation_ns",r.total_ns},
    {"unrestricted_optimum_claim",0}
  };
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  if(a.rounds_attempted>native_enrichment_max_rounds||p.selected>native_enrichment_max_targets||p.next_selected>native_enrichment_max_targets)return false;
  for(size_t i=0;i<a.rounds_attempted;++i){const auto& t=a.trials[i];ogi::io::stdio_row trial{output};
    if(!trial.begin("merger_enrich_trial",family_name)||fprintf(output," stop=%s scope=candidate",stop_name(t.stop))<0)return false;
    const field cells[]{
      {"ordinal",t.ordinal},{"seed",t.seed},{"attempted",t.attempted},{"before_best",t.before_best},
      {"candidate_best",t.candidate_best},{"candidate_actual_ua",t.actual_ua},{"source_nodes",t.source_nodes},{"source_edges",t.source_edges},
      {"candidate_nodes",t.candidate_nodes},{"candidate_edges",t.candidate_edges},{"candidate_payload_bytes",t.candidate_payload_bytes},
      {"reserved_work",t.reserved_work},{"metered_work",t.metered_work},{"checkpoint_available",t.checkpoint_available},
      {"union_complete",t.union_complete},{"round_complete",t.round_complete},{"strict_gain",t.strict_gain},
      {"neutral_admitted",t.neutral_admitted},{"family_admitted",t.family_admitted},{"best_retained",t.best_retained},
      {"code",uint64_t(t.problem.code)},{"offset",t.problem.offset}};
    if(!fields(trial,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  constexpr retained_enrichment_response_names retained_names{
    "merger_enrich_retained","merger_enrich_selection_attempt","merger_enrich_retained_region","merger_enrich_retained_start","last_attempted_candidate"};
  auto retained_policy=r.policy.round;
  if(p.retained_path&&a.rounds_attempted&&a.rounds_attempted<=native_enrichment_max_rounds){
    const auto index=a.rounds_attempted-1;const auto& trial=a.trials[index];
    if(trial.attempted&&trial.ordinal==index){
      retained_policy.context.seed=trial.seed;error capture_problem{};
      if(!prepare_native_enrichment_round_policy(retained_policy,true,retained_policy,capture_problem))return false;
    }
  }
  if(!write_retained_enrichment_rows(output,family_name,retained_policy,p,retained_names,rf_consistent))return false;
  if(!p.retained_path)for(size_t i=0;i<p.selected;++i){const auto& t=p.targets[i];const auto& s=t.search;ogi::io::stdio_row target{output};
    if(!target.begin("merger_enrich_target",family_name)||fprintf(output," scope=last_attempted_candidate")<0)return false;
    const field cells[]{
      {"ordinal",i},{"witness_node",t.selected.witness_node},{"leaves",t.selected.subtree_leaves},
      {"own_tau",t.selected.own_tau},{"inherited_pressure",t.selected.inherited_pressure},{"attempted",t.attempted},
      {"whole_checkpoint_available",t.whole_checkpoint_available},{"engine",uint64_t(s.engine)},{"stop",uint64_t(s.stop)},
      {"completed",s.completed},{"cancelled",s.cancelled},{"total",s.score},{"actual_ua",s.ua_score},
      {"requested_starts",s.requested_starts},{"started",s.started},{"completed_starts",s.completed_starts},
      {"trials",s.trials},{"accepted",s.accepted},{"work",s.work},{"publication_work",s.publication_work},
      {"primary_ingested",t.primary_ingested},{"extra_ingested",t.extra_ingested},{"retention_refused",s.outcomes.refused},
      {"retention_work",s.outcomes.work},{"extra_publication_work",s.outcomes.publication_work},
      {"search_ns",s.search_ns},{"primary_publication_ns",s.publication_ns},{"retention_ns",s.outcomes.retention_ns},
      {"extra_publication_ns",s.outcomes.publication_ns},{"sink_ns",s.outcomes.sink_ns}};
    if(!fields(target,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  if(r.published&&a.retained_next_steering_ready)for(size_t i=0;i<p.next_selected;++i){const auto& t=p.next_targets[i];ogi::io::stdio_row next{output};
    if(!next.begin("merger_enrich_next_target",best_name)||fprintf(output," scope=published_best_generation")<0)return false;
    const field cells[]{
      {"ordinal",i},{"witness_node",t.witness_node},{"best_slot",r.best_slot},{"best_generation",r.best_generation},
      {"family_slot",r.family_slot},{"family_generation",r.family_generation},{"leaves",t.subtree_leaves},{"own_tau",t.own_tau},
      {"inherited_pressure",t.inherited_pressure},{"carrier_witness",t.carrier_witness},{"descendant_distance",t.descendant_distance},
      {"origin",uint64_t(t.origin)},{"estimated_structural_work",t.estimated_structural_work},{"estimate_saturated",t.estimate_saturated}};
    if(!fields(next,cells,sizeof(cells)/sizeof(*cells)))return false;
  }
  return accepted||fflush(output)==0;
}
} // namespace ogi_phylo::larch3
