#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_native_chart_context.hpp>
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
bool workspace::chart_context(const char* destination,object_handle source_identity,object_handle witness_identity,
    uint64_t source_root,object_handle& result,resident_native_chart_context_report& report,error& err) noexcept {
  return chart_context(destination,source_identity,witness_identity,source_root,result,report,err,true,8);
}
bool workspace::chart_context(const char* destination,object_handle source_identity,object_handle witness_identity,
    uint64_t source_root,object_handle& result,resident_native_chart_context_report& report,error& err,
    bool enrich,uint64_t max_source_variants) noexcept {
  char name[64]{};const bool valid_name=copy_name(destination,name);
  report={};err={};report.source_slot=source_identity.slot;report.source_generation=source_identity.generation;
  report.witness_slot=witness_identity.slot;report.witness_generation=witness_identity.generation;report.source_root=source_root;
  report.output_allowance=options_.native_chart.max_outputs;
  report.policy.enrich=enrich;report.policy.max_source_variants=max_source_variants;
  const auto started=clock_ns();
  struct timer {uint64_t& value;uint64_t start;~timer(){value=clock_ns()-start;}} elapsed{report.total_ns,started};
  if(!valid_name)return fail(err,errc::malformed,0,"invalid context chart output name");
  if(!max_source_variants||max_source_variants>native_context_chart_variant_capacity)
    return fail(err,errc::invalid_graph,0,"context chart VARIANTS must be in 1..16");
  if(report.output_allowance!=1)return fail(err,errc::unsupported,0,"chart_context requires an output allowance of one");
  uint32_t slot{};if(!graph_slot(name,slot,err))return false;
  const auto* source=graph_view(source_identity,err);if(!source)return false;
  const auto* witness=graph_view(witness_identity,err);if(!witness)return false;
  if(objects_[source_identity.slot].kind==object_kind::anchored_fragment||
     objects_[witness_identity.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"context chart requires a complete ordinary source and whole witness");
  auto& policy=report.policy;policy.chart=options_.native_chart.limits;
  if(policy.chart.cancellation.stop_possible()&&options_.cancellation.stop_possible()&&policy.chart.cancellation!=options_.cancellation)
    return fail(err,errc::invalid_graph,0,"context chart and workspace cancellation must use the same token");
  const auto stop=policy.chart.cancellation.stop_possible()?policy.chart.cancellation:options_.cancellation;
  policy.chart.cancellation={};
  policy.extraction.max_part_nodes=8192;policy.extraction.max_part_edges=32768;
  policy.enrichment.max_scan_ns=120000000000ULL;
  if(!narrow(policy.chart.max_nodes,options_.max_nodes,err)||!narrow(policy.chart.max_edges,options_.max_edges,err)||
     !finite(policy.chart.max_work)||!finite(policy.chart.max_combinations)||!finite(policy.chart.max_states)||!finite(policy.chart.max_patterns)||
     !narrow(policy.extraction.max_source_nodes,options_.max_nodes,err)||!narrow(policy.extraction.max_source_edges,options_.max_edges,err)||
     !narrow(policy.extraction.max_part_nodes,options_.max_nodes,err)||!narrow(policy.extraction.max_part_nodes,policy.chart.max_nodes,err)||
     !narrow(policy.extraction.max_part_edges,options_.max_edges,err)||!narrow(policy.extraction.max_part_edges,policy.chart.max_edges,err)||
     !narrow(policy.extraction.max_part_leaves,options_.max_search_leaves,err)||!narrow(policy.extraction.max_work,policy.chart.max_work,err)||
     !narrow(policy.boundary.max_nodes,options_.max_nodes,err)||!narrow(policy.boundary.max_target_leaves,options_.max_search_leaves,err)||
     !narrow(policy.boundary.max_classes,policy.chart.max_patterns,err)||!narrow(policy.boundary.max_work,policy.chart.max_work,err)||
     !narrow(policy.enrichment.max_nodes,options_.max_nodes,err)||!narrow(policy.enrichment.max_target_leaves,options_.max_search_leaves,err)||
     !narrow(policy.enrichment.max_classes,policy.chart.max_patterns,err)||!narrow(policy.enrichment.max_work,policy.chart.max_work,err)||
     !narrow(policy.enrichment.max_publication_work,policy.chart.max_work,err)||
     !narrow(policy.enrichment.outcomes.max_work,policy.chart.max_work,err)||
     !narrow(policy.enrichment.outcomes.max_publication_work,policy.chart.max_work,err)||
     !narrow(policy.matching_work,policy.chart.max_work,err)||!narrow(policy.graft_work,policy.chart.max_work,err)||
     !narrow(policy.role_bytes,options_.controller_bytes,err)||!narrow(policy.role_bytes,options_.score_bytes,err)||
     !narrow(policy.role_bytes,options_.working_bytes,err)||!narrow(policy.merge_bytes,options_.merge_bytes,err)||
     !narrow(policy.assignment.tile_sites,options_.tile_sites,err)||!narrow(policy.assignment.max_active_sites,options_.max_active_sites,err)||
     !narrow(policy.assignment.max_node_site_work,options_.max_node_site_work,err)||!finite(options_.output_bytes)||!finite(policy.aggregate_bytes)){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"invalid context chart numerical/provider limits");return false;
  }
  policy.assignment.genome_access=options_.genome_access;policy.assignment.emission=options_.emission;
  if(policy.assignment.max_journal_entries>options_.max_journal_entries)policy.assignment.max_journal_entries=options_.max_journal_entries;
  const auto held=reserved_bytes();
  if(held==__UINT64_MAX__)return fail(err,errc::overflow,0,"workspace reservation overflows before context chart");
  if(held>=options_.aggregate_bytes)return fail(err,errc::resource_limit,0,"no workspace aggregate capacity for context chart");
  const auto available=options_.aggregate_bytes-held;
  if(policy.aggregate_bytes>available)policy.aggregate_bytes=available;
  if(!native_context_chart_reservation(policy,options_.output_bytes,report.private_reserved_bytes,err)||
     !admission(report.private_reserved_bytes,false,err))return false;
  if(!checked_add(held,report.private_reserved_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"context chart reservation overflows");
  detail::staged_graph_output output{*memory_,{&report.output,observe_output}};
  const auto stopped=[&]() noexcept {
    if(!stop.stop_requested())return false;report.cancelled=true;
    return fail(err,errc::resource_limit,0,"context chart cancelled before publication"),true;
  };
  const bool okay=[&]() noexcept {
    if(stopped()||!output.create(options_.output_bytes,err))return false;
    const load_options output_options{.memory=output.budget(),.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    report.attempted=true;
    if(!run_native_context_chart(*source,*witness,source_root,*output.value(),output_options,policy,report.context,err,stop))return false;
    if(!report.context.published||!report.context.whole_verified||!output.value()->finalized||
       output.value()->root>=output.value()->nodes.size()||
       output.value()->nodes[output.value()->root].kind!=node_kind::ua||
       report.context.producer==native_context_chart_producer::none)
      return fail(err,errc::invalid_graph,0,"context chart lacks a complete whole-verified checkpoint");
    if(stopped())return false;
    auto& object=objects_[slot];memcpy(object.name,name,strlen(name)+1);object.value=output.value();object.private_budget=output.budget();
    object.kind=object_kind::fitch_tree;object.load_number=0;(void)output.detach();
    report.output_slot=slot;report.output_generation=object.generation;report.published=true;
    result={slot,object.generation,this};return true;
  }();
  if(!report.published)output.clear();report.cancelled=report.cancelled||report.context.cancelled;return okay;
}
} // namespace ogi_phylo::larch3
