#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_native_chart_part.hpp>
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
bool positive_finite(uint64_t n) noexcept {return n&&n!=__UINT64_MAX__;}
bool narrow(uint64_t& value,uint64_t ceiling,error& err) noexcept {
  if(!positive_finite(value)||!positive_finite(ceiling))
    return fail(err,errc::invalid_graph,0,"chart part bounds must be positive finite values");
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
struct timer {uint64_t& value;uint64_t start;~timer(){value=clock_ns()-start;}};
}
bool workspace::plan_native_chart_parts(object_handle source_identity,const native_chart_part_selection_limits& requested,
    resident_native_chart_part_plan_report& report,error& err) noexcept {
  const auto policy=requested;report={};err={};report.policy=policy;
  report.source_slot=source_identity.slot;report.source_generation=source_identity.generation;
  timer elapsed{report.total_ns,clock_ns()};
  const auto* source=graph_view(source_identity,err);if(!source)return false;
  if(objects_[source_identity.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"chart part planning requires a complete ordinary source");
  auto& limits=report.policy;
  if(!narrow(limits.max_source_nodes,options_.max_nodes,err)||!narrow(limits.max_source_edges,options_.max_edges,err)||
     !narrow(limits.max_work,options_.native_chart.limits.max_work,err)||
     !narrow(limits.max_leaves,options_.max_search_leaves,err)||!positive_finite(limits.min_leaves)||
     limits.min_leaves>limits.max_leaves||!limits.max_parts||limits.max_parts>native_chart_part_capacity||
     !positive_finite(limits.multiplicity_cap)||!positive_finite(options_.score_bytes)){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"invalid chart part selection/query limits");return false;
  }
  if(!admission(options_.score_bytes,false,err))return false;
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"chart part planning reservation overflows");
  memory_budget query{options_.score_bytes};report.attempted=true;
  const bool okay=ogi_phylo::plan_native_chart_parts(*source,query,limits,report.plan,err,options_.cancellation);
  report.query=observed(query);return okay;
}
bool workspace::extract_native_chart_part(const char* destination,object_handle source_identity,uint64_t source_root,
    const native_chart_part_extraction_limits& requested,object_handle& result,
    resident_native_chart_part_extraction_report& report,error& err) noexcept {
  const auto policy=requested;char name[64]{};const bool valid_name=copy_name(destination,name);
  report={};err={};report.policy=policy;report.source_slot=source_identity.slot;
  report.source_generation=source_identity.generation;report.extraction.source_root=source_root;
  timer elapsed{report.total_ns,clock_ns()};
  if(!valid_name)return fail(err,errc::malformed,0,"invalid chart part output name");
  uint32_t slot{};if(!graph_slot(name,slot,err))return false;
  const auto* source=graph_view(source_identity,err);if(!source)return false;
  if(objects_[source_identity.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"chart part extraction requires a complete ordinary source");
  auto& limits=report.policy;
  if(!narrow(limits.max_source_nodes,options_.max_nodes,err)||!narrow(limits.max_source_edges,options_.max_edges,err)||
     !narrow(limits.max_part_nodes,options_.max_nodes,err)||!narrow(limits.max_part_edges,options_.max_edges,err)||
     !narrow(limits.max_part_leaves,options_.max_search_leaves,err)||
     !narrow(limits.max_work,options_.native_chart.limits.max_work,err)||
     !positive_finite(options_.score_bytes)||!positive_finite(options_.output_bytes)){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"invalid chart part extraction/provider limits");return false;
  }
  uint64_t extra{};
  if(!checked_add(options_.score_bytes,options_.output_bytes,extra))
    return fail(err,errc::overflow,0,"chart part extraction private reservation overflows");
  if(!admission(extra,false,err))return false;
  if(!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"chart part extraction reservation overflows");
  memory_budget query{options_.score_bytes};
  detail::staged_graph_output stage{*memory_,{&report.output,observe_output}};
  const bool okay=[&]() noexcept {
    if(options_.cancellation.stop_requested())return fail(err,errc::resource_limit,0,"chart part extraction cancelled before native work");
    if(!stage.create(options_.output_bytes,err))return false;
    const load_options output_options{.memory=stage.budget(),.storage=options_.storage,.workers=1,
      .max_nodes=limits.max_part_nodes,.max_edges=limits.max_part_edges};
    report.attempted=true;
    if(!ogi_phylo::extract_native_chart_part(*source,source_root,*stage.value(),output_options,query,limits,
        report.extraction,err,nullptr,nullptr,options_.cancellation))return false;
    const auto& output=*stage.value();
    if(!report.extraction.completed||!report.extraction.validated||!output.finalized||output.root>=output.nodes.size())
      return fail(err,errc::invalid_graph,0,"chart part extraction lacks a complete validated ordinary graph");
    const auto& ua=output.nodes[output.root];
    if(ua.kind!=node_kind::ua||ua.outgoing_count!=1||ua.outgoing_begin>=output.outgoing.size())
      return fail(err,errc::invalid_graph,output.root,"chart part extraction lacks one ordinary reference-UA attachment");
    const auto root_edge=output.outgoing[ua.outgoing_begin];
    if(root_edge>=output.edges.size()||output.edges[root_edge].child>=output.nodes.size())
      return fail(err,errc::invalid_graph,root_edge,"chart part extraction has an invalid local root");
    report.local_root=output.edges[root_edge].child;
    if(options_.cancellation.stop_requested())return fail(err,errc::resource_limit,0,"chart part extraction cancelled before publication");
    auto& object=objects_[slot];memcpy(object.name,name,strlen(name)+1);
    object.value=stage.value();object.private_budget=stage.budget();object.kind=object_kind::merged_result;object.load_number=0;
    (void)stage.detach();report.output_slot=slot;report.output_generation=object.generation;report.published=true;
    result={slot,object.generation,this};return true;
  }();
  if(!report.published)stage.clear();report.query=observed(query);return okay;
}
} // namespace ogi_phylo::larch3
