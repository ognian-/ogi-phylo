#include <ogi_phylo/larch3_workspace.hpp>
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
#include <ogi_phylo/larch3_grammar_union_trace.hpp>
#endif
#include "staged_graph_output.hpp"
#include "larch3_workspace_detail.hpp"

namespace ogi_phylo::larch3 {
namespace {
native_dag_chart_budget observe(const memory_budget& memory) noexcept {
  return {memory.limit(),memory.current(),memory.peak(),memory.scratch_peak(),
    memory.allocation_count(),memory.tracked_copy_bytes()};
}
void observe_output(void* context,detail::staged_graph_observation phase,const memory_budget& budget) noexcept {
  auto& report=*static_cast<resident_native_dag_chart_report*>(context);
  if(phase==detail::staged_graph_observation::after_graph_cleanup)report.output.current_bytes=budget.current();
  else report.output=observe(budget);
}
void classify(resident_native_dag_chart_report& report) noexcept {
  report.score_available=report.chart.optimal||report.chart.witness_available;
  if(report.chart.status==dag_fitch_chart_status::invalid){
    report.outcome=native_dag_chart_outcome::invalid;report.score_available=false;
  }else if(report.chart.status==dag_fitch_chart_status::unsupported){
    report.outcome=native_dag_chart_outcome::unsupported;report.score_available=false;
  }
  else if(report.chart.completed&&report.chart.optimal)
    report.outcome=report.published&&report.verified&&report.verification.score==report.chart.best_score?
      native_dag_chart_outcome::exact_witness:native_dag_chart_outcome::exact_score_only;
  else if(report.attempted)
    report.outcome=report.published?native_dag_chart_outcome::incomplete_witness:native_dag_chart_outcome::incomplete_no_witness;
  report.cancelled=report.cancelled||report.chart.cancelled;
}
}

void workspace::classify_native_chart_report(resident_native_dag_chart_report& report) noexcept {classify(report);}

bool workspace::build_native_chart_witness(const graph& source,dag_fitch_chart& chart,memory_budget& scratch,
    memory_budget& working,detail::staged_graph_output& output,resident_native_dag_chart_report& report,
    bool retire_chart,error& err) noexcept {
  const auto stopped=[&]() noexcept {
    if(!options_.cancellation.stop_requested()&&!report.policy.limits.cancellation.stop_requested())return false;
    report.cancelled=true;(void)fail(err,errc::resource_limit,0,"native chart cancelled before publication");return true;
  };
  graph original{};
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  buffer<uint64_t> source_edges{working};
  auto* edges = options_.grammar_union_trace ? &source_edges : nullptr;
#else
  buffer<uint64_t>* edges = nullptr;
#endif
  const root_genome_boundary boundary{&source.genome_storage,source.nodes[source.root].genome};
  load_options raw_options{.memory=&working,.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  const bool materialized=chart.materialize_source_witness(original,raw_options,scratch,
    report.materialization,err,nullptr,edges,
    report.policy.limits.cancellation);
  error inspection{};(void)chart.inspect(report.chart,inspection);classify(report);
  if(!materialized||stopped())return false;
  if(retire_chart)chart.reset(); // The raw owned parse now replaces frontier/backpointer storage.
  load_options verification_options{.memory=&scratch,.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges,.root_boundary=boundary};
  tree_sampler embedding{};
  if(!embedding.initialize(source,verification_options,err)||
     !embedding.verify(original,verification_options,err,&report.embedding))return false;
  report.source_verified=true;if(stopped())return false;
  tree_fitch fitch{};
  if(!fitch.initialize(original,verification_options,err)||!output.create(options_.output_bytes,err))return false;
  load_options output_options{.memory=output.budget(),.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  fitch_options algorithm{.tile_sites=options_.tile_sites,.max_active_sites=options_.max_active_sites,
    .max_node_site_work=options_.max_node_site_work,.genome_access=options_.genome_access,
    .emission=options_.emission,.max_journal_entries=options_.max_journal_entries};
  if(!fitch.reassign(*output.value(),output_options,algorithm,report.reassignment,err))return false;
  report.reassigned=true;if(stopped())return false;
  if(!fitch.verify(*output.value(),verification_options,algorithm,err,&report.verification))return false;
  if(report.verification.score!=report.chart.best_score||report.verification.score!=report.reassignment.score||
     report.verification.ua_score!=report.reassignment.ua_score)
    return fail(err,errc::invalid_graph,0,"native chart and independent whole Fitch scores differ");
  report.verified=true;if(stopped())return false;
#if !defined(OGI_PHYLO_PUBLIC_RELEASE)
  if(options_.grammar_union_trace&&!options_.grammar_union_trace->record_chart(source,*output.value(),
      source_edges.data(),source_edges.size(),report.chart,report.verification.score,report.verification.ua_score,err))
    return false;
#endif
  return true;
}

bool workspace::chart_free(const char* name,object_handle source_handle,object_handle& result,
    resident_native_dag_chart_report& report,error& err) noexcept {
  const auto source_identity=source_handle;report={};err={};report.policy=options_.native_chart;
  report.outcome=native_dag_chart_outcome::invalid;
  report.source_slot=source_identity.slot;report.source_generation=source_identity.generation;
  struct timer {uint64_t& out;uint64_t start{clock_ns()};~timer(){out=clock_ns()-start;}} total{report.total_ns};
  if(report.policy.max_outputs>1){report.outcome=native_dag_chart_outcome::unsupported;
    return fail(err,errc::unsupported,0,"native chart supports zero or one output");}
  if(report.policy.limits.cancellation.stop_possible()&&options_.cancellation.stop_possible()&&
     report.policy.limits.cancellation!=options_.cancellation){
    report.outcome=native_dag_chart_outcome::unsupported;
    return fail(err,errc::unsupported,0,"native chart and workspace cancellation must use the same token");
  }
  if(!report.policy.limits.cancellation.stop_possible())report.policy.limits.cancellation=options_.cancellation;
  const bool output_requested=report.policy.max_outputs!=0;
  uint32_t slot{};if(!graph_slot(name,slot,err,output_requested))return false;
  const auto* source=graph_view(source_identity,err);if(!source)return false;
  if(objects_[source_identity.slot].kind==object_kind::anchored_fragment){
    report.outcome=native_dag_chart_outcome::unsupported;
    return fail(err,errc::unsupported,0,"native chart requires a complete ordinary DAG, not a fragment");
  }
  if(!source->finalized||source->root>=source->nodes.size())
    return fail(err,errc::invalid_graph,0,"native chart requires a finalized source graph");
  report.outcome=native_dag_chart_outcome::incomplete_no_witness;
  if(source->nodes.size()>options_.max_nodes||source->edges.size()>options_.max_edges)
    return fail(err,errc::resource_limit,0,"native chart source exceeds workspace graph bounds");
  if(!options_.controller_bytes||!options_.score_bytes||
     (output_requested&&(!options_.working_bytes||!options_.output_bytes||!options_.tile_sites)))
    return fail(err,errc::resource_limit,0,"invalid native chart controller/scratch/witness/output plan");
  workspace_snapshot inventory{};if(!list_objects(inventory,err))return false;
  uint64_t reservation=inventory.reserved_bytes;
  const uint64_t private_limits[]{options_.controller_bytes,options_.score_bytes,
    output_requested?options_.working_bytes:0,output_requested?options_.output_bytes:0};
  for(const auto bytes:private_limits)
    if(!checked_add(reservation,bytes,reservation))return fail(err,errc::overflow,0,"native chart reservation overflows");
  report.reserved_bytes=reservation;
  if(reservation>options_.aggregate_bytes)return fail(err,errc::resource_limit,0,"native chart limits exceed aggregate capacity");
  memory_budget controller{options_.controller_bytes},scratch{options_.score_bytes};
  memory_budget working{output_requested?options_.working_bytes:0};
  detail::staged_graph_output output{*memory_,{&report,observe_output}};
  const auto stopped=[&]() noexcept {
    if(!options_.cancellation.stop_requested()&&!report.policy.limits.cancellation.stop_requested())return false;
    report.cancelled=true;(void)fail(err,errc::resource_limit,0,"native chart cancelled before publication");return true;
  };
  const bool accepted=[&]() noexcept {
    report.attempted=true;if(stopped())return false;
    dag_fitch_chart chart{};
    if(!chart.initialize(*source,*source,controller,scratch,report.policy.limits,report.chart,err)){classify(report);return false;}
    if(!report.chart.initialized){classify(report);return true;}
    if(stopped())return false;
    if(!chart.solve(scratch,report.chart,err,report.policy.limits.cancellation)){classify(report);return false;}
    classify(report);
    if(!output_requested||!report.chart.witness_available)return true;
    if(stopped())return false;
    if(!build_native_chart_witness(*source,chart,scratch,working,output,report,true,err)||stopped())return false;
    publish_native_chart_output(name,slot,output,result,report);return true;
  }();
  if(!report.published)output.clear();
  report.controller=observe(controller);report.scratch=observe(scratch);report.working=observe(working);
  classify(report);
  // A semantic contradiction invalidates this request's certificate. Keep the
  // literal native metrics for diagnosis, without promoting them to a value.
  if(!accepted&&(err.code==errc::invalid_graph||err.code==errc::malformed)){
    report.outcome=native_dag_chart_outcome::invalid;report.score_available=false;
  }
  return accepted;
}
void workspace::publish_native_chart_output(const char* name,uint32_t slot,detail::staged_graph_output& output,
    object_handle& result,resident_native_dag_chart_report& report) noexcept {
  auto& object=objects_[slot];detail::copy_name(object.name, name);object.value=output.value();
  object.private_budget=output.budget();object.kind=object_kind::fitch_tree;object.load_number=0;
  const object_handle published{slot,object.generation,this};(void)output.detach();result=published;
  report.output_slot=slot;report.output_generation=object.generation;report.published=true;
}
} // namespace ogi_phylo::larch3
