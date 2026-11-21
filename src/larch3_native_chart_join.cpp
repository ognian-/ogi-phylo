#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_native_chart_join.hpp>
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
  if(!finite(value)||!finite(ceiling))return fail(err,errc::invalid_graph,0,"chart join bounds must be positive finite values");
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
bool semantic_error(errc code) noexcept {return code==errc::invalid_graph||code==errc::malformed;}
}
bool workspace::chart_join(const char* destination,object_handle family_identity,object_handle witness_identity,
    const uint64_t* requested_carriers,size_t count,object_handle& result,resident_native_chart_join_report& report,error& err) noexcept {
  char name[64]{};const bool valid_name=copy_name(destination,name);
  const bool valid_carriers=requested_carriers&&count&&count<=native_context_joint_capacity;
  uint64_t carriers[native_context_joint_capacity]{};
  if(valid_carriers)memcpy(carriers,requested_carriers,count*sizeof(uint64_t));
  report=resident_native_chart_join_report{};err={};report.family_slot=family_identity.slot;report.family_generation=family_identity.generation;
  report.witness_slot=witness_identity.slot;report.witness_generation=witness_identity.generation;
  report.requested_carrier_count=count;report.carrier_count=valid_carriers?count:0;
  if(valid_carriers)memcpy(report.carriers,carriers,count*sizeof(uint64_t));
  report.output_allowance=options_.native_chart.max_outputs;
  struct timer {uint64_t& value;uint64_t start{clock_ns()};~timer(){value=clock_ns()-start;}} elapsed{report.total_ns};
  if(!valid_name)return fail(err,errc::malformed,0,"invalid chart join output name");
  if(!valid_carriers)return fail(err,errc::invalid_graph,0,"chart_join needs 1..8 explicit original-W runtime carriers");
  for(size_t i=0;i<count;++i)for(size_t j=0;j<i;++j)if(carriers[i]==carriers[j])
    return fail(err,errc::invalid_graph,i,"chart_join requires distinct disjoint carriers");
  if(report.output_allowance!=1)return fail(err,errc::unsupported,0,"chart_join requires an output allowance of one");
  uint32_t slot{};if(!graph_slot(name,slot,err))return false;
  const auto* family=graph_view(family_identity,err);if(!family)return false;
  const auto* witness=graph_view(witness_identity,err);if(!witness)return false;
  if(objects_[family_identity.slot].kind==object_kind::anchored_fragment||
     objects_[witness_identity.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"chart_join requires an ordinary whole family and original whole witness");
  if(family->nodes.size()>options_.max_nodes||family->edges.size()>options_.max_edges||
     witness->nodes.size()>options_.max_nodes||witness->edges.size()>options_.max_edges)
    return fail(err,errc::resource_limit,0,"chart_join input exceeds workspace graph bounds");
  auto& policy=report.policy;policy.chart=options_.native_chart.limits;
  if(policy.chart.cancellation.stop_possible()&&options_.cancellation.stop_possible()&&policy.chart.cancellation!=options_.cancellation)
    return fail(err,errc::invalid_graph,0,"chart join and workspace cancellation must use the same token");
  const auto stop=policy.chart.cancellation.stop_possible()?policy.chart.cancellation:options_.cancellation;
  policy.chart.cancellation={};
  if(!narrow(policy.chart.max_nodes,options_.max_nodes,err)||!narrow(policy.chart.max_edges,options_.max_edges,err)||
     !finite(policy.chart.max_work)||!finite(policy.chart.max_combinations)||!finite(policy.chart.max_states)||!finite(policy.chart.max_patterns)||
     !narrow(policy.max_active_nodes,options_.max_nodes,err)||!narrow(policy.max_terminals,options_.max_nodes,err)||
     !narrow(policy.preparation_work,options_.max_node_site_work,err)||!narrow(policy.profile_work,options_.max_node_site_work,err)||
     !narrow(policy.expansion_work,options_.max_node_site_work,err)||
     !narrow(policy.role_bytes,options_.controller_bytes,err)||!narrow(policy.role_bytes,options_.score_bytes,err)||
     !narrow(policy.role_bytes,options_.working_bytes,err)||!narrow(policy.retained_bytes,options_.working_bytes,err)||
     !narrow(policy.retained_bytes,options_.output_bytes,err)||!finite(policy.aggregate_bytes)||!finite(options_.output_bytes)||
     !narrow(policy.assignment.tile_sites,options_.tile_sites,err)||!narrow(policy.assignment.max_active_sites,options_.max_active_sites,err)||
     !narrow(policy.assignment.max_node_site_work,options_.max_node_site_work,err)){
    if(err.code==errc::none)fail(err,errc::invalid_graph,0,"invalid chart join numerical/provider limits");return false;
  }
  policy.assignment.genome_access=options_.genome_access;policy.assignment.emission=options_.emission;
  if(policy.assignment.max_journal_entries>options_.max_journal_entries)policy.assignment.max_journal_entries=options_.max_journal_entries;
  const auto held=reserved_bytes();
  if(held==__UINT64_MAX__)return fail(err,errc::overflow,0,"workspace reservation overflows before chart_join");
  if(held>=options_.aggregate_bytes)return fail(err,errc::resource_limit,0,"no workspace aggregate capacity for chart_join");
  const auto available=options_.aggregate_bytes-held;if(policy.aggregate_bytes>available)policy.aggregate_bytes=available;
  if(!native_context_joint_reservation(policy,options_.output_bytes,report.private_reserved_bytes,err)||
     !admission(report.private_reserved_bytes,false,err))return false;
  if(!checked_add(held,report.private_reserved_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"chart_join reservation overflows");
  detail::staged_graph_output output{*memory_,{&report.output,observe_output}};
  const bool okay=[&]() noexcept {
    if(stop.stop_requested()){report.cancelled=true;return fail(err,errc::resource_limit,0,"chart_join cancelled before native work");}
    if(!output.create(options_.output_bytes,err))return false;
    const load_options output_options{.memory=output.budget(),.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    report.attempted=true;
    if(!run_native_context_joint_chart(*family,*witness,carriers,count,*output.value(),output_options,policy,report.joint,err,stop))return false;
    const auto& j=report.joint;
    if(semantic_error(j.deferred_error.code)){err=j.deferred_error;return false;}
    if(!j.published||!j.whole_verified||!j.baseline_verified||j.best_total>j.baseline_total||
       (j.baseline_kept&&(j.strict_winner||j.best_total!=j.baseline_total||j.best_ua!=j.baseline_ua))||
       (!j.baseline_kept&&(!j.strict_winner||j.best_total>=j.baseline_total||!j.output_family_member_verified||!j.expanded))||
       !output.value()->finalized||output.value()->root>=output.value()->nodes.size()||
       output.value()->nodes[output.value()->root].kind!=node_kind::ua)
      return fail(err,errc::invalid_graph,0,"chart_join lacks an owned verified baseline or strict family winner");
    report.output_nodes=output.value()->nodes.size();report.output_edges=output.value()->edges.size();
    auto& object=objects_[slot];memcpy(object.name,name,strlen(name)+1);object.value=output.value();object.private_budget=output.budget();
    object.kind=object_kind::fitch_tree;object.load_number=0;(void)output.detach();
    report.output_slot=slot;report.output_generation=object.generation;report.published=true;
    result={slot,object.generation,this};return true;
  }();
  if(!report.published)output.clear();report.cancelled=report.cancelled||report.joint.cancelled;return okay;
}
} // namespace ogi_phylo::larch3
