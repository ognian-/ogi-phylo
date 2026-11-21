#include "native_enrichment_retained.hpp"
#include "native_context_selection_internal.hpp"
#include <ogi_phylo/native_witness.hpp>
#include <ogi/new.hpp>
namespace ogi_phylo::native_context_detail {
namespace {
void clear(graph& g) noexcept {g.~graph();::new(&g)graph{};}
bool empty(const graph& g) noexcept{return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.mutations.size()&&!g.alleles.size()&&!g.strings.size()&&!g.samples.size()&&!g.annotations.size()&&!g.outgoing.size()&&!g.incoming.size()&&!g.topological.size();}
}
bool run_retained_enrichment_round(const graph& source,const graph& incumbent,graph& family,const load_options& family_options,
 graph& best,const load_options& best_options,native_enrichment_round_policy policy,native_enrichment_round_report& report,
 error& err,ogi::stop_token stop,checked_context_session* prepared) noexcept {
 uint64_t reserved{};
 if(&family==&best||&family==&source||&family==&incumbent||&best==&source||&best==&incumbent||!empty(family)||!empty(best)||
    !family_options.memory||!best_options.memory||family_options.memory==best_options.memory||family_options.memory==source.memory||
    family_options.memory==incumbent.memory||best_options.memory==source.memory||best_options.memory==incumbent.memory||
    !source.finalized||!source.memory||source.root>=source.nodes.size()||source.nodes[source.root].kind!=node_kind::ua||
    source.nodes[source.root].genome.id||source.nodes[source.root].genome.count||!incumbent.finalized||!incumbent.memory||
    family_options.root_boundary.storage||family_options.root_boundary.genome.id||family_options.root_boundary.genome.count||
    best_options.root_boundary.storage||best_options.root_boundary.genome.id||best_options.root_boundary.genome.count)
  return fail(err,errc::invalid_graph,0,"retained round requires immutable inputs and distinct fresh ordinary outputs");
 if(!retained_round_reservation(policy,family_options.memory->limit(),best_options.memory->limit(),reserved,err))return false;
 const auto a=policy.retained_enrichment.portfolio.region.chart.cancellation,b=policy.retained_joint.chart.cancellation;
 if((stop.stop_possible()&&a.stop_possible()&&stop!=a)||(stop.stop_possible()&&b.stop_possible()&&stop!=b)||
    (a.stop_possible()&&b.stop_possible()&&a!=b))return fail(err,errc::invalid_graph,0,"retained round cancellation tokens differ");
 if(!stop.stop_possible())stop=a.stop_possible()?a:b;
 policy.retained_enrichment.portfolio.region.chart.cancellation=stop;policy.retained_joint.chart.cancellation=stop;
 report=native_enrichment_round_report{};err={};report.attempted=report.retained_path=true;report.reserved_bytes=reserved;
 const auto began=clock_ns();
 memory_budget canonical{policy.retained_joint.retained_bytes},observations{policy.retained_enrichment.portfolio.shared_bytes},checking{policy.role_bytes};
 memory_budget selection_query{policy.role_bytes},part_memory{policy.role_bytes},frame_memory{policy.retained_frame_bytes},merge_memory{policy.merge_bytes},union_query{policy.role_bytes};
 const auto options=[&](const load_options& shape,memory_budget& memory) noexcept {auto o=shape;o.memory=&memory;o.workers=1;o.root_boundary={};return o;};
 const auto remember=[&](const error& cause) noexcept {if(report.deferred_error.code==errc::none)report.deferred_error=cause;};
 const auto resource=[](const error& cause) noexcept{return cause.code==errc::resource_limit;};
 const bool okay=[&]() noexcept {
  checked_context_session owned_session;auto& session=prepared?*prepared:owned_session;
  report.stage=native_enrichment_stage::retained_baseline;
  bool ready=true;error preparation_error{};
  if(!prepared){
   auto limits=policy.retained_enrichment.portfolio.witness;if(limits.max_work>policy.retained_check_work)limits.max_work=policy.retained_check_work;
   ready=session.initialize(incumbent,options(best_options,canonical),options(best_options,checking),policy.assignment,observations,limits,err,stop);
   preparation_error=err;report.retained_check_work=session.receipt().observations.work;
  }else{
   if(session.original()!=&incumbent||!session.checked())return fail(err,errc::invalid_graph,0,"prepared retained round has a different original-W owner");
   report.baseline_check_reused=true;
   const auto before=session.receipt().observations.work;
   ready=session.usable()||session.prepare_shared(err,stop);preparation_error=err;
   const auto after=session.receipt().observations.work;
   if(after<before)return fail(err,errc::invalid_graph,0,"retained shared preparation work moved backwards");
   report.retained_check_work=after-before;
  }
  if(!session.checked())return false;
  report.retained_fresh_checks=prepared?0:1;
  const auto receipt=prepared?session.reused_receipt():session.receipt();
  report.baseline_assignment=receipt.assignment;report.baseline_verification=receipt.verification;
  report.baseline_total=report.best_total=report.best_individual_total=receipt.assignment.score;
  report.baseline_ua=report.best_ua=receipt.assignment.ua_score;report.baseline_verified=report.incumbent_verified=true;
  if(!session.bind_source(source,checking,err,stop))return false;
  bool frame_ready{},workflow_complete{};graph frame;
  const bool workflow=[&]() noexcept {
   if(!ready||!session.usable()){err=preparation_error;if(!resource(err))return false;remember(err);return true;}
   if(stop.stop_requested()){fail(err,errc::resource_limit,0,"retained round cancelled at checked boundary");remember(err);return true;}
   report.stage=native_enrichment_stage::retained_selection;
   if(!select_checked_context_carriers(source,session,selection_query,part_memory,policy.selection,report.selection,err,stop)){
    if(!resource(err))return false;remember(err);return true;
   }
   if(!report.selection.completed)return fail(err,errc::invalid_graph,0,"retained selection returned without complete IDs");
   report.selected=report.selection.count;
   if(!report.selection.count){workflow_complete=true;return true;}
   uint64_t roots[native_context_portfolio_capacity]{},carriers[native_context_portfolio_capacity]{};
   for(size_t i=0;i<report.selection.count;++i){roots[i]=report.selection.selected[i].source_root;carriers[i]=report.selection.selected[i].original_w_carrier;}
   report.stage=native_enrichment_stage::retained_families;
   const bool made=prepared_enrich(source,roots,size_t(report.selection.count),session,frame,options(family_options,frame_memory),
       policy.retained_enrichment,report.retained_enrichment,err,stop);
   report.attempted_targets=report.retained_enrichment.preparation.attempted;
   report.all_contexts_complete=report.retained_enrichment.completed;
   if(!made){if(!resource(err))return false;remember(err);return true;}
   if(!report.retained_enrichment.family_published||!report.retained_enrichment.contains_checked_witness||!frame.finalized)
    return fail(err,errc::invalid_graph,0,"retained RF lacks complete identity-containing ownership");
   frame_ready=report.retained_frame_available=report.retained_contains_baseline=true;
   report.retained_frame_nodes=frame.nodes.size();report.retained_frame_edges=frame.edges.size();
   report.stage=native_enrichment_stage::retained_joint;
   if(!prepared_joint(frame,carriers,size_t(report.selection.count),session,best,best_options,policy.retained_joint,report.retained_joint,err,stop)){
    if(!resource(err))return false;remember(err);clear(best);return true;
   }
   const auto& joined=report.retained_joint;
   if(!joined.published||!joined.whole_verified||!best.finalized||joined.best_total>report.baseline_total)
    return fail(err,errc::invalid_graph,0,"retained joint lost its checked whole baseline");
   if(joined.family_value_exact&&joined.lifted_family_value>report.baseline_total)
    return fail(err,errc::invalid_graph,0,"identity-containing RF exact minimum exceeds its checked witness");
   report.best_total=joined.best_total;report.best_ua=joined.best_ua;
   report.best_verification=joined.baseline_kept?session.reused_receipt().verification:joined.winner_verification;
   workflow_complete=frame_ready&&joined.completed&&joined.family_value_available&&joined.family_value_exact;
   if(report.retained_enrichment.preparation.deferred_error.code!=errc::none)remember(report.retained_enrichment.preparation.deferred_error);
   if(joined.deferred_error.code!=errc::none)remember(joined.deferred_error);
   return true;
  }();
  if(!workflow)return false;
  if(!best.finalized){
   clear(best);if(!clone_native_graph(*session.canonical(),best,best_options,err))return false;
   report.best_verification=session.reused_receipt().verification;
  }
  report.stage=native_enrichment_stage::retained_union;
  const bool can_union=workflow_complete||(frame_ready&&report.retained_joint.published);
  bool united{};
  if(can_union){
   merge_dag merger;
   bool added=merger.initialize(options(family_options,merge_memory),err)&&merger.add(source,err);
   if(added&&frame_ready)added=merger.add(frame,err);
   if(added){added=merger.add(best,err);if(added){++report.ingested_trees;report.incumbent_union_added=report.best_total==report.baseline_total;}}
   if(added&&merger.snapshot(family,family_options,err)){
    united=restore_native_reference_id(family,source,union_query,err);
    // A known identity contradiction is semantic refusal, not a merger cap.
    if(!united&&!resource(err))return false;
   }
   report.merger=merger.metrics;
   if(!united){remember(err);clear(family);}
  }
  if(!united){
   if(!clone_native_graph(source,family,family_options,err))return false;
   report.source_family_fallback=true;
  }else{
   report.union_complete=true;report.final_family_witness_verified=true;
   report.final_family_witness_total=report.best_total;report.final_family_witness_ua=report.best_ua;
  }
  uint64_t literal{},ua{};
  if(!check_native_observations(source,best,checking,err)||!native_tree_records(best,literal,ua,err))return false;
  if(literal!=report.best_total||ua!=report.best_ua||report.best_verification.score!=literal||report.best_verification.ua_score!=ua)
   return fail(err,errc::invalid_graph,0,"retained output whole TOTAL/actual-UA changed");
  report.family_nodes=family.nodes.size();report.family_edges=family.edges.size();report.family_available=report.checkpoint_available=true;
  if(!report.selection.count&&report.selection.completed)report.all_contexts_complete=true;
  report.round_complete=workflow_complete&&united;
  report.stage=report.round_complete?native_enrichment_stage::complete:report.stage;
  return true;
 }();
 const memory_budget* owners[]{&canonical,&observations,&checking,&selection_query,&part_memory,&frame_memory,&merge_memory,&union_query};
 bool retired=true;
 for(const auto* owner:owners){
  if(owner->current())retired=false;
  if(!checked_add(report.private_peak_bytes,owner->peak(),report.private_peak_bytes))report.private_peak_bytes=__UINT64_MAX__;
  if(owner->tracked_copy_bytes()==__UINT64_MAX__||!checked_add(report.private_copy_bytes,owner->tracked_copy_bytes(),report.private_copy_bytes)){
   report.private_copy_bytes=__UINT64_MAX__;report.copy_counter_saturated=true;
  }
 }
 uint64_t extra_peak=report.retained_enrichment.private_peak_bytes,extra_copy=report.retained_enrichment.private_copy_bytes;
 if(report.retained_joint.private_peak_bytes>extra_peak)extra_peak=report.retained_joint.private_peak_bytes;
 if(extra_copy==__UINT64_MAX__||report.retained_joint.private_copy_bytes==__UINT64_MAX__||
    !checked_add(extra_copy,report.retained_joint.private_copy_bytes,extra_copy)||!checked_add(report.private_copy_bytes,extra_copy,report.private_copy_bytes)){
  report.private_copy_bytes=__UINT64_MAX__;report.copy_counter_saturated=true;
 }
 if(!checked_add(report.private_peak_bytes,extra_peak,report.private_peak_bytes))report.private_peak_bytes=__UINT64_MAX__;
 report.cancelled=stop.stop_requested();report.total_ns=clock_ns()-began;
 if(!okay)return false;
 if(!retired){report.family_available=report.checkpoint_available=report.round_complete=false;return fail(err,errc::invalid_graph,0,"retained round private owners did not retire");}
 err={};return true;
}
} // namespace ogi_phylo::native_context_detail
