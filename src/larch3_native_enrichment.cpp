#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_native_enrichment.hpp>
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
bool narrow_chart(dag_fitch_chart_limits& value,const dag_fitch_chart_limits& ceiling,
                  uint64_t nodes,uint64_t edges,ogi::stop_token stop,error& err) noexcept {
  if(value.cancellation.stop_possible()&&value.cancellation!=stop)
    return fail(err,errc::invalid_graph,0,"enrichment and workspace cancellation must use the same token");
  value.cancellation={};
  return narrow(value.max_work,ceiling.max_work,err)&&narrow(value.max_combinations,ceiling.max_combinations,err)&&
    narrow(value.max_states,ceiling.max_states,err)&&narrow(value.max_patterns,ceiling.max_patterns,err)&&
    narrow(value.max_nodes,ceiling.max_nodes,err)&&narrow(value.max_nodes,nodes,err)&&
    narrow(value.max_edges,ceiling.max_edges,err)&&narrow(value.max_edges,edges,err);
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
    native_enrichment_round_policy& effective,error& err) const noexcept {
  effective=requested;auto& policy=effective;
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

bool workspace::enrich_round(const char* family_name,const char* best_name,object_handle source_identity,
    const native_enrichment_round_policy& requested,object_handle& family_result,object_handle& best_result,
    resident_native_enrichment_report& report,error& err,const object_handle* incumbent) noexcept {
  report={};err={};report.policy=requested;report.source_slot=source_identity.slot;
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
  if(!prepare_native_enrichment_policy(requested,report.policy,err))return false;
  auto& policy=report.policy;
  const auto held=reserved_bytes();
  if(held==__UINT64_MAX__)return fail(err,errc::overflow,0,"workspace reservation overflows before enrichment");
  if(held>=options_.aggregate_bytes)return fail(err,errc::resource_limit,0,"no workspace aggregate capacity for enrichment");
  const auto available=options_.aggregate_bytes-held;
  if(policy.aggregate_bytes>available)policy.aggregate_bytes=available;
  if(!native_enrichment_round_reservation(policy,options_.output_bytes,options_.output_bytes,report.private_reserved_bytes,err))return false;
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
