#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_native_enrichment.hpp>
#include <ogi_phylo/native_enrichment_admission.hpp>
#include "larch3_workspace_detail.hpp"
#include "staged_graph_output.hpp"
#include <string.h>

namespace ogi_phylo::larch3 {
namespace {
native_dag_chart_budget observed(const memory_budget& b) noexcept {
  return {b.limit(),b.current(),b.peak(),b.scratch_peak(),b.allocation_count(),b.tracked_copy_bytes()};
}
void observe_output(void* context,detail::staged_graph_observation phase,const memory_budget& b) noexcept {
  auto& out=*static_cast<native_dag_chart_budget*>(context);
  if(phase==detail::staged_graph_observation::after_graph_cleanup)out.current_bytes=b.current();
  else out=observed(b);
}
bool positive_finite(uint64_t n) noexcept {return n&&n!=__UINT64_MAX__;}
bool narrow(uint64_t& value,uint64_t ceiling,error& err) noexcept {
  if(!positive_finite(value)||!positive_finite(ceiling))
    return fail(err,errc::invalid_graph,0,"enrichment bounds must be positive finite values");
  if(value>ceiling)value=ceiling;return true;
}
void narrow_chart_controls(dag_fitch_chart_limits& value,const dag_fitch_chart_limits& ceiling) noexcept {
  value.first_parse_seed=value.first_parse_seed&&ceiling.first_parse_seed;
  value.singleton_reuse=value.singleton_reuse&&ceiling.singleton_reuse;
  value.unit_reductions=value.unit_reductions&&ceiling.unit_reductions;
  value.relaxation=value.relaxation&&ceiling.relaxation;
}
bool narrow_chart(dag_fitch_chart_limits& value,const dag_fitch_chart_limits& ceiling,
                  uint64_t nodes,uint64_t edges,ogi::stop_token stop,error& err) noexcept {
  narrow_chart_controls(value,ceiling);
  if(value.cancellation.stop_possible()&&value.cancellation!=stop)
    return fail(err,errc::invalid_graph,0,"enrichment and workspace cancellation must use the same token");
  value.cancellation={};
  return narrow(value.max_work,ceiling.max_work,err)&&narrow(value.max_combinations,ceiling.max_combinations,err)&&
    narrow(value.max_states,ceiling.max_states,err)&&narrow(value.max_patterns,ceiling.max_patterns,err)&&
    narrow(value.max_nodes,ceiling.max_nodes,err)&&narrow(value.max_nodes,nodes,err)&&
    narrow(value.max_edges,ceiling.max_edges,err)&&narrow(value.max_edges,edges,err);
}
bool narrow_assignment(fitch_options& value,const workspace_options& ceiling,error& err) noexcept {
  if(!narrow(value.tile_sites,ceiling.tile_sites,err)||!narrow(value.max_active_sites,ceiling.max_active_sites,err)||
     !narrow(value.max_node_site_work,ceiling.max_node_site_work,err))return false;
  value.genome_access=ceiling.genome_access;value.emission=ceiling.emission;
  if(value.max_journal_entries>ceiling.max_journal_entries)value.max_journal_entries=ceiling.max_journal_entries;
  return true;
}
bool narrow_outcomes(native_context_outcome_limits& value,const workspace_options& ceiling,error& err) noexcept {
  return value.max_count<=1||(narrow(value.max_bytes,ceiling.working_bytes,err)&&
    narrow(value.max_work,ceiling.native_chart.limits.max_work,err));
}
bool narrow_retained(native_enrichment_round_policy& policy,const workspace_options& ceiling,error& err) noexcept {
  auto& selection=policy.selection;auto& candidates=selection.candidates;auto& extraction=selection.extraction;
  if(!narrow(policy.role_bytes,ceiling.controller_bytes,err)||!narrow(policy.role_bytes,ceiling.score_bytes,err)||
     !narrow(policy.role_bytes,ceiling.working_bytes,err)||!narrow(policy.merge_bytes,ceiling.merge_bytes,err)||
     !narrow(policy.retained_frame_bytes,ceiling.working_bytes,err)||!narrow(policy.retained_frame_bytes,ceiling.output_bytes,err)||
     !narrow(policy.retained_check_work,ceiling.max_node_site_work,err)||
     !narrow_assignment(policy.assignment,ceiling,err)||!positive_finite(policy.aggregate_bytes)||!positive_finite(ceiling.output_bytes)||
     !narrow(policy.targets.max_leaves,ceiling.max_search_leaves,err)||
     !narrow(candidates.max_source_nodes,ceiling.max_nodes,err)||!narrow(candidates.max_source_edges,ceiling.max_edges,err)||
     !narrow(candidates.max_leaves,ceiling.max_search_leaves,err)||!narrow(candidates.max_work,ceiling.native_chart.limits.max_work,err)||
     !positive_finite(candidates.multiplicity_cap)||!narrow(selection.max_work,ceiling.native_chart.limits.max_work,err)||
     !narrow(selection.max_matching_work,ceiling.native_chart.limits.max_work,err)||
     !narrow(extraction.max_source_nodes,ceiling.max_nodes,err)||!narrow(extraction.max_source_edges,ceiling.max_edges,err)||
     !narrow(extraction.max_part_nodes,ceiling.max_nodes,err)||!narrow(extraction.max_part_edges,ceiling.max_edges,err)||
     !narrow(extraction.max_part_leaves,ceiling.max_search_leaves,err)||!narrow(extraction.max_work,ceiling.native_chart.limits.max_work,err))return false;
  // Retained search/count controls remain operative; whole-publication fields
  // and the legacy Source charts/tension do not become prerequisites.
  auto& context=policy.context;
  if(!narrow(context.max_work,ceiling.native_chart.limits.max_work,err)||!narrow(context.max_nodes,ceiling.max_nodes,err)||
     !narrow(context.max_classes,ceiling.native_chart.limits.max_patterns,err)||
     !narrow(context.max_target_leaves,ceiling.max_search_leaves,err)||
     (policy.retained_enrichment.portfolio.region.enrich&&!narrow_outcomes(context.outcomes,ceiling,err)))return false;
  auto& enrich=policy.retained_enrichment;auto& batch=enrich.portfolio;auto& region=batch.region;
  if(region.chart.cancellation.stop_possible()&&region.chart.cancellation!=ceiling.cancellation)
    return fail(err,errc::invalid_graph,0,"retained enrichment and workspace cancellation must use the same token");
  region.chart.cancellation={};
  // Grammar-only retention uses local graph bounds, not a regional chart's
  // work/combination/state/pattern counters or whole-publication allowances.
  if(!narrow(region.chart.max_nodes,ceiling.native_chart.limits.max_nodes,err)||!narrow(region.chart.max_nodes,ceiling.max_nodes,err)||
     !narrow(region.chart.max_edges,ceiling.native_chart.limits.max_edges,err)||!narrow(region.chart.max_edges,ceiling.max_edges,err)||
     !narrow(region.extraction.max_source_nodes,ceiling.max_nodes,err)||!narrow(region.extraction.max_source_edges,ceiling.max_edges,err)||
     !narrow(region.extraction.max_part_nodes,ceiling.max_nodes,err)||!narrow(region.extraction.max_part_edges,ceiling.max_edges,err)||
     !narrow(region.extraction.max_part_leaves,ceiling.max_search_leaves,err)||!narrow(region.extraction.max_work,ceiling.native_chart.limits.max_work,err)||
     !narrow(region.boundary.max_nodes,ceiling.max_nodes,err)||!narrow(region.boundary.max_target_leaves,ceiling.max_search_leaves,err)||
     !narrow(region.boundary.max_classes,ceiling.native_chart.limits.max_patterns,err)||!narrow(region.boundary.max_work,ceiling.native_chart.limits.max_work,err)||
     !narrow(region.matching_work,ceiling.native_chart.limits.max_work,err)||
     !narrow(region.role_bytes,ceiling.controller_bytes,err)||!narrow(region.role_bytes,ceiling.score_bytes,err)||
     !narrow(region.role_bytes,ceiling.working_bytes,err)||!narrow(region.merge_bytes,ceiling.merge_bytes,err)||
     !narrow_assignment(region.assignment,ceiling,err)||!positive_finite(region.aggregate_bytes)||
     !narrow(batch.shared_bytes,ceiling.controller_bytes,err)||!narrow(batch.shared_bytes,ceiling.score_bytes,err)||
     !narrow(batch.shared_bytes,ceiling.working_bytes,err)||!narrow(batch.boundary_bytes,ceiling.controller_bytes,err)||
     !narrow(batch.boundary_bytes,ceiling.score_bytes,err)||!narrow(batch.boundary_bytes,ceiling.working_bytes,err)||
     !narrow(batch.retained_bytes,ceiling.working_bytes,err)||!narrow(batch.retained_bytes,ceiling.output_bytes,err)||
     !narrow(batch.shared_work_limit,ceiling.max_node_site_work,err)||!narrow(batch.witness.max_work,batch.shared_work_limit,err)||
     !narrow(batch.witness.max_nodes,ceiling.max_nodes,err)||!narrow(batch.witness.max_classes,ceiling.native_chart.limits.max_patterns,err)||
     !positive_finite(batch.aggregate_bytes)||!narrow(enrich.local_family_bytes,ceiling.working_bytes,err)||
     !narrow(enrich.local_family_bytes,ceiling.output_bytes,err)||!narrow(enrich.local_emission_work,ceiling.max_node_site_work,err)||
     !narrow(enrich.composition.max_nodes,ceiling.max_nodes,err)||!narrow(enrich.composition.max_edges,ceiling.max_edges,err)||
     !narrow(enrich.composition.max_work,ceiling.max_node_site_work,err))return false;
  if(region.enrich&&(!narrow(region.enrichment.max_nodes,ceiling.max_nodes,err)||
     !narrow(region.enrichment.max_classes,ceiling.native_chart.limits.max_patterns,err)||
     !narrow(region.enrichment.max_target_leaves,ceiling.max_search_leaves,err)||
     !narrow(region.enrichment.max_work,ceiling.native_chart.limits.max_work,err)||!narrow_outcomes(region.enrichment.outcomes,ceiling,err)||
     (enrich.capture.max_candidates&&!narrow(enrich.capture.max_work,ceiling.native_chart.limits.max_work,err))))return false;
  auto& joint=policy.retained_joint;
  if(!narrow_chart(joint.chart,ceiling.native_chart.limits,ceiling.max_nodes,ceiling.max_edges,ceiling.cancellation,err)||
     !narrow(joint.max_active_nodes,ceiling.max_nodes,err)||!narrow(joint.max_terminals,ceiling.max_nodes,err)||
     !narrow(joint.preparation_work,ceiling.max_node_site_work,err)||!narrow(joint.profile_work,ceiling.max_node_site_work,err)||
     !narrow(joint.expansion_work,ceiling.max_node_site_work,err)||!narrow_assignment(joint.assignment,ceiling,err)||
     !narrow(joint.role_bytes,ceiling.controller_bytes,err)||!narrow(joint.role_bytes,ceiling.score_bytes,err)||
     !narrow(joint.role_bytes,ceiling.working_bytes,err)||!narrow(joint.retained_bytes,ceiling.working_bytes,err)||
     !narrow(joint.retained_bytes,ceiling.output_bytes,err)||!positive_finite(joint.aggregate_bytes))return false;
  if(policy.aggregate_bytes>ceiling.aggregate_bytes)policy.aggregate_bytes=ceiling.aggregate_bytes;
  if(batch.aggregate_bytes>policy.aggregate_bytes)batch.aggregate_bytes=policy.aggregate_bytes;
  if(region.aggregate_bytes>batch.aggregate_bytes)region.aggregate_bytes=batch.aggregate_bytes;
  if(joint.aggregate_bytes>policy.aggregate_bytes)joint.aggregate_bytes=policy.aggregate_bytes;
  return true;
}
}

bool workspace::price_native_grammar(object_handle source_identity,const native_grammar_price_limits& requested,
    resident_native_grammar_price_report& report,error& err) noexcept {
  report={};err={};report.policy=requested;report.source_slot=source_identity.slot;
  report.source_generation=source_identity.generation;const auto started=clock_ns();
  struct timer {uint64_t& value;uint64_t start;~timer(){value=clock_ns()-start;}} elapsed{report.total_ns,started};
  const auto* source=graph_view(source_identity,err);if(!source)return false;
  if(objects_[source_identity.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"grammar price requires a complete ordinary native source");
  auto& limits=report.policy;
  if(!narrow(limits.max_nodes,options_.max_nodes,err)||!narrow(limits.max_edges,options_.max_edges,err)||
     !narrow(limits.max_work,options_.native_chart.limits.max_work,err)||!positive_finite(limits.multiplicity_cap)||
     !positive_finite(options_.score_bytes)){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"invalid grammar price multiplicity/query limit");
    return false;
  }
  if(!admission(options_.score_bytes,false,err))return false;
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"grammar price reservation overflows");
  memory_budget query{options_.score_bytes};report.attempted=true;
  const bool okay=ogi_phylo::price_native_grammar(*source,query,limits,report.price,err,options_.cancellation);
  report.query=observed(query);return okay;
}

bool workspace::prepare_native_enrichment_policy(const native_enrichment_round_policy& requested,
    native_enrichment_round_policy& effective,error& err,bool incumbent_supplied) const noexcept {
  effective=requested;auto& policy=effective;
  const auto& band=options_.enrich_target_leaves;
  if(band.supplied){
    if(!positive_finite(band.minimum)||!positive_finite(band.maximum)||band.minimum>band.maximum)
      return fail(err,errc::invalid_graph,0,"invalid ordinary enrichment target leaf band");
    policy.targets.min_leaves=band.minimum;policy.targets.max_leaves=band.maximum;
  }
  switch(options_.enrich_round_mode_override){
    case enrich_round_mode::policy:break;
    case enrich_round_mode::retained:policy.eager_reference=false;break;
    case enrich_round_mode::eager:policy.eager_reference=true;break;
    default:return fail(err,errc::invalid_graph,0,"invalid ordinary enrichment round mode");
  }
  switch(options_.enrich_response_diversity){
    case enrich_diversity_mode::policy:break;
    case enrich_diversity_mode::enabled:policy.response_diversity=true;break;
    case enrich_diversity_mode::disabled:policy.response_diversity=false;break;
    default:return fail(err,errc::invalid_graph,0,"invalid ordinary enrichment response-diversity mode");
  }
  if(incumbent_supplied&&!policy.eager_reference){
    // Resolve count/band controls before testing optional operative caps, then
    // capture the same pure conversion again after workspace narrowing.
    native_enrichment_round_policy captured{};
    if(!prepare_native_enrichment_round_policy(policy,true,captured,err))return false;
    policy=captured;
    if(!narrow_retained(policy,options_,err)){
      if(err.code==errc::none)fail(err,errc::invalid_graph,0,"invalid retained enrichment bounds");return false;}
    if(!prepare_native_enrichment_round_policy(policy,true,captured,err))return false;
    policy=captured;return true;
  }
  if(!narrow_chart(policy.initial_chart,options_.native_chart.limits,options_.max_nodes,options_.max_edges,options_.cancellation,err)||
     !narrow_chart(policy.final_chart,options_.native_chart.limits,options_.max_nodes,options_.max_edges,options_.cancellation,err)||
     !narrow(policy.role_bytes,options_.controller_bytes,err)||!narrow(policy.role_bytes,options_.score_bytes,err)||
     !narrow(policy.role_bytes,options_.working_bytes,err)||!narrow(policy.merge_bytes,options_.merge_bytes,err)||
     !narrow(policy.tension.max_work,options_.native_chart.limits.max_work,err)||
     !narrow(policy.tension.max_source_nodes,options_.max_nodes,err)||!narrow(policy.tension.max_source_edges,options_.max_edges,err)||
     !narrow(policy.tension.max_witness_nodes,options_.max_nodes,err)||!narrow(policy.tension.max_rows,options_.max_nodes,err)||
     !narrow(policy.tension.max_patterns,options_.native_chart.limits.max_patterns,err)||
     !narrow(policy.targets.max_witness_nodes,options_.max_nodes,err)||!narrow(policy.targets.max_work,options_.native_chart.limits.max_work,err)||
     !narrow(policy.targets.max_leaves,options_.max_search_leaves,err)||
     !narrow(policy.context.max_work,options_.native_chart.limits.max_work,err)||
     !narrow(policy.context.max_publication_work,options_.native_chart.limits.max_work,err)||
     (policy.context.outcomes.max_count>1&&!narrow(policy.context.outcomes.max_publication_work,options_.native_chart.limits.max_work,err))||
     !narrow(policy.context.max_nodes,options_.max_nodes,err)||
     !narrow(policy.context.max_classes,options_.native_chart.limits.max_patterns,err)||
     !narrow(policy.context.max_target_leaves,options_.max_search_leaves,err)||
     !narrow(policy.assignment.tile_sites,options_.tile_sites,err)||
     !narrow(policy.assignment.max_active_sites,options_.max_active_sites,err)||
     !narrow(policy.assignment.max_node_site_work,options_.max_node_site_work,err)||
     !positive_finite(policy.aggregate_bytes)||!positive_finite(options_.output_bytes)){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"invalid enrichment aggregate/output limit");
    return false;
  }
  policy.assignment.genome_access=options_.genome_access;policy.assignment.emission=options_.emission;
  if(policy.assignment.max_journal_entries>options_.max_journal_entries)
    policy.assignment.max_journal_entries=options_.max_journal_entries;
  return true;
}

bool workspace::prepare_native_enrichment_admission_policy(const native_enrichment_admission_policy& requested,
    native_enrichment_admission_policy& effective,error& err) const noexcept {
  effective=requested;auto& policy=effective;
  if(!prepare_native_enrichment_policy(requested.round,policy.round,err,true))return false;
  if(options_.enrich_neutral_rounds.supplied){
    const auto count=options_.enrich_neutral_rounds.value;
    if(count>native_enrichment_max_rounds)return fail(err,errc::invalid_graph,0,"enrichment neutral allowance exceeds eight rounds");
    policy.max_neutral_rounds=count>policy.max_rounds?policy.max_rounds:count;
  }
  auto& feedback=policy.feedback;const auto& controls=options_.enrich_global_feedback;
  switch(controls.mode){
    case enrich_global_feedback_mode::policy:break;
    case enrich_global_feedback_mode::off:feedback.mode=native_enrichment_feedback_mode::off;break;
    case enrich_global_feedback_mode::observe:feedback.mode=native_enrichment_feedback_mode::observe;break;
    case enrich_global_feedback_mode::steer:feedback.mode=native_enrichment_feedback_mode::steer;break;
    default:return fail(err,errc::invalid_graph,0,"invalid global enrichment feedback mode");
  }
  auto& checkpoint=feedback.checkpoint;
  switch(controls.response){
    case enrich_feedback_response_mode::policy:break;
    case enrich_feedback_response_mode::off:checkpoint.response.enabled=false;break;
    case enrich_feedback_response_mode::on:checkpoint.response.enabled=true;break;
    default:return fail(err,errc::invalid_graph,0,"invalid checkpoint response-feedback mode");
  }
  switch(controls.parent_context){
    case enrich_feedback_response_mode::policy:break;
    case enrich_feedback_response_mode::off:feedback.parent_context.enabled=false;break;
    case enrich_feedback_response_mode::on:feedback.parent_context.enabled=true;break;
    default:return fail(err,errc::invalid_graph,0,"invalid parent-context feedback mode");
  }
  if(controls.parent_leaves.supplied)feedback.parent_context.max_parent_leaves=controls.parent_leaves.value;
  switch(controls.update){
    case enrich_feedback_update_mode::policy:break;
    case enrich_feedback_update_mode::incremental:feedback.update=native_enrichment_feedback_update::incremental;break;
    case enrich_feedback_update_mode::cold:feedback.update=native_enrichment_feedback_update::cold;break;
    default:return fail(err,errc::invalid_graph,0,"invalid global checkpoint update mode");
  }
  switch(controls.fallback){
    case enrich_feedback_fallback_mode::policy:break;
    case enrich_feedback_fallback_mode::refuse:checkpoint.fallback=native_enrichment_checkpoint_fallback::refuse;break;
    case enrich_feedback_fallback_mode::cold:checkpoint.fallback=native_enrichment_checkpoint_fallback::cold;break;
    default:return fail(err,errc::invalid_graph,0,"invalid global checkpoint fallback mode");
  }
  narrow_chart_controls(checkpoint.chart,options_.native_chart.limits);
  if(controls.work.supplied)checkpoint.max_work=controls.work.value;
  if(controls.owner_bytes.supplied)checkpoint.chart_bytes=controls.owner_bytes.value;
  if(controls.role_bytes.supplied)checkpoint.role_bytes=controls.role_bytes.value;
  if(controls.checkpoints.supplied)feedback.max_checkpoints=controls.checkpoints.value;
  if(controls.every_rounds.supplied)feedback.every_rounds=controls.every_rounds.value;
  if(controls.total_work.supplied)feedback.max_total_work=controls.total_work.value;
  if(controls.soft_work.supplied)feedback.work_soft_limit=controls.soft_work.value;
  if(controls.soft_peak_bytes.supplied)feedback.peak_soft_limit=controls.soft_peak_bytes.value;
  if(controls.source_bytes.supplied)checkpoint.source_snapshot_bytes=controls.source_bytes.value;
  if(controls.session_calls.supplied)checkpoint.max_session_calls=controls.session_calls.value;
  if(controls.session_work.supplied)checkpoint.session_max_work=controls.session_work.value;
  switch(feedback.mode){
    case native_enrichment_feedback_mode::off:return true;
    case native_enrichment_feedback_mode::observe:case native_enrichment_feedback_mode::steer:break;
    default:return fail(err,errc::invalid_graph,0,"invalid captured global enrichment feedback mode");
  }
  if(!validate_native_enrichment_feedback_policy(feedback,err))return false;
  if(!feedback.max_checkpoints||!feedback.max_total_work)return true;
  // Parent targets deliberately have their own band, but never enlarge the
  // complete-part, fixed-context, local-search or workspace leaf ceilings.
  if(feedback.parent_context.enabled&&checkpoint.response.enabled&&
     feedback.mode==native_enrichment_feedback_mode::steer&&!policy.round.eager_reference&&
     policy.round.selection.max_selected>=2&&policy.round.selection.candidates.max_parts>=2&&
     policy.round.selection.max_attempts>=2&&!policy.round.selection.explore_first){
    auto& leaves=feedback.parent_context.max_parent_leaves;const auto& round=policy.round;
    const auto& region=round.retained_enrichment.portfolio.region;
    if(!narrow(leaves,options_.max_search_leaves,err)||
       !narrow(leaves,round.context.max_target_leaves,err)||
       !narrow(leaves,round.selection.extraction.max_part_leaves,err)||
       !narrow(leaves,region.extraction.max_part_leaves,err)||
       !narrow(leaves,region.boundary.max_target_leaves,err)||
       (region.enrich&&!narrow(leaves,region.enrichment.max_target_leaves,err)))return false;
  }
  if(checkpoint.response.enabled&&
     (!narrow(checkpoint.response.max_work,checkpoint.max_work,err)||
      !narrow(checkpoint.response.max_patterns,checkpoint.chart.max_patterns,err)))return false;
  if(feedback.update==native_enrichment_feedback_update::incremental&&
     (!narrow(checkpoint.extension.max_nodes,options_.max_nodes,err)||
      !narrow(checkpoint.extension.max_edges,options_.max_edges,err)||
      !narrow(checkpoint.extension.max_work,options_.max_node_site_work,err)||
      !positive_finite(checkpoint.source_snapshot_bytes)||!positive_finite(checkpoint.max_session_calls)||
      !positive_finite(checkpoint.session_max_work))){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"invalid retained global checkpoint bounds");return false;
  }
  if(!narrow_chart(checkpoint.chart,options_.native_chart.limits,options_.max_nodes,options_.max_edges,options_.cancellation,err)||
     !narrow(checkpoint.price.max_nodes,options_.max_nodes,err)||!narrow(checkpoint.price.max_edges,options_.max_edges,err)||
     !narrow(checkpoint.price.max_work,options_.native_chart.limits.max_work,err)||
     !narrow(checkpoint.frontiers.max_nodes,options_.max_nodes,err)||!narrow(checkpoint.frontiers.max_work,options_.native_chart.limits.max_work,err)||
     !narrow(checkpoint.emission_work,checkpoint.chart.max_work,err)||!narrow(checkpoint.map_work,options_.native_chart.limits.max_work,err)||
     !narrow(checkpoint.publication_work,options_.max_node_site_work,err)||!narrow_assignment(checkpoint.assignment,options_,err)||
     !narrow(checkpoint.retained_bytes,options_.working_bytes,err)||!narrow(checkpoint.retained_bytes,options_.output_bytes,err)||
     !positive_finite(checkpoint.chart_bytes)||!positive_finite(checkpoint.role_bytes)||!positive_finite(checkpoint.aggregate_bytes)){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"invalid global feedback resource bounds");return false;
  }
  // Global chart-owner and role limits are explicit independent resources;
  // Native phase-max and workspace inventory reservations enforce aggregate.
  if(checkpoint.aggregate_bytes>options_.aggregate_bytes)checkpoint.aggregate_bytes=options_.aggregate_bytes;
  return validate_native_enrichment_feedback_policy(feedback,err);
}

bool workspace::enrich_round(const char* family_name,const char* best_name,object_handle source_identity,
    const native_enrichment_round_policy& requested,object_handle& family_result,object_handle& best_result,
    resident_native_enrichment_report& report,error& err,const object_handle* incumbent) noexcept {
  const auto policy_copy=requested;
  report=resident_native_enrichment_report{};err={};report.policy=policy_copy;report.source_slot=source_identity.slot;
  report.source_generation=source_identity.generation;const auto started=clock_ns();
  struct timer {uint64_t& value;uint64_t start;~timer(){value=clock_ns()-start;}} elapsed{report.total_ns,started};
  if(&family_result==&best_result)return fail(err,errc::invalid_graph,0,"enrichment output handles must be distinct");
  uint32_t family_slot{},best_slot{};
  if(!graph_slot(family_name,family_slot,err)||!graph_slot(best_name,best_slot,err))return false;
  if(!strcmp(family_name,best_name))return fail(err,errc::invalid_graph,0,"enrichment output names must be distinct");
  best_slot=16;
  for(uint32_t i=0;i<16;++i)if(i!=family_slot&&!objects_[i].occupied()&&detail::graph_generation_reusable(objects_[i].generation)){
    best_slot=i;break;
  }
  if(best_slot==16)return fail(err,errc::resource_limit,0,"enrichment needs two reusable workspace object slots");
  const auto* source=graph_view(source_identity,err);if(!source)return false;
  if(objects_[source_identity.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"enrichment requires a complete ordinary source");
  const graph* prior{};object_handle prior_identity{};
  if(incumbent){
    prior_identity=*incumbent;prior=graph_view(prior_identity,err);if(!prior)return false;
    if(objects_[prior_identity.slot].kind==object_kind::anchored_fragment)
      return fail(err,errc::unsupported,0,"enrichment incumbent must be a complete ordinary tree");
    report.incumbent_supplied=true;report.incumbent_slot=prior_identity.slot;
    report.incumbent_generation=prior_identity.generation;
  }
  if(!prepare_native_enrichment_policy(policy_copy,report.policy,err,prior!=nullptr))return false;
  auto& policy=report.policy;
  const auto held=reserved_bytes();
  if(held==__UINT64_MAX__)return fail(err,errc::overflow,0,"workspace reservation overflows before enrichment");
  if(held>=options_.aggregate_bytes)return fail(err,errc::resource_limit,0,"no workspace aggregate capacity for enrichment");
  const auto available=options_.aggregate_bytes-held;
  if(policy.aggregate_bytes>available)policy.aggregate_bytes=available;
  if(!native_enrichment_round_reservation(policy,options_.output_bytes,options_.output_bytes,report.private_reserved_bytes,err,prior!=nullptr))return false;
  if(!admission(report.private_reserved_bytes,false,err))return false;
  if(!checked_add(held,report.private_reserved_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"enrichment reservation overflows");
  detail::staged_graph_output family{*memory_,{&report.family,observe_output}};
  detail::staged_graph_output best{*memory_,{&report.best,observe_output}};
  const bool okay=[&]() noexcept {
    if(options_.cancellation.stop_requested())return fail(err,errc::resource_limit,0,"enrichment cancelled before native work");
    if(!family.create(options_.output_bytes,err)||!best.create(options_.output_bytes,err))return false;
    load_options family_options{.memory=family.budget(),.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    load_options best_options{.memory=best.budget(),.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    report.attempted=true;
    if(!run_native_enrichment_round(*source,prior,*family.value(),family_options,*best.value(),best_options,
        policy,report.round,err,options_.cancellation))return false;
    if(!report.round.checkpoint_available||!report.round.family_available||
       !family.value()->finalized||!best.value()->finalized||
       report.round.best_verification.score!=report.round.best_total||report.round.best_verification.ua_score!=report.round.best_ua)
      return fail(err,errc::invalid_graph,0,"enrichment native result lacks a whole-verified checkpoint pair");
    // Both complete stages exist. No allocation, cancellation or failure occurs
    // between these paired ownership transfers and the two result-handle writes.
    auto& f=objects_[family_slot];auto& b=objects_[best_slot];
    memcpy(f.name,family_name,strlen(family_name)+1);f.value=family.value();f.private_budget=family.budget();
    f.kind=object_kind::merged_result;f.load_number=0;
    memcpy(b.name,best_name,strlen(best_name)+1);b.value=best.value();b.private_budget=best.budget();
    b.kind=object_kind::fitch_tree;b.load_number=0;
    (void)family.detach();(void)best.detach();
    report.family_slot=family_slot;report.family_generation=f.generation;
    report.best_slot=best_slot;report.best_generation=b.generation;report.published=true;
    family_result={family_slot,f.generation,this};best_result={best_slot,b.generation,this};return true;
  }();
  if(!report.published){family.clear();best.clear();}
  return okay;
}
} // namespace ogi_phylo::larch3
