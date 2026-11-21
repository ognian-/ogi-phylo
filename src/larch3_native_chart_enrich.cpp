#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_native_chart_enrich.hpp>
#include "larch3_workspace_detail.hpp"
#include "staged_graph_output.hpp"
#include "larch3_native_chart_enrich_response.hpp"
#include <string.h>

namespace ogi_phylo::larch3 {
namespace {
native_dag_chart_budget observed(const memory_budget& b) noexcept {
  return {b.limit(),b.current(),b.peak(),b.scratch_peak(),b.allocation_count(),b.tracked_copy_bytes()};
}
void observe_output(void* context,detail::staged_graph_observation phase,const memory_budget& b) noexcept {
  auto& out=*static_cast<native_dag_chart_budget*>(context);
  if(phase==detail::staged_graph_observation::after_graph_cleanup)out.current_bytes=b.current();else out=observed(b);
}
bool finite(uint64_t value) noexcept {return value&&value!=__UINT64_MAX__;}
bool narrow(uint64_t& value,uint64_t ceiling,error& err) noexcept {
  if(!finite(value)||!finite(ceiling))return fail(err,errc::invalid_graph,0,"context chart bounds must be positive finite values");
  if(value>ceiling)value=ceiling;return true;
}
bool copy_name(const char* source,char (&destination)[64]) noexcept {
  if(!source)return false;
  for(size_t i=0;i<sizeof(destination);++i){const auto c=static_cast<unsigned char>(source[i]);
    if(!c)return i!=0;
    const bool letter=(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';
    if(i==sizeof(destination)-1||(!letter&&(!i||c<'0'||c>'9')))return false;
    destination[i]=char(c);
  }
  return false;
}
}
bool workspace::chart_enrich(const char* destination,object_handle source_identity,object_handle witness_identity,
    const uint64_t* requested_roots,size_t count,uint64_t seed,uint64_t mode,object_handle& result,
    resident_native_chart_enrich_report& report,error& err,uint64_t starts,uint64_t max_source_variants,const char* response_path) noexcept {
  char name[64]{};const bool valid_name=copy_name(destination,name);
  const bool valid_roots=requested_roots&&count&&count<=native_context_portfolio_capacity;
  uint64_t roots[native_context_portfolio_capacity]{};
  if(valid_roots)memcpy(roots,requested_roots,count*sizeof(uint64_t));
  report=resident_native_chart_enrich_report{};err={};report.source_slot=source_identity.slot;report.source_generation=source_identity.generation;
  report.witness_slot=witness_identity.slot;report.witness_generation=witness_identity.generation;
  report.response_file.requested=response_path!=nullptr;report.response_file.limit_bytes=options_.enrich_response_bytes;
  report.requested_root_count=count;report.root_count=valid_roots?count:0;report.mode=mode;
  if(valid_roots)memcpy(report.roots,roots,count*sizeof(uint64_t));
  report.output_allowance=options_.native_chart.max_outputs;
  switch(options_.enrich_outside_preparation){
    case enrich_preparation_mode::active:report.policy.preparation_mode=native_context_preparation_mode::active;break;
    case enrich_preparation_mode::full_reference:report.policy.preparation_mode=native_context_preparation_mode::full_reference;break;
    default:return fail(err,errc::invalid_graph,0,"invalid chart enrich outside preparation mode");
  }
  report.policy.portfolio.region.enrich=mode!=0;report.policy.portfolio.region.warm_starts=mode==2;
  report.policy.portfolio.region.enrichment.seed=seed;report.policy.portfolio.region.enrichment.starts=starts;
  report.policy.portfolio.region.max_source_variants=max_source_variants;
  const auto started=clock_ns();
  struct timer {uint64_t& value;uint64_t start;~timer(){value=clock_ns()-start;}} elapsed{report.total_ns,started};
  if(!valid_name)return fail(err,errc::malformed,0,"invalid chart enrich output name");
  if(!valid_roots)return fail(err,errc::invalid_graph,0,"chart enrich needs 1..8 explicit runtime roots");
  for(size_t i=0;i<count;++i)for(size_t j=0;j<i;++j)if(roots[i]==roots[j])
    return fail(err,errc::invalid_graph,i,"chart_enrich requires distinct disjoint roots");
  if(mode>2||!starts||starts>native_context_max_starts||!max_source_variants||max_source_variants>native_context_chart_variant_capacity)
    return fail(err,errc::invalid_graph,0,"invalid chart enrich MODE/STARTS/VARIANTS controls");
  if(report.output_allowance!=1)return fail(err,errc::unsupported,0,"chart_enrich requires an output allowance of one");
  uint32_t slot{};if(!graph_slot(name,slot,err))return false;
  const auto* source=graph_view(source_identity,err);if(!source)return false;
  const auto* witness=graph_view(witness_identity,err);if(!witness)return false;
  if(objects_[source_identity.slot].kind==object_kind::anchored_fragment||
     objects_[witness_identity.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"chart enrich requires a complete ordinary source and whole witness");
  auto& policy=report.policy.portfolio.region;policy.chart=options_.native_chart.limits;
  if(policy.chart.cancellation.stop_possible()&&options_.cancellation.stop_possible()&&policy.chart.cancellation!=options_.cancellation)
    return fail(err,errc::invalid_graph,0,"context chart and workspace cancellation must use the same token");
  const auto stop=policy.chart.cancellation.stop_possible()?policy.chart.cancellation:options_.cancellation;
  policy.chart.cancellation={};
  policy.extraction.max_part_nodes=8192;policy.extraction.max_part_edges=32768;
  policy.enrichment.max_scan_ns=120000000000ULL;
  if(!narrow(policy.chart.max_nodes,options_.max_nodes,err)||!narrow(policy.chart.max_edges,options_.max_edges,err)||
     !finite(policy.chart.max_work)||!finite(policy.chart.max_combinations)||!finite(policy.chart.max_states)||!finite(policy.chart.max_patterns)||
     !narrow(policy.extraction.max_source_nodes,options_.max_nodes,err)||!narrow(policy.extraction.max_source_edges,options_.max_edges,err)||
     !narrow(policy.extraction.max_part_nodes,options_.max_nodes,err)||
     !narrow(policy.extraction.max_part_edges,options_.max_edges,err)||
     !narrow(policy.extraction.max_part_leaves,options_.max_search_leaves,err)||!narrow(policy.extraction.max_work,policy.chart.max_work,err)||
     !narrow(policy.boundary.max_nodes,options_.max_nodes,err)||!narrow(policy.boundary.max_target_leaves,options_.max_search_leaves,err)||
     !narrow(policy.boundary.max_classes,policy.chart.max_patterns,err)||!narrow(policy.boundary.max_work,policy.chart.max_work,err)||
     !narrow(policy.enrichment.max_nodes,options_.max_nodes,err)||!narrow(policy.enrichment.max_target_leaves,options_.max_search_leaves,err)||
     !narrow(policy.enrichment.max_classes,policy.chart.max_patterns,err)||!narrow(policy.enrichment.max_work,policy.chart.max_work,err)||
     !narrow(policy.enrichment.max_publication_work,options_.max_node_site_work,err)||
     !narrow(policy.enrichment.outcomes.max_work,policy.chart.max_work,err)||
     !narrow(policy.enrichment.outcomes.max_publication_work,options_.max_node_site_work,err)||
     !narrow(policy.matching_work,policy.chart.max_work,err)||!narrow(policy.graft_work,options_.max_node_site_work,err)||
     !narrow(policy.role_bytes,options_.controller_bytes,err)||!narrow(policy.role_bytes,options_.score_bytes,err)||
     !narrow(policy.role_bytes,options_.working_bytes,err)||!narrow(policy.merge_bytes,options_.merge_bytes,err)||
     !narrow(policy.assignment.tile_sites,options_.tile_sites,err)||!narrow(policy.assignment.max_active_sites,options_.max_active_sites,err)||
     !narrow(policy.assignment.max_node_site_work,options_.max_node_site_work,err)||!finite(options_.output_bytes)||!finite(policy.aggregate_bytes)){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"invalid context chart numerical/provider limits");return false;
  }
  policy.assignment.genome_access=options_.genome_access;policy.assignment.emission=options_.emission;
  if(policy.assignment.max_journal_entries>options_.max_journal_entries)policy.assignment.max_journal_entries=options_.max_journal_entries;
  auto& batch=report.policy.portfolio;
  if(!narrow(batch.shared_bytes,options_.controller_bytes,err)||!narrow(batch.shared_bytes,options_.score_bytes,err)||
     !narrow(batch.shared_bytes,options_.working_bytes,err)||!narrow(batch.boundary_bytes,options_.controller_bytes,err)||
     !narrow(batch.boundary_bytes,options_.score_bytes,err)||!narrow(batch.boundary_bytes,options_.working_bytes,err)||
     !narrow(batch.retained_bytes,options_.working_bytes,err)||!narrow(batch.retained_bytes,options_.output_bytes,err)||
     !narrow(batch.witness.max_nodes,options_.max_nodes,err)||!narrow(batch.witness.max_classes,policy.chart.max_patterns,err)||
     !narrow(batch.shared_work_limit,options_.max_node_site_work,err)||
     !narrow(batch.witness.max_work,batch.shared_work_limit,err)||!finite(batch.aggregate_bytes)){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"invalid chart enrich shared/retained limits");return false;
  }
  auto& enrich=report.policy;
  if(!narrow(enrich.local_family_bytes,options_.working_bytes,err)||!narrow(enrich.local_family_bytes,options_.output_bytes,err)||
     !narrow(enrich.local_emission_work,options_.max_node_site_work,err)||
     !narrow(enrich.composition.max_nodes,options_.max_nodes,err)||!narrow(enrich.composition.max_edges,options_.max_edges,err)||
     !narrow(enrich.composition.max_work,options_.max_node_site_work,err)||
     (enrich.capture.max_candidates&&!narrow(enrich.capture.max_work,policy.chart.max_work,err)))return false;
  const auto held=reserved_bytes();
  if(held==__UINT64_MAX__)return fail(err,errc::overflow,0,"workspace reservation overflows before chart_enrich");
  if(held>=options_.aggregate_bytes)return fail(err,errc::resource_limit,0,"no workspace aggregate capacity for chart_enrich");
  const auto available=options_.aggregate_bytes-held;
  if(batch.aggregate_bytes>available)batch.aggregate_bytes=available;
  if(policy.aggregate_bytes>batch.aggregate_bytes)policy.aggregate_bytes=batch.aggregate_bytes;
  native_chart_response_file response_file{report.response_file};
  bool file_admitted=false;
  if(response_path){
    uint64_t primary_bytes{};
    if(!native_context_enrich_reservation(enrich,options_.output_bytes,primary_bytes,err))return false;
    const auto extra=native_chart_response_file::reservation_bytes();
    if(extra<=batch.aggregate_bytes-primary_bytes){
      file_admitted=true;report.response_file.reserved_bytes=extra;batch.aggregate_bytes-=extra;
      if(policy.aggregate_bytes>batch.aggregate_bytes)policy.aggregate_bytes=batch.aggregate_bytes;
      enrich.response_capture=response_file.capture();
    }else {
      report.response_file.refused=true;
      fail(report.response_file.problem,errc::resource_limit,extra,"optional response file owner exceeds workspace capacity");
    }
  }
  if(!native_context_enrich_reservation(enrich,options_.output_bytes,report.private_reserved_bytes,err))return false;
  if(file_admitted&&!checked_add(report.private_reserved_bytes,native_chart_response_file::reservation_bytes(),report.private_reserved_bytes))
    return fail(err,errc::overflow,0,"response file reservation overflows");
  if(!admission(report.private_reserved_bytes,false,err))return false;
  if(!checked_add(held,report.private_reserved_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"chart_enrich reservation overflows");
  detail::staged_graph_output output{*memory_,{&report.output,observe_output}};
  if(file_admitted){error optional_error{};
    (void)response_file.open(response_path,options_.enrich_response_bytes,report,*witness,optional_error);
    enrich.response_capture=response_file.capture();
  }
  const bool okay=[&]() noexcept {
    if(stop.stop_requested()){report.cancelled=true;return fail(err,errc::resource_limit,0,"chart_enrich cancelled before native work");}
    if(!output.create(options_.output_bytes,err))return false;
    const load_options output_options{.memory=output.budget(),.storage=options_.storage,.workers=1,
      .max_nodes=enrich.composition.max_nodes,.max_edges=enrich.composition.max_edges};
    report.attempted=true;
    if(!run_native_context_enrich(*source,*witness,roots,count,*output.value(),output_options,enrich,report.enrichment,err,stop))return false;
    const auto& p=report.enrichment;
    if(!p.family_published||!p.contains_checked_witness||!p.preparation.witness_verified||!p.preparation.observations_verified||
       p.local_families!=count||!p.composition.completed||!p.composition.validated||p.composition.requested!=count||p.composition.matched!=count||
       p.whole_score_available||p.whole_verified||p.composition.whole_score_available||
       !output.value()->finalized||output.value()->root>=output.value()->nodes.size()||
       output.value()->nodes[output.value()->root].kind!=node_kind::ua)
      return fail(err,errc::invalid_graph,0,"chart_enrich lacks a complete validated identity-containing grammar");
    for(size_t i=0;i<count;++i){const auto& search=p.local[i].search;
      if(search.published||search.whole_verified||search.outcomes.published||search.outcomes.sink_calls)
        return fail(err,errc::invalid_graph,i,"chart_enrich local search performed a whole publication");
    }
    report.output_nodes=output.value()->nodes.size();report.output_edges=output.value()->edges.size();
    auto& object=objects_[slot];memcpy(object.name,name,strlen(name)+1);object.value=output.value();object.private_budget=output.budget();
    object.kind=object_kind::merged_result;object.load_number=0;(void)output.detach();
    report.output_slot=slot;report.output_generation=object.generation;report.published=true;
    result={slot,object.generation,this};return true;
  }();
  if(response_path)response_file.finish(okay,report);
  report.policy.response_capture.sink=nullptr;report.policy.response_capture.context=nullptr;
  if(!report.published)output.clear();report.cancelled=report.cancelled||report.enrichment.cancelled;return okay;
}
} // namespace ogi_phylo::larch3
