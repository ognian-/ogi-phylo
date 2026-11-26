#include "larch3_merger_enrichment_response.hpp"
#include "larch3_retained_enrichment_response.hpp"
#include "larch3_chart_seed_response.hpp"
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
    case native_enrichment_admission_stop::feedback_deferred:return "feedback_deferred";
  }return "invalid";
}
const char* feedback_mode(native_enrichment_feedback_mode mode) noexcept {
  switch(mode){case native_enrichment_feedback_mode::off:return "off";case native_enrichment_feedback_mode::observe:return "observe";
    case native_enrichment_feedback_mode::steer:return "steer";}return "invalid";
}
const char* update_mode(native_enrichment_feedback_update mode) noexcept {
  switch(mode){case native_enrichment_feedback_update::incremental:return "incremental";
    case native_enrichment_feedback_update::cold:return "cold";}return "invalid";
}
const char* fallback_mode(native_enrichment_checkpoint_fallback mode) noexcept {
  switch(mode){case native_enrichment_checkpoint_fallback::refuse:return "refuse";
    case native_enrichment_checkpoint_fallback::cold:return "cold";}return "invalid";
}
const char* checkpoint_route(native_enrichment_checkpoint_route route) noexcept {
  switch(route){case native_enrichment_checkpoint_route::unattempted:return "unattempted";
    case native_enrichment_checkpoint_route::cold_reference:return "cold_reference";
    case native_enrichment_checkpoint_route::retained_initialize:return "retained_initialize";
    case native_enrichment_checkpoint_route::retained_repair:return "retained_repair";
    case native_enrichment_checkpoint_route::retained_unchanged:return "retained_unchanged";
    case native_enrichment_checkpoint_route::retained_refused:return "retained_refused";
    case native_enrichment_checkpoint_route::cold_fallback:return "cold_fallback";}return "invalid";
}
const char* checkpoint_status(native_enrichment_checkpoint_status status) noexcept {
  switch(status){case native_enrichment_checkpoint_status::unattempted:return "unattempted";
    case native_enrichment_checkpoint_status::refused:return "refused";case native_enrichment_checkpoint_status::incomplete:return "incomplete";
    case native_enrichment_checkpoint_status::exact:return "exact";case native_enrichment_checkpoint_status::invalid:return "invalid";}return "invalid";
}
const char* checkpoint_stage(native_enrichment_checkpoint_stage stage) noexcept {
  switch(stage){case native_enrichment_checkpoint_stage::none:return "none";case native_enrichment_checkpoint_stage::price:return "price";
    case native_enrichment_checkpoint_stage::preparation:return "preparation";case native_enrichment_checkpoint_stage::solve:return "solve";
    case native_enrichment_checkpoint_stage::frontiers:return "frontiers";case native_enrichment_checkpoint_stage::emission:return "emission";
    case native_enrichment_checkpoint_stage::embedding:return "embedding";case native_enrichment_checkpoint_stage::assignment:return "assignment";
    case native_enrichment_checkpoint_stage::verification:return "verification";case native_enrichment_checkpoint_stage::map:return "map";
    case native_enrichment_checkpoint_stage::complete:return "complete";}return "invalid";
}
bool parent_context_effective(const native_enrichment_admission_policy& p) noexcept {
  const auto& f=p.feedback;const auto& selection=p.round.selection;
  return f.mode==native_enrichment_feedback_mode::steer&&f.max_checkpoints&&f.max_total_work&&
    f.checkpoint.response.enabled&&f.parent_context.enabled&&!p.round.eager_reference&&
    selection.max_selected>=2&&selection.candidates.max_parts>=2&&selection.max_attempts>=2&&!selection.explore_first;
}
const char* feedback_reason(native_enrichment_feedback_reason reason) noexcept {
  switch(reason){case native_enrichment_feedback_reason::none:return "none";case native_enrichment_feedback_reason::off:return "off";
    case native_enrichment_feedback_reason::observe:return "observe";case native_enrichment_feedback_reason::stale:return "stale";
    case native_enrichment_feedback_reason::unknown:return "unknown";case native_enrichment_feedback_reason::measured_pressure:return "measured_pressure";
    case native_enrichment_feedback_reason::censored_pressure:return "censored_pressure";case native_enrichment_feedback_reason::predicted_pressure:return "predicted_pressure";
    case native_enrichment_feedback_reason::neutral_exploration:return "neutral_exploration";case native_enrichment_feedback_reason::neutral_defer:return "neutral_defer";
    case native_enrichment_feedback_reason::propagated_response:return "propagated_response";
    case native_enrichment_feedback_reason::parent_context:return "parent_context";}return "invalid";
}
bool policy_row(FILE* output,const char* name,const native_enrichment_admission_policy& p,bool available) noexcept {
  const auto& f=p.feedback;const auto& c=f.checkpoint;ogi::io::stdio_row row{output};
  if(!row.begin("merger_enrich_policy",name)||fprintf(output," scope=invocation_captured_policy global_feedback=%s checkpoint_update=%s checkpoint_fallback=%s",
      feedback_mode(f.mode),update_mode(f.update),fallback_mode(c.fallback))<0)return false;
  const field cells[]{
    {"policy_available",available},{"round_limit",p.max_rounds},{"neutral_round_limit",p.max_neutral_rounds},
    {"eager_reference",p.round.eager_reference},{"seed",p.round.context.seed},{"response_diversity",p.round.response_diversity},
    {"target_min_leaves",p.round.targets.min_leaves},{"target_max_leaves",p.round.targets.max_leaves},
    {"selection_max_selected",p.round.selection.max_selected},{"explore_first",p.round.selection.explore_first},{"outcomes",p.round.context.outcomes.max_count},
    {"checkpoint_work_limit",c.max_work},{"total_work_limit",f.max_total_work},{"checkpoint_limit",f.max_checkpoints},{"every_rounds",f.every_rounds},
    {"owner_limit_bytes",c.chart_bytes},{"role_limit_bytes",c.role_bytes},{"raw_limit_bytes",c.retained_bytes},{"aggregate_limit_bytes",c.aggregate_bytes},
    {"chart_work_limit",c.chart.max_work},{"chart_state_limit",c.chart.max_states},{"chart_combination_limit",c.chart.max_combinations},
    {"chart_pattern_limit",c.chart.max_patterns},{"chart_node_limit",c.chart.max_nodes},{"chart_edge_limit",c.chart.max_edges},
    {"chart_first_parse_seed_requested",c.chart.first_parse_seed},{"chart_singleton_reuse_requested",c.chart.singleton_reuse},
    {"chart_unit_reductions_requested",c.chart.unit_reductions},
    {"chart_relaxation_requested",c.chart.relaxation},{"source_snapshot_limit_bytes",c.source_snapshot_bytes},
    {"session_call_limit",c.max_session_calls},{"session_work_limit",c.session_max_work},
    {"extension_node_limit",c.extension.max_nodes},{"extension_edge_limit",c.extension.max_edges},{"extension_work_limit",c.extension.max_work},
    {"assignment_work_limit",c.assignment.max_node_site_work},{"publication_work_limit",c.publication_work},
    {"emission_work_limit",c.emission_work},{"map_work_limit",c.map_work},{"work_soft_limit",f.work_soft_limit},{"peak_soft_limit",f.peak_soft_limit},
    {"pressure_max_selected",f.pressure_max_selected},{"pressure_max_outcomes",f.pressure_max_outcomes},
    {"neutral_exploration_limit",f.neutral_exploration_rounds},
    {"response_enabled",c.response.enabled},{"response_effective",f.mode!=native_enrichment_feedback_mode::off&&f.max_checkpoints&&f.max_total_work&&c.response.enabled},
    {"parent_context_enabled",f.parent_context.enabled},{"parent_context_effective",parent_context_effective(p)},
    {"parent_context_max_requests",f.parent_context.max_requests},{"parent_context_max_leaves",f.parent_context.max_parent_leaves},
    {"response_prime_baseline",c.response.prime_baseline},{"response_max_roots",c.response.max_roots},{"response_max_slots",c.response.max_slots},
    {"response_max_hops",c.response.max_hops},{"response_max_branches",c.response.max_branches},{"response_max_observations",c.response.max_observations},
    {"response_max_rows",c.response.max_rows},{"response_max_patterns",c.response.max_patterns},{"response_max_cells",c.response.max_cells},
    {"response_max_bytes",c.response.max_bytes},{"response_max_work",c.response.max_work},{"response_exploration_slots",c.response.exploration_slots}
  };
  return fields(row,cells,sizeof(cells)/sizeof(*cells));
}
const char* parent_eligibility(native_chart_part_parent_eligibility eligibility) noexcept {
  switch(eligibility){
    case native_chart_part_parent_eligibility::eligible:return "eligible";
    case native_chart_part_parent_eligibility::invalid_coordinate:return "invalid_coordinate";
    case native_chart_part_parent_eligibility::not_edge:return "not_edge";
    case native_chart_part_parent_eligibility::parent_kind:return "parent_kind";
    case native_chart_part_parent_eligibility::sibling_groups:return "sibling_groups";
    case native_chart_part_parent_eligibility::not_nested:return "not_nested";
    case native_chart_part_parent_eligibility::leaf_cap:return "leaf_cap";
    case native_chart_part_parent_eligibility::duplicate_parent:return "duplicate_parent";
    case native_chart_part_parent_eligibility::prefix_cap:return "prefix_cap";
    case native_chart_part_parent_eligibility::no_ordinary_prefix:return "no_ordinary_prefix";
  }return "invalid";
}
bool proposal_row(FILE* output,const char* name,const native_enrichment_admission_trial& t,bool consistent) noexcept {
  const bool global_consistent=consistent&&!semantic_error(t.feedback.problem.code)&&!semantic_error(t.feedback.publication_error.code)&&
    t.feedback.status!=native_enrichment_checkpoint_status::invalid;
  ogi::io::stdio_row row{output};if(!row.begin("merger_enrich_proposal",name)||
      fprintf(output," scope=applied_trial_proposal_policy")<0)return false;
  const field cells[]{
    {"ordinal",t.ordinal},{"candidate_generation",t.candidate_generation},{"seed",t.seed},{"attempted",t.attempted},
    {"effective_selected",t.effective_selected},{"effective_outcomes",t.effective_outcomes},{"effective_explore_first",t.effective_explore_first},{"before_best",t.before_best},
    {"proposal_total_available",consistent&&t.checkpoint_available},{"proposal_best",t.proposal_best},{"proposal_actual_ua",t.proposal_actual_ua},
    {"proposal_gain",t.proposal_gain},{"candidate_best",t.candidate_best},{"candidate_actual_ua",t.actual_ua},
    {"feedback_witness_selected",t.feedback_witness_selected},{"feedback_chart_gain_available",global_consistent&&t.feedback_chart_gain_available},
    {"additional_chart_gain",t.additional_chart_gain},{"feedback_exact_nonwinner",global_consistent&&t.feedback_exact_nonwinner},
    {"source_nodes",t.source_nodes},{"source_edges",t.source_edges},{"candidate_nodes",t.candidate_nodes},{"candidate_edges",t.candidate_edges},
    {"round_metered_work",t.metered_work},{"feedback_metered_work",t.feedback_attempted?t.feedback.metered_work:0},{"round_complete",t.round_complete},
    {"family_admitted",t.family_admitted},{"best_retained",t.best_retained},
    {"parent_requested",t.parent_requested},{"parent_target_count",t.parent_target_count},{"parent_selection_complete",t.parent_selection_complete},
    {"parent_selected_root_bits",t.parent_selected_root_bits},{"parent_focused_root_bits",t.parent_focused_root_bits},
    {"parent_searched_root_bits",t.parent_searched_root_bits},{"parent_completed_root_bits",t.parent_completed_root_bits}
  };
  if(!fields(row,cells,sizeof(cells)/sizeof(*cells))||t.parent_requested>native_chart_part_parent_capacity||
     t.parent_target_count>native_chart_part_capacity)return false;
  const bool ids_available=consistent&&t.parent_selection_complete;
  for(uint64_t i=0;i<t.parent_requested;++i){const auto& r=t.parent_requests[i];ogi::io::stdio_row request{output};
    if(!request.begin("merger_enrich_trial_parent_request",name)||
       fprintf(output," scope=historical_producer_input eligibility=%s",parent_eligibility(r.eligibility))<0)return false;
    const field values[]{{"ordinal",t.ordinal},{"request",i},{"trigger_child",r.request.child},{"source_parent",r.request.parent},
      {"trigger_clade",r.request.clade},{"trigger_slot",r.request.trigger_slot},{"leaves",r.leaves},
      {"eligible",r.eligible},{"in_prefix",r.in_prefix},{"child_band_bypassed",r.child_band_bypassed},{"selection_complete",ids_available}};
    if(!fields(request,values,sizeof(values)/sizeof(*values)))return false;
  }
  for(uint64_t i=0;i<t.parent_target_count;++i){const auto& r=t.parent_targets[i];ogi::io::stdio_row target{output};
    if(r.selection_index>=native_chart_part_capacity||!target.begin("merger_enrich_trial_parent_target",name)||
       fprintf(output," scope=historical_producer_input root_bits_scope=invocation_selected_root_order")<0)return false;
    const field values[]{{"ordinal",t.ordinal},{"target",i},{"selection_index",r.selection_index},{"source_root",r.source_root},
      {"original_w_carrier",r.original_w_carrier},{"trigger_child",r.trigger_child},{"trigger_clade",r.trigger_clade},{"trigger_slot",r.trigger_slot},
      {"focused",r.focused},{"region_attempted",r.region_attempted},{"search_attempted",r.search_attempted},
      {"search_prepared",r.search_prepared},{"search_started",r.search_started},{"search_completed",r.search_completed},
      {"starts",r.starts},{"trials",r.trials},{"ids_available",ids_available}};
    if(!fields(target,values,sizeof(values)/sizeof(*values)))return false;
  }
  return true;
}
bool checkpoint_budget_row(FILE* output,const char* name,uint64_t ordinal,const char* role,
    const native_enrichment_feedback_budget& b,bool history=false) noexcept {
  ogi::io::stdio_row row{output};if(!row.begin("merger_enrich_global_budget",name)||fprintf(output," role=%s scope=%s",role,
      history?"provider_lifetime_history":"checkpoint_invocation_provider_charge")<0)return false;
  const field cells[]{{"ordinal",ordinal},{"limit_bytes",b.limit_bytes},{"current_bytes",b.current_bytes},{"peak_bytes",b.peak_bytes},
    {"scratch_peak_bytes",b.scratch_peak_bytes},{"copy_bytes",b.copy_bytes},{"allocations",b.allocations}};
  return fields(row,cells,sizeof(cells)/sizeof(*cells));
}
bool checkpoint_session_row(FILE* output,const char* name,const resident_merger_enrichment_report& r) noexcept {
  const auto& s=r.checkpoint_session;ogi::io::stdio_row row{output};
  if(!row.begin("merger_enrich_session",name)||fprintf(output," scope=merger_retained_checkpoint_history")<0)return false;
  const field cells[]{
    {"observed",r.checkpoint_session_observed},{"active",s.active},{"created",r.checkpoint_session_created},
    {"supplied",r.checkpoint_session_supplied},{"calls_before",r.checkpoint_calls_before},{"work_before",r.checkpoint_work_before},
    {"generation_before",r.checkpoint_generation_before},{"calls",s.calls},{"lifetime_work",s.lifetime_work},{"retained_generation",s.generation},
    {"reserved_bytes",s.reserved_bytes},{"owned_bytes",s.owned_bytes},{"peak_bytes",s.peak_bytes},
    {"has_source",s.has_source},{"current_source_ready",s.current_source_ready},{"owner_exhausted",s.owner_exhausted},
    {"session_call_limit",s.policy.max_session_calls},{"session_work_limit",s.policy.session_max_work},
    {"source_snapshot_limit_bytes",s.policy.source_snapshot_bytes},{"chart_work_limit",s.policy.chart.max_work},
    {"chart_state_limit",s.policy.chart.max_states},{"chart_combination_limit",s.policy.chart.max_combinations}
  };
  return fields(row,cells,sizeof(cells)/sizeof(*cells));
}
bool response_rows(FILE* output,const char* name,uint64_t ordinal,const native_enrichment_response_report& r,bool valid,bool prime=false) noexcept {
  ogi::io::stdio_row row{output};if(!row.begin("merger_enrich_response",name)||fprintf(output," scope=historical_checkpoint_functions whole_score_authority=none request_root_bits_scope=historical_invocation_selected_root_order")<0)return false;
  const field values[]{{"ordinal",ordinal},{"baseline_prime",prime},{"attempted",r.attempted},
    {"available",valid&&r.available},{"complete",valid&&r.complete},{"baseline_available",valid&&r.baseline_available},
    {"source_bound",valid&&r.source_bound},{"pattern_bound",valid&&r.pattern_bound},{"owner_revision",r.owner_revision},
    {"requested_roots",r.requested_roots},{"slots",r.slots},{"observations",r.observations},{"paths",r.paths},
    {"visited_nodes",r.visited_nodes},{"maximum_hops",r.maximum_hops},{"before_rows",r.before_rows},{"after_rows",r.after_rows},
    {"new_profiles",r.new_profiles},{"cheaper_profiles",r.cheaper_profiles},{"propagated_slots",r.propagated_slots},
    {"blocked_parents",r.blocked_parents},{"preferences",r.preferences},{"stored_cells",r.stored_cells},
    {"inspected_cells",r.inspected_cells},{"work",r.work},{"bytes",r.bytes},{"capped",r.capped},{"cancelled",r.cancelled},
    {"code",uint64_t(r.problem.code)},{"offset",r.problem.offset}};
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  if(r.requested_roots>native_enrichment_response_root_capacity||r.slots>native_enrichment_response_slot_capacity||
     r.observations>native_enrichment_response_observation_capacity||r.preferences>native_enrichment_response_preference_capacity)return false;
  for(uint64_t i=0;i<r.slots;++i){const auto& v=r.slot[i];ogi::io::stdio_row x{output};if(!x.begin("merger_enrich_response_slot",name))return false;
    const field f[]{{"ordinal",ordinal},{"slot",i},{"source_root",v.source_root},{"parent",v.parent},{"clade",v.clade},{"request_root_bits",v.request_root_bits},
      {"complete",valid&&v.complete},{"propagated",valid&&v.propagated},{"path_capped",v.path_capped},{"hops",v.hops},{"paths",v.paths},{"observations",v.observations},
      {"port_available",valid&&v.slot.available},{"port_changed",valid&&v.slot.changed},{"port_new_function",valid&&v.slot.new_function},
      {"port_before_rows",v.slot.before_rows},{"port_after_rows",v.slot.after_rows},{"port_new_profiles",v.slot.new_profiles},{"port_cheaper_profiles",v.slot.cheaper_profiles},{"port_maximum_decrease",v.slot.maximum_decrease},
      {"parent_available",valid&&v.parent_function.available},{"parent_changed",valid&&v.parent_function.changed},{"parent_new_function",valid&&v.parent_function.new_function},
      {"parent_before_rows",v.parent_function.before_rows},{"parent_after_rows",v.parent_function.after_rows},{"parent_new_profiles",v.parent_function.new_profiles},{"parent_cheaper_profiles",v.parent_function.cheaper_profiles},{"parent_maximum_decrease",v.parent_function.maximum_decrease},
      {"ancestor_changes",v.ancestor_changes},{"ancestor_new_profiles",v.ancestor_new_profiles},{"ancestor_cheaper_profiles",v.ancestor_cheaper_profiles},{"deepest_changed",v.deepest_changed}};
    if(!fields(x,f,sizeof(f)/sizeof(*f)))return false;}
  for(uint64_t i=0;i<r.observations;++i){const auto& v=r.observation[i];ogi::io::stdio_row x{output};if(!x.begin("merger_enrich_response_observation",name))return false;
    const field f[]{{"ordinal",ordinal},{"observation",i},{"kind",uint64_t(v.kind)},{"slot",v.slot},{"source_node",v.source_node},{"clade",v.clade},{"depth",v.depth},{"previous",v.previous},
      {"available",valid&&v.function.available},{"changed",valid&&v.function.changed},{"new_function",valid&&v.function.new_function},
      {"before_rows",v.function.before_rows},{"after_rows",v.function.after_rows},{"new_profiles",v.function.new_profiles},{"cheaper_profiles",v.function.cheaper_profiles},{"maximum_decrease",v.function.maximum_decrease}};
    if(!fields(x,f,sizeof(f)/sizeof(*f)))return false;}
  for(uint64_t i=0;i<r.preferences;++i){const auto& v=r.preference[i];ogi::io::stdio_row x{output};if(!x.begin("merger_enrich_response_preference",name))return false;
    const field f[]{{"ordinal",ordinal},{"preference",i},{"source_root",v.source_root},{"parent_changes",v.parent_changes},{"ancestor_changes",v.ancestor_changes},{"new_profiles",v.new_profiles},{"cheaper_profiles",v.cheaper_profiles},{"maximum_decrease",v.maximum_decrease}};
    if(!fields(x,f,sizeof(f)/sizeof(*f)))return false;}
  return true;
}
bool checkpoint_row(FILE* output,const char* name,const native_enrichment_admission_trial& t,
    const dag_fitch_chart_limits& requested,bool consistent) noexcept {
  const auto& c=t.feedback;
  const bool valid=consistent&&!semantic_error(c.problem.code)&&!semantic_error(c.publication_error.code)&&
    c.status!=native_enrichment_checkpoint_status::invalid;
  const bool current=t.feedback_attempted&&c.attempted&&c.generation==t.candidate_generation&&
    c.source_nodes==t.candidate_nodes&&c.source_edges==t.candidate_edges;
  const bool value=valid&&c.family_value_available,exact=value&&c.family_value_exact;
  const bool whole=valid&&c.published&&c.whole_verified&&c.family_member_verified;
  const bool provider_history=c.route==native_enrichment_checkpoint_route::retained_initialize||
    c.route==native_enrichment_checkpoint_route::retained_repair||c.route==native_enrichment_checkpoint_route::retained_unchanged||
    c.route==native_enrichment_checkpoint_route::retained_refused;
  const bool copy_history=provider_history||c.route==native_enrichment_checkpoint_route::cold_fallback;
  ogi::io::stdio_row row{output};
  if(!row.begin("merger_enrich_global",name)||fprintf(output,
      " scope=checkpoint_actual_whole_source generation_scope=call_local_tag publication_scope=historical_native_checkpoint status=%s stage=%s cost_scope=%s route=%s private_copy_scope=%s",
      checkpoint_status(c.status),checkpoint_stage(c.stage),valid&&c.cost_complete?"complete_checkpoint":c.attempted?"censored_prefix":"unavailable",checkpoint_route(c.route),
      copy_history?"provider_lifetime_history":"checkpoint_invocation_provider_charge")<0||
      !detail::chart_seed_fields(row,requested,c.chart,"chart_",valid&&c.current_source_ready))return false;
  const field cells[]{
    {"ordinal",t.ordinal},{"candidate_generation",t.candidate_generation},{"generation",c.generation},{"current_candidate",current},
    {"retained_generation",c.retained_generation},{"chart_work_delta",c.chart_work_delta},
    {"lifetime_work",c.lifetime_work},{"session_calls",c.session_calls},{"snapshot_copy_bytes",c.snapshot_copy_bytes},
    {"current_source_ready",c.current_source_ready},{"repair_ready",c.repair_ready},{"reused_frontiers",c.reused_frontiers},
    {"incremental_accepted",c.incremental_accepted},{"cold_fallback_used",c.cold_fallback_used},{"owner_exhausted",c.owner_exhausted},
    {"scheduled",t.feedback_scheduled},{"attempted",t.feedback_attempted},{"report_attempted",c.attempted},
    {"budget_refused",t.feedback_budget_refused},{"uninformative_skipped",t.feedback_uninformative_skipped},
    {"source_nodes",c.source_nodes},{"source_edges",c.source_edges},{"source_columns",c.source_columns},
    {"source_leaves_available",c.price_complete},{"source_leaves",c.price.leaves},{"proposal_union_complete",t.union_complete},
    {"family_value_available",value},{"family_value_exact",exact},{"family_value",c.chart.best_score},
    {"current_candidate_value_available",current&&value},{"family_lower_bound_available",valid&&c.family_lower_bound_available},
    {"family_lower_bound",c.chart.lower_bound},{"relaxed_lower_bound",c.chart.relaxed_lower_bound},
    {"published",c.published},{"whole_total_available",whole},{"whole_verified",valid&&c.whole_verified},
    {"family_member_verified",valid&&c.family_member_verified},{"whole_total",c.whole_total},{"actual_ua",c.actual_ua},
    {"feedback_witness_selected",t.feedback_witness_selected},{"exact_nonwinner",current&&exact&&t.feedback_exact_nonwinner},
    {"price_complete",c.price_complete},{"frontiers_complete",c.frontiers_complete},{"cost_complete",valid&&c.cost_complete},{"censored",c.censored},{"cancelled",c.cancelled},
    {"frontier_inspection_complete",c.frontiers.completed},{"all_nonua_frontiers_complete",c.frontiers.all_nonua_frontiers_complete},
    {"chart_initialized",c.chart.initialized},{"chart_completed",c.chart.completed},{"chart_optimal",c.chart.optimal},{"chart_witness_available",c.chart.witness_available},
    {"chart_patterns",c.chart.patterns},{"chart_states",c.chart.states},{"chart_combinations",c.chart.combinations},{"chart_profile_basis",c.chart.profile_basis},
    {"chart_phase",uint64_t(c.chart.phase)},{"chart_terminal",c.chart.terminal},{"chart_paused",c.chart.paused},{"chart_quota_reached",c.chart.quota_reached},
    {"chart_preparation_work",c.chart.preparation_work},{"chart_search_work",c.chart.search_work},
    {"chart_seed_work",c.chart.seed_work},{"chart_bound_work",c.chart.bound_work},{"chart_frontier_work",c.chart.frontier_work},
    {"chart_seeded_nodes",c.chart.seeded_nodes},{"chart_completed_nodes",c.chart.completed_nodes},
    {"chart_profile_bytes",c.chart.profile_bytes},{"chart_backpointer_bytes",c.chart.backpointer_bytes},
    {"frontier_rows",c.frontiers.frontier_rows},{"max_frontier_rows",c.frontiers.max_frontier_rows},
    {"frontier_complete_nodes",c.frontiers.complete_nodes},{"frontier_unstarted_nodes",c.frontiers.unstarted_nodes},
    {"price_work",c.price.work},{"chart_work",c.chart.work},{"chart_materialization_work",c.chart.materialization_work},
    {"frontier_work",c.frontiers.work},{"map_work",c.map_work},{"publication_work",c.publication_work},{"metered_work",c.metered_work},
    {"new_metered_work",t.feedback_attempted?c.metered_work:0},
    {"assignment_node_site_cells",c.assignment.node_site_cells},{"assignment_edge_site_cells",c.assignment.edge_site_cells},
    {"verification_node_site_cells",c.verification.node_site_cells},{"verification_edge_site_cells",c.verification.edge_site_cells},
    {"preparation_ns",c.preparation_ns},{"solve_ns",c.solve_ns},{"emission_ns",c.emission_ns},{"embedding_ns",c.embedding_ns},
    {"publication_ns",c.publication_ns},{"assignment_ns",c.assignment.total_ns},{"verification_ns",c.verification.total_ns},{"map_ns",c.map_ns},{"total_ns",c.total_ns},
    {"reserved_bytes",c.reserved_bytes},{"private_peak_bytes_upper",c.private_peak_bytes},{"private_copy_bytes",c.private_copy_bytes},
    {"source_provider_current_bytes",c.source_provider_current_bytes},{"source_provider_peak_bytes",c.source_provider_peak_bytes},
    {"caller_held_bytes_known",c.caller_held_bytes_known},{"caller_held_bytes",c.caller_held_bytes},
    {"coexistence_peak_available",c.caller_held_bytes_known},{"coexistence_observed_peak_bytes",c.coexistence_observed_peak_bytes},
    {"copy_counter_saturated",c.copy_counter_saturated},{"code",uint64_t(c.problem.code)},{"offset",c.problem.offset},
    {"publication_code",uint64_t(c.publication_error.code)},{"publication_offset",c.publication_error.offset},
    {"published_family_optimum_available",0},{"unrestricted_optimum_claim",0}
  };
  if(!fields(row,cells,sizeof(cells)/sizeof(*cells)))return false;
  return response_rows(output,name,t.ordinal,c.response,valid)&&checkpoint_budget_row(output,name,t.ordinal,"owner",c.owner,provider_history)&&checkpoint_budget_row(output,name,t.ordinal,"scratch",c.scratch,provider_history)&&
    checkpoint_budget_row(output,name,t.ordinal,"working",c.working,provider_history)&&checkpoint_budget_row(output,name,t.ordinal,"raw",c.raw,provider_history)&&
    checkpoint_budget_row(output,name,t.ordinal,"output",c.output,true);
}
bool feedback_row(FILE* output,const char* name,const native_enrichment_admission_trial& t,
    native_enrichment_feedback_mode mode,bool consistent) noexcept {
  const auto& d=t.feedback_decision;ogi::io::stdio_row row{output};
  const bool valid=consistent&&!semantic_error(t.feedback.problem.code)&&!semantic_error(t.feedback.publication_error.code)&&
    t.feedback_policy_error.code==errc::none;
  if(!row.begin("merger_enrich_feedback",name)||fprintf(output," scope=next_policy_heuristic estimated_peak_basis=checkpoint_private_provider_high_water mode=%s reason=%s",
      feedback_mode(mode),feedback_reason(d.reason))<0)return false;
  const field cells[]{
    {"ordinal",t.ordinal},{"candidate_generation",t.candidate_generation},{"observation_generation",d.generation},
    {"current",valid&&d.current},{"cost_available",valid&&d.cost_available},{"estimate_available",valid&&d.estimate_available},{"estimate_uncertain",d.estimate_uncertain},
    {"estimated_work",d.estimated_work},{"estimated_peak_bytes",d.estimated_peak_bytes},{"pressure",d.pressure},{"steered",d.steered},
    {"next_selected",d.next_selected},{"next_outcomes",d.next_outcomes},{"next_seed",d.next_seed},{"next_explore_first",d.next_explore_first},
    {"defer_neutral",d.defer_neutral},{"spend_neutral_exploration",d.spend_neutral_exploration},
    {"response_available",valid&&d.response_available},{"response_preferred",valid&&d.response_preferred},
    {"response_preferences",d.preferences.count},{"response_exploration_slots",d.preferences.exploration_slots},
    {"parent_context_available",valid&&d.parent_context_available},{"parent_context_planned",valid&&d.parent_context_planned},
    {"parent_suggested",d.parent_suggested},{"parent_suggestions_omitted",d.parent_suggestions_omitted},{"parent_duplicates",d.parent_duplicates},
    {"parent_requests",d.preferences.parent_count},{"parent_max_leaves",d.preferences.max_parent_leaves},
    {"policy_code",uint64_t(t.feedback_policy_error.code)},{"policy_offset",t.feedback_policy_error.offset},
    {"policy_fallback",t.feedback_policy_error.code==errc::overflow},
    {"scheduled",t.feedback_scheduled},{"attempted",t.feedback_attempted},{"budget_refused",t.feedback_budget_refused},
    {"uninformative_skipped",t.feedback_uninformative_skipped},{"score_bound_available",0}
  };
  if(!fields(row,cells,sizeof(cells)/sizeof(*cells))||d.preferences.count>native_chart_part_capacity||
     d.preferences.parent_count>native_chart_part_parent_capacity||d.parent_suggested>native_chart_part_parent_capacity)return false;
  for(uint64_t i=0;i<d.parent_suggested;++i){const auto& request=d.parent_suggestions[i];ogi::io::stdio_row parent{output};
    if(!parent.begin("merger_enrich_parent_suggestion",name))return false;
    const field values[]{{"ordinal",t.ordinal},{"request",i},{"trigger_child",request.child},{"source_parent",request.parent},
      {"trigger_clade",request.clade},{"trigger_slot",request.trigger_slot},
      {"available",valid&&d.parent_context_available},{"planned",valid&&d.parent_context_planned}};
    if(!fields(parent,values,sizeof(values)/sizeof(*values)))return false;
  }
  for(uint64_t i=0;i<d.preferences.count;++i){ogi::io::stdio_row root{output};
    if(!root.begin("merger_enrich_feedback_root",name))return false;
    const field values[]{{"ordinal",t.ordinal},{"preference",i},{"source_root",d.preferences.roots[i]},
      {"available",valid&&d.response_available},{"preferred",valid&&d.response_preferred}};
    if(!fields(root,values,sizeof(values)/sizeof(*values)))return false;
  }
  return true;
}
}
bool write_merger_enrichment_response(FILE* output,const char* family_name,const char* best_name,
    const resident_merger_enrichment_report& r,bool accepted,const error& problem) noexcept {
  const auto& a=r.admission;const auto& p=a.last_round;const auto& producer=r.producer;const auto& k=r.keeper;
  const auto& feedback=r.policy.feedback;const auto& checkpoint=feedback.checkpoint;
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
    " best=%s stop=%s global_feedback=%s family_scope=retained_admitted_native_grammar last_round_scope=last_attempted_candidate global_best_scope=checked_observations keeper_budget_scope=producer_capture_history snapshot_budget_scope=handoff_history",
    best_name,stop_name(a.stop),feedback_mode(feedback.mode))<0)return false;
  if(r.producer_policy.productive.edit_mode==radius_spr_edit_mode::grammar&&fprintf(output,
      " productive_engine=grammar productive_grammar_trials=%llu productive_grammar_commits=%llu productive_grammar_neutral_commits=%llu",
      static_cast<unsigned long long>(producer.productive.spent.grammar_trials),
      static_cast<unsigned long long>(producer.productive.spent.grammar_commits),
      static_cast<unsigned long long>(producer.productive.spent.grammar_neutral_commits))<0)return false;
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
    {"feedback_attempts",a.feedback_attempts},{"feedback_metered_work",a.feedback_metered_work},{"feedback_budget_refusals",a.feedback_budget_refusals},
    {"feedback_uninformative_skips",a.feedback_uninformative_skips},{"feedback_neutral_explorations",a.feedback_neutral_explorations},
    {"feedback_response_enabled",checkpoint.response.enabled},
    {"feedback_parent_context_enabled",feedback.parent_context.enabled},{"feedback_parent_context_effective",parent_context_effective(r.policy)},
    {"feedback_parent_context_max_requests",feedback.parent_context.max_requests},{"feedback_parent_context_max_leaves",feedback.parent_context.max_parent_leaves},
    {"feedback_baseline_attempted",a.feedback_baseline_attempted},
    {"feedback_baseline_report_attempted",a.feedback_baseline.attempted},{"feedback_baseline_metered_work",a.feedback_baseline.metered_work},
    {"feedback_baseline_status",uint64_t(a.feedback_baseline.status)},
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
    {"feedback_checkpoint_work_limit",checkpoint.max_work},{"feedback_total_work_limit",feedback.max_total_work},
    {"feedback_checkpoint_limit",feedback.max_checkpoints},{"feedback_every_rounds",feedback.every_rounds},
    {"feedback_owner_limit_bytes",checkpoint.chart_bytes},{"feedback_role_limit_bytes",checkpoint.role_bytes},{"feedback_raw_limit_bytes",checkpoint.retained_bytes},
    {"feedback_aggregate_limit_bytes",checkpoint.aggregate_bytes},{"feedback_chart_work_limit",checkpoint.chart.max_work},
    {"feedback_chart_state_limit",checkpoint.chart.max_states},{"feedback_chart_combination_limit",checkpoint.chart.max_combinations},
    {"feedback_chart_pattern_limit",checkpoint.chart.max_patterns},{"feedback_chart_node_limit",checkpoint.chart.max_nodes},{"feedback_chart_edge_limit",checkpoint.chart.max_edges},
    {"feedback_assignment_work_limit",checkpoint.assignment.max_node_site_work},{"feedback_publication_work_limit",checkpoint.publication_work},
    {"feedback_emission_work_limit",checkpoint.emission_work},{"feedback_map_work_limit",checkpoint.map_work},
    {"feedback_work_soft_limit",feedback.work_soft_limit},{"feedback_peak_soft_limit",feedback.peak_soft_limit},
    {"feedback_pressure_max_selected",feedback.pressure_max_selected},{"feedback_pressure_max_outcomes",feedback.pressure_max_outcomes},
    {"feedback_neutral_exploration_limit",feedback.neutral_exploration_rounds},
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
  if(!policy_row(output,family_name,r.policy,r.attempted))return false;
  if(!checkpoint_session_row(output,family_name,r))return false;
  if(a.feedback_baseline_attempted||a.feedback_baseline.attempted){const auto& b=a.feedback_baseline;
    ogi::io::stdio_row prime{output};if(!prime.begin("merger_enrich_baseline",family_name)||
      fprintf(output," scope=bounded_score_only_feedback_prime status=%s route=%s",checkpoint_status(b.status),checkpoint_route(b.route))<0)return false;
    const field f[]{{"attempted",a.feedback_baseline_attempted},{"report_attempted",b.attempted},{"generation",b.generation},
      {"current_source_ready",b.current_source_ready},{"family_value_available",consistent&&b.family_value_available},
      {"family_value_exact",consistent&&b.family_value_exact},{"family_value",b.chart.best_score},
      {"metered_work",b.metered_work},{"reserved_bytes",b.reserved_bytes},{"published",b.published},{"whole_verified",b.whole_verified},
      {"private_copy_bytes",b.private_copy_bytes},{"private_peak_bytes_upper",b.private_peak_bytes},
      {"chart_work_delta",b.chart_work_delta},{"session_calls",b.session_calls},
      {"code",uint64_t(b.problem.code)},{"offset",b.problem.offset}};
    if(!fields(prime,f,sizeof(f)/sizeof(*f))||!response_rows(output,family_name,__UINT64_MAX__,b.response,
        consistent&&!semantic_error(b.problem.code)&&b.status!=native_enrichment_checkpoint_status::invalid,true))return false;
  }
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
    if(!proposal_row(output,family_name,t,consistent))return false;
    if(feedback.mode!=native_enrichment_feedback_mode::off){
      if((t.feedback_scheduled||t.feedback_attempted||t.feedback.attempted)&&!checkpoint_row(output,family_name,t,checkpoint.chart,consistent))return false;
      if(!feedback_row(output,family_name,t,feedback.mode,consistent))return false;
    }
  }
  constexpr retained_enrichment_response_names retained_names{
    "merger_enrich_retained","merger_enrich_selection_attempt","merger_enrich_retained_region","merger_enrich_retained_start","last_attempted_candidate","merger_enrich_parent_request"};
  auto retained_policy=r.policy.round;
  if(p.retained_path&&a.rounds_attempted&&a.rounds_attempted<=native_enrichment_max_rounds){
    const auto index=a.rounds_attempted-1;const auto& trial=a.trials[index];
    if(trial.attempted&&trial.ordinal==index){
      retained_policy.context.seed=trial.seed;retained_policy.selection.max_selected=trial.effective_selected;
      retained_policy.selection.explore_first=trial.effective_explore_first;
      retained_policy.selection.preferences.max_parent_leaves=r.policy.feedback.parent_context.max_parent_leaves;
      retained_policy.context.outcomes.max_count=trial.effective_outcomes;error capture_problem{};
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
