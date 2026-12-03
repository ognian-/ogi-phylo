#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_native_chart_part.hpp>
#include "staged_graph_output.hpp"
#include <ogi/new.hpp>
#include <string.h>

namespace ogi_phylo::larch3 {
namespace {
native_dag_chart_budget observed(const memory_budget& b) noexcept {
  return {b.limit(),b.current(),b.peak(),b.scratch_peak(),b.allocation_count(),b.tracked_copy_bytes()};
}
void observe_output(void* context,detail::staged_graph_observation phase,const memory_budget& budget) noexcept {
  auto& out=static_cast<resident_native_dag_chart_report*>(context)->output;
  if(phase==detail::staged_graph_observation::after_graph_cleanup)out.current_bytes=budget.current();else out=observed(budget);
}
bool name_valid(const char* name) noexcept {
  if(!name||!*name)return false;
  const auto letter=[](unsigned char c) noexcept {return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';};
  if(!letter(*name))return false;
  for(size_t i=0;name[i];++i)if(i>=63||(!letter(name[i])&&(name[i]<'0'||name[i]>'9')))return false;
  return true;
}
ogi::stop_token cancellation(const workspace_options& options) noexcept {
  return options.native_chart.limits.cancellation.stop_possible()?options.native_chart.limits.cancellation:options.cancellation;
}
}
struct workspace::native_chart_session_owner {
  char name[64]{};object_handle source{};native_dag_chart_policy policy{};
  dag_fitch_chart_extension_limits extension_policy{};
  memory_budget controller,scratch;
  resident_native_dag_chart_report last{};
  struct checked_publication {
    object_handle output{},source{};
    uint64_t total{},ua{};
  } checked;
  bool finish_attempted{},checkpoint_attempted{},poisoned{};
  dag_fitch_chart value;
  native_chart_session_owner(uint64_t bytes,uint64_t query) noexcept:controller{bytes},scratch{query}{}
};
const char* workspace::native_chart_session_name() const noexcept {
  return native_chart_session_?native_chart_session_->name:nullptr;
}
bool workspace::native_chart_name_is(const char* name) const noexcept {
  return name&&native_chart_session_&&!strcmp(name,native_chart_session_->name);
}
bool workspace::native_chart_source_is(object_handle handle) const noexcept {
  return native_chart_session_&&handle.owner==this&&handle.slot==native_chart_session_->source.slot&&
    handle.generation==native_chart_session_->source.generation;
}
uint64_t workspace::native_chart_session_reserved_bytes() const noexcept {
  uint64_t bytes{};return !native_chart_session_?0:
    checked_add(native_chart_session_->controller.limit(),native_chart_session_->scratch.limit(),bytes)?bytes:__UINT64_MAX__;
}
uint64_t workspace::native_chart_session_owned_bytes() const noexcept {
  uint64_t bytes{};return !native_chart_session_?0:
    checked_add(native_chart_session_->controller.current(),native_chart_session_->scratch.current(),bytes)?bytes:__UINT64_MAX__;
}
uint64_t workspace::native_chart_session_peak_bytes() const noexcept {
  uint64_t bytes{};return !native_chart_session_?0:
    checked_add(native_chart_session_->controller.peak(),native_chart_session_->scratch.peak(),bytes)?bytes:__UINT64_MAX__;
}
void workspace::clear_native_chart_session() noexcept {
  if(native_chart_session_){auto* owner=native_chart_session_;native_chart_session_=nullptr;
    owner->~native_chart_session_owner();memory_->deallocate(owner);}
  if(native_chart_session_generation_!=__UINT64_MAX__)++native_chart_session_generation_;
}
bool workspace::valid_native_chart_session(native_chart_session_handle handle,error& err) const noexcept {
  return (handle.owner==this&&native_chart_session_&&handle.generation==native_chart_session_generation_)||
    fail(err,errc::invalid_graph,0,"invalid, foreign or stale native chart session handle");
}
bool workspace::lookup_native_chart_session(const char* name,native_chart_session_handle& result,error& err) const noexcept {
  err={};
  if(!name_valid(name))return fail(err,errc::malformed,0,"invalid native chart session name");
  if(!native_chart_session_||strcmp(name,native_chart_session_->name))
    return fail(err,errc::invalid_graph,0,"unknown native chart session");
  result={native_chart_session_generation_,this};return true;
}
bool workspace::describe_native_chart_session(resident_native_chart_session_report& report,error& err) const noexcept {
  if(!native_chart_session_)return fail(err,errc::invalid_graph,0,"native chart session is unavailable");
  const auto& owner=*native_chart_session_;if(!graph_view(owner.source,err))return false;
  resident_native_chart_session_report r{};r.session={native_chart_session_generation_,this};r.active=true;
  r.operation=owner.last;r.operation.policy=owner.policy;
  r.operation.source_slot=owner.source.slot;r.operation.source_generation=owner.source.generation;
  r.extension_policy=owner.extension_policy;
  error inspection{};dag_fitch_chart_metrics current{};
  if(owner.value.inspect(current,inspection))r.operation.chart=current;
  else if(owner.last.chart.initialized){err=inspection;return false;}
  r.operation.controller=observed(owner.controller);r.operation.scratch=observed(owner.scratch);
  r.operation.reserved_bytes=reserved_bytes();classify_native_chart_report(r.operation);
  if(owner.poisoned){r.operation.outcome=native_dag_chart_outcome::invalid;r.operation.score_available=false;}
  const bool valid_certificate=!owner.poisoned&&r.operation.outcome!=native_dag_chart_outcome::invalid&&
    r.operation.outcome!=native_dag_chart_outcome::unsupported;
  r.family_lower_bound_available=valid_certificate&&r.operation.chart.lower_bound_available;
  r.family_lower_bound=r.operation.chart.lower_bound;r.relaxed_lower_bound=r.operation.chart.relaxed_lower_bound;
  r.native_upper_bound_available=valid_certificate&&r.operation.chart.witness_available;
  r.native_upper_bound=r.operation.chart.best_score;r.finish_attempted=owner.finish_attempted;
  r.checkpoint_attempted=owner.checkpoint_attempted;
  r.checked_upper_bound_available=owner.checked.output.owner==this;
  if(r.checked_upper_bound_available){
    r.checked_upper_bound=owner.checked.total;r.checked_ua=owner.checked.ua;
    r.checked_output_slot=owner.checked.output.slot;r.checked_output_generation=owner.checked.output.generation;
    r.checked_source_slot=owner.checked.source.slot;r.checked_source_generation=owner.checked.source.generation;
    if(r.checked_output_slot<16){const auto& output=objects_[r.checked_output_slot];
      r.checked_witness_current=output.value&&output.generation==r.checked_output_generation;
      if(r.operation.published&&r.checked_witness_current&&output.private_budget)r.operation.output=observed(*output.private_budget);
    }
    if(r.operation.published&&!r.checked_witness_current)r.operation.output.current_bytes=0;
  }
  r.operation.attempted=false;r.operation.total_ns=0;report=r;return true;
}
bool workspace::inspect_native_chart_session(native_chart_session_handle handle,resident_native_chart_session_report& report,error& err) const noexcept {
  err={};return valid_native_chart_session(handle,err)&&describe_native_chart_session(report,err);
}
bool workspace::begin_native_chart_session(const char* name,object_handle source,native_chart_session_handle& result,
    resident_native_chart_session_report& report,error& err) noexcept {
  report=resident_native_chart_session_report{};err={};const auto started=clock_ns();auto& operation=report.operation;
  operation.outcome=native_dag_chart_outcome::invalid;
  operation.policy=options_.native_chart;operation.source_slot=source.slot;operation.source_generation=source.generation;
  if(native_chart_session_)return fail(err,errc::invalid_graph,0,"a native chart session already exists; chart_end before begin");
  if(native_chart_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"native chart generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  const auto* graph=graph_view(source,err);if(!graph)return false;
  if(objects_[source.slot].kind==object_kind::anchored_fragment){operation.outcome=native_dag_chart_outcome::unsupported;
    return fail(err,errc::unsupported,0,"native chart requires a complete ordinary source");}
  if(!graph->finalized||graph->root>=graph->nodes.size())return fail(err,errc::invalid_graph,0,"native chart source is not finalized");
  operation.outcome=native_dag_chart_outcome::incomplete_no_witness;
  if(graph->nodes.size()>options_.max_nodes||graph->edges.size()>options_.max_edges)
    return fail(err,errc::resource_limit,0,"native chart source exceeds workspace bounds");
  if(operation.policy.max_outputs>1)return fail(err,errc::invalid_graph,0,"native chart session output allowance must be zero or one");
  if(operation.policy.limits.cancellation.stop_possible()&&options_.cancellation.stop_possible()&&
     operation.policy.limits.cancellation!=options_.cancellation)
    return fail(err,errc::invalid_graph,0,"native chart and workspace cancellation must use the same token");
  if(!options_.controller_bytes||!options_.score_bytes)return fail(err,errc::resource_limit,0,"native chart needs positive held budgets");
  uint64_t extra{};if(!checked_add(options_.controller_bytes,options_.score_bytes,extra))
    return fail(err,errc::overflow,0,"native chart session reservation overflows");
  if(!admission(extra,false,err))return false;
  if(!checked_add(reserved_bytes(),extra,operation.reserved_bytes))return fail(err,errc::overflow,0,"native chart live reservation overflows");
  auto* allocation=memory_->allocate(sizeof(native_chart_session_owner),err);if(!allocation)return false;
  auto* owner=::new(allocation) native_chart_session_owner{options_.controller_bytes,options_.score_bytes};
  owner->source=source;owner->policy=operation.policy;owner->policy.limits.cancellation={};
  auto& extension=owner->extension_policy;
  if(extension.max_nodes>owner->policy.limits.max_nodes)extension.max_nodes=owner->policy.limits.max_nodes;
  if(extension.max_nodes>options_.max_nodes)extension.max_nodes=options_.max_nodes;
  if(extension.max_edges>owner->policy.limits.max_edges)extension.max_edges=owner->policy.limits.max_edges;
  if(extension.max_edges>options_.max_edges)extension.max_edges=options_.max_edges;
  if(extension.max_work>options_.max_node_site_work)extension.max_work=options_.max_node_site_work;
  memcpy(owner->name,name,strlen(name)+1);operation.policy.limits.cancellation=cancellation(options_);operation.attempted=true;
  const bool begun=owner->value.initialize(*graph,*graph,owner->controller,owner->scratch,operation.policy.limits,operation.chart,err);
  operation.policy=owner->policy;operation.controller=observed(owner->controller);operation.scratch=observed(owner->scratch);
  operation.total_ns=clock_ns()-started;classify_native_chart_report(operation);
  if(!begun){owner->~native_chart_session_owner();memory_->deallocate(owner);
    operation.controller.current_bytes=operation.scratch.current_bytes=0;return false;}
  owner->last=operation;native_chart_session_=owner;const auto snapshot=operation;
  if(!describe_native_chart_session(report,err)){clear_native_chart_session();
    report.operation.controller.current_bytes=report.operation.scratch.current_bytes=0;return false;}
  report.operation=snapshot;report.begun=true;report.active=true;result=report.session;err={};return true;
}
bool workspace::advance_native_chart_session(native_chart_session_handle handle,uint64_t quota,
    resident_native_chart_session_report& report,error& err) noexcept {
  err={};if(!valid_native_chart_session(handle,err)||!describe_native_chart_session(report,err))return false;
  report.quota=quota;if(!quota)return true;
  if(quota==__UINT64_MAX__)return fail(err,errc::invalid_graph,0,"native chart advance quota must be finite");
  auto& owner=*native_chart_session_;if(owner.poisoned)return fail(err,errc::invalid_graph,0,"native chart certificate is invalid");
  if(!report.operation.chart.initialized||report.operation.chart.terminal)return true;
  const auto before=report.operation.chart;const auto started=clock_ns();dag_fitch_chart_metrics progress{};
  const bool advanced=owner.value.advance(quota,owner.scratch,progress,err,cancellation(options_));const auto cause=err;
  owner.last.chart=progress;
  if(!advanced&&(cause.code==errc::invalid_graph||cause.code==errc::malformed))owner.poisoned=true;
  error observation{};if(!describe_native_chart_session(report,observation)){err=observation;return false;}
  const auto& after=report.operation.chart;
  if(after.events<before.events||after.combinations<before.combinations||after.bound_patterns_completed<before.bound_patterns_completed){
    owner.poisoned=true;report.operation.outcome=native_dag_chart_outcome::invalid;report.operation.score_available=false;
    report.family_lower_bound_available=report.native_upper_bound_available=false;
    return fail(err,errc::invalid_graph,0,"native chart cumulative progress decreased");
  }
  report.quota=quota;report.events_delta=after.events-before.events;
  report.combinations_delta=after.combinations-before.combinations;
  report.bound_patterns_delta=after.bound_patterns_completed-before.bound_patterns_completed;
  report.advanced=advanced;report.operation.attempted=true;report.operation.total_ns=clock_ns()-started;err=cause;return advanced;
}
bool workspace::extend_native_chart_session(native_chart_session_handle handle,object_handle proposed,
    resident_native_chart_session_report& report,error& err) noexcept {
  err={};if(!valid_native_chart_session(handle,err)||!describe_native_chart_session(report,err))return false;
  auto& owner=*native_chart_session_;const auto previous=owner.source;
  report.previous_source_slot=previous.slot;report.previous_source_generation=previous.generation;
  report.proposed_source_slot=proposed.slot;report.proposed_source_generation=proposed.generation;
  if(owner.poisoned)return fail(err,errc::invalid_graph,0,"native chart certificate is invalid");
  const auto* source=graph_view(proposed,err);if(!source)return false;
  if(objects_[proposed.slot].kind==object_kind::anchored_fragment)
    return fail(err,errc::unsupported,0,"native chart extension requires a complete ordinary Source");
  if(!source->finalized||source->root>=source->nodes.size())
    return fail(err,errc::invalid_graph,0,"native chart extension Source is not finalized");
  const auto& limits=owner.extension_policy;
  if(!limits.max_nodes||limits.max_nodes==__UINT64_MAX__||!limits.max_edges||limits.max_edges==__UINT64_MAX__||
     !limits.max_work||limits.max_work==__UINT64_MAX__)
    return fail(err,errc::invalid_graph,0,"native chart extension bounds must be positive finite values");
  if(source->nodes.size()>limits.max_nodes||source->edges.size()>limits.max_edges)
    return fail(err,errc::resource_limit,0,"native chart extension Source exceeds captured graph bounds");
  const auto before=report.operation.chart;const auto started=clock_ns();auto progress=before;
  bool accepted=owner.value.extend_source(*source,owner.scratch,limits,progress,err,cancellation(options_));
  if(accepted){
    // Both graph objects stay live through adoption. The Native contract
    // rebases the ordinary aliased observation borrow before old pin release.
    if(!owner.value.is_graph_basis_for(*source,*source)){
      owner.value.reset();owner.poisoned=true;accepted=false;
      fail(err,errc::invalid_graph,0,"native chart extension did not bind its adopted Source");
    }else{
      owner.source=proposed;
      if(previous.slot!=proposed.slot||previous.generation!=proposed.generation)owner.checkpoint_attempted=false;
    }
  }
  const auto cause=err;owner.last.chart=progress;error observation{};
  if(!describe_native_chart_session(report,observation)){err=observation;return false;}
  report.previous_source_slot=previous.slot;report.previous_source_generation=previous.generation;
  report.proposed_source_slot=proposed.slot;report.proposed_source_generation=proposed.generation;
  report.extension_attempted=true;report.extended=accepted;
  report.operation.attempted=true;report.operation.total_ns=clock_ns()-started;
  if(progress.work<before.work){owner.poisoned=true;report.operation.outcome=native_dag_chart_outcome::invalid;
    report.operation.score_available=false;report.family_lower_bound_available=report.native_upper_bound_available=false;
    return fail(err,errc::invalid_graph,0,"native chart cumulative extension work decreased");}
  report.extension_work_delta=progress.work-before.work;err=cause;return accepted;
}
bool workspace::inspect_native_chart_node(native_chart_session_handle handle,uint64_t node,
    dag_fitch_chart_node_metrics& report,error& err) const noexcept {
  err={};if(!valid_native_chart_session(handle,err))return false;
  if(native_chart_session_->poisoned)return fail(err,errc::invalid_graph,0,"native chart certificate is invalid");
  return native_chart_session_->value.inspect_node(node,report,err);
}
bool workspace::quote_native_chart_port(native_chart_session_handle handle,uint64_t slot,uint64_t generation,
    native_grammar_port port,uint64_t max_work,resident_native_chart_port_report& report,error& err) const noexcept {
  using stop_kind=native_grammar_outside_stop;
  report={};report.port=port;err={};
  struct elapsed {resident_native_chart_port_report& report;uint64_t began{clock_ns()};
    ~elapsed(){report.total_ns=clock_ns()-began;}} time{report};
  if(!valid_native_chart_session(handle,err)){report.stop=stop_kind::invalid;return false;}
  const auto& current=*native_chart_session_;
  report.source_slot=current.source.slot;report.source_generation=current.source.generation;
  report.session_generation=handle.generation;
  if(slot!=current.source.slot||generation!=current.source.generation){
    report.stop=stop_kind::stale;return fail(err,errc::invalid_graph,generation,"chart port quote Source binding is stale");}
  if(!max_work||max_work==__UINT64_MAX__||!options_.max_node_site_work){
    report.stop=stop_kind::invalid;return fail(err,errc::invalid_graph,max_work,"chart port quote requires finite positive work");}
  report.work_limit=max_work<options_.max_node_site_work?max_work:options_.max_node_site_work;
  const auto* source=graph_view(current.source,err);
  const auto& chart=current.value;dag_fitch_chart_metrics frame{};
  if(!source||current.poisoned||!chart.inspect(frame,err)||!frame.initialized||!frame.completed||!frame.optimal||
      frame.extension.pending||!chart.is_pattern_basis_for(*source,*source)||
      port.parent>=source->nodes.size()||source->nodes[port.parent].kind!=node_kind::inner||port.clade==__UINT64_MAX__){
    report.stop=stop_kind::unsupported;
    return fail(err,errc::unsupported,port.parent,"chart port quote requires a current exact chart and a proper Source group");}
  const auto stop=cancellation(options_);
  const auto debit=[&](uint64_t units) noexcept {
    if(stop.stop_requested()){
      report.stop=stop_kind::cancelled;return fail(err,errc::resource_limit,report.work,"chart port quote cancelled");}
    if(units>report.work_limit-report.work){report.stop=stop_kind::work_limit;return false;}
    report.work+=units;return true;
  };
  const auto& parent=source->nodes[port.parent];
  for(uint64_t i=0;i<parent.outgoing_count;++i){
    if(!debit(1))return report.stop==stop_kind::work_limit;
    const auto edge=source->outgoing[parent.outgoing_begin+i];const auto& choice=source->edges[edge];
    if(choice.clade!=port.clade)continue;
    if(!report.alternatives){report.first_child=choice.child;report.first_edge=edge;}
    ++report.alternatives;
  }
  if(!report.alternatives){report.stop=stop_kind::unsupported;
    return fail(err,errc::unsupported,port.clade,"chart port quote group is absent");}
  if(report.work==report.work_limit){report.stop=stop_kind::work_limit;return true;}
  uint64_t extra{};
  if(!options_.score_bytes||!options_.working_bytes||
      !checked_add(options_.score_bytes,options_.working_bytes,extra)||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes)||!admission(extra,false,err)){
    report.stop=stop_kind::memory_limit;
    if(err.code==errc::none)fail(err,errc::resource_limit,0,"chart port quote transient providers exceed limits");
    return false;
  }
  memory_budget owner{options_.score_bytes},scratch{options_.working_bytes};
  struct budgets {resident_native_chart_port_report& report;memory_budget& owner;memory_budget& scratch;
    ~budgets(){report.owner=observed(owner);report.scratch=observed(scratch);}} memory{report,owner,scratch};
  native_grammar_outside outside;
  native_grammar_outside_limits limits{};
  limits.max_work=report.work_limit-report.work;limits.max_rows=4096;
  limits.retain_context_edges=false;
  const auto& chart_limits=current.policy.limits;
  if(chart_limits.max_nodes<limits.max_nodes)limits.max_nodes=chart_limits.max_nodes;
  if(chart_limits.max_edges<limits.max_edges)limits.max_edges=chart_limits.max_edges;
  if(chart_limits.max_patterns<limits.max_patterns)limits.max_patterns=chart_limits.max_patterns;
  if(chart_limits.max_combinations<limits.max_products)limits.max_products=chart_limits.max_combinations;
  const bool built=outside.initialize(*source,*source,chart,port,owner,scratch,limits,report.outside,err,stop);
  report.work+=report.outside.work;report.stop=report.outside.stop;
  report.outside_complete=built&&report.outside.completed;
  if(!built||!report.outside_complete)return built;
  buffer<uint8_t> masks{scratch,true};
  if(!masks.resize(size_t(frame.patterns),err)){report.stop=stop_kind::memory_limit;return false;}
  const auto bad_profile=[&]() noexcept {
    report.stop=stop_kind::invalid;report.through_available=false;return false;
  };
  for(uint64_t i=0;i<parent.outgoing_count;++i){
    if(!debit(1))return report.stop==stop_kind::work_limit;
    const auto& choice=source->edges[source->outgoing[parent.outgoing_begin+i]];
    if(choice.clade!=port.clade)continue;
    dag_fitch_chart_node_metrics node{};
    if(!chart.inspect_node(choice.child,node,err))return bad_profile();
    if(!node.frontier_complete||!node.frontier_rows){report.stop=stop_kind::unsupported;report.through_available=false;
      return fail(err,errc::unsupported,choice.child,"chart port quote inside frontier is incomplete");}
    for(uint64_t j=0;j<node.frontier_rows;++j){
      if(!debit(1))return report.stop==stop_kind::work_limit;
      dag_fitch_chart_frontier_row row{};
      if(!chart.inspect_frontier(choice.child,j,row,err))return bad_profile();
      for(uint64_t first=0;first<frame.patterns;){
        dag_fitch_chart_profile_cell cells[native_chart_page_patterns]{};
        const auto rest=frame.patterns-first;
        const auto count=rest<native_chart_page_patterns?size_t(rest):size_t(native_chart_page_patterns);
        if(!debit(count))return report.stop==stop_kind::work_limit;
        size_t copied{};
        if(!chart.copy_profile(choice.child,j,first,cells,count,copied,err))return bad_profile();
        if(copied!=count){fail(err,errc::invalid_graph,first,"chart port quote copied an incomplete profile");return bad_profile();}
        for(size_t k=0;k<count;++k)masks[size_t(first)+k]=cells[k].mask;
        first+=count;
      }
      native_grammar_outside_query value{};
      const bool queried=outside.query(*source,*source,chart,row.baseline,masks.data(),masks.size(),
                                       value,err,stop,report.work_limit-report.work);
      report.work+=value.work;report.stop=value.stop;
      if(!queried){report.through_available=false;return false;}
      if(value.upper_available&&(!report.through_available||value.upper_bound<report.through_total)){
        if(value.upper_bound<frame.best_score){
          fail(err,errc::invalid_graph,value.upper_bound,"chart port quote is below the exact Source optimum");return bad_profile();}
        report.through_total=value.upper_bound;report.through_available=true;
      }
      if(!value.complete)return true;
      ++report.inside_rows;
    }
  }
  report.inside_complete=true;report.exact=report.through_available;return true;
}
bool workspace::summarize_native_chart_part(object_handle part,native_chart_session_handle handle,
    const native_chart_frontier_summary_limits& requested,resident_native_chart_part_summary_report& report,
    error& err) const noexcept {
  const auto policy=requested;report={};err={};report.policy=policy;
  report.part_slot=part.slot;report.part_generation=part.generation;report.session_generation=handle.generation;
  const auto started=clock_ns();
  struct timer {uint64_t& value;uint64_t start;~timer(){value=clock_ns()-start;}} elapsed{report.total_ns,started};
  const auto* source=graph_view(part,err);if(!source||!valid_native_chart_session(handle,err))return false;
  if(!native_chart_source_is(part))
    return fail(err,errc::invalid_graph,0,"chart part summary requires this exact retained chart source generation");
  const auto& owner=*native_chart_session_;
  if(owner.poisoned)return fail(err,errc::invalid_graph,0,"native chart certificate is invalid");
  report.chart_policy=owner.policy;
  auto& limits=report.policy;
  if(!limits.max_nodes||limits.max_nodes==__UINT64_MAX__||!limits.max_work||limits.max_work==__UINT64_MAX__||
     !options_.max_nodes||options_.max_nodes==__UINT64_MAX__||
     !options_.native_chart.limits.max_work||options_.native_chart.limits.max_work==__UINT64_MAX__)
    return fail(err,errc::invalid_graph,0,"chart part summary bounds must be positive finite values");
  if(limits.max_nodes>options_.max_nodes)limits.max_nodes=options_.max_nodes;
  if(limits.max_work>options_.native_chart.limits.max_work)limits.max_work=options_.native_chart.limits.max_work;
  report.reserved_bytes=reserved_bytes();report.controller=observed(owner.controller);report.scratch=observed(owner.scratch);
  report.attempted=true;
  return ogi_phylo::summarize_native_chart_frontiers(*source,owner.value,limits,report.summary,err,cancellation(options_));
}
bool workspace::inspect_native_chart_frontier(native_chart_session_handle handle,uint64_t node,uint64_t row_start,
    uint64_t row_count,uint64_t pattern_start,uint64_t pattern_count,native_chart_frontier_page& page,error& err) const noexcept {
  err={};if(!valid_native_chart_session(handle,err))return false;
  if(native_chart_session_->poisoned)return fail(err,errc::invalid_graph,0,"native chart certificate is invalid");
  if(row_count>native_chart_page_profiles||pattern_count>native_chart_page_patterns)
    return fail(err,errc::resource_limit,0,"native chart page exceeds 16 profiles or 64 patterns");
  native_chart_frontier_page out{};out.row_start=row_start;out.pattern_start=pattern_start;
  const auto& chart=native_chart_session_->value;
  if(!chart.inspect_node(node,out.node,err))return false;
  if(row_start>=out.node.frontier_rows){out.next_row=row_start;page=out;return true;}
  dag_fitch_chart_metrics metadata{};if(!chart.inspect(metadata,err))return false;
  dag_fitch_chart_frontier_row rows[native_chart_page_profiles]{};size_t copied{};
  if(!chart.copy_frontier(node,row_start,rows,size_t(row_count),copied,err))return false;
  out.row_count=copied;
  if(!checked_add(row_start,copied,out.next_row))return fail(err,errc::overflow,0,"native chart page cursor overflows");
  for(size_t i=0;i<copied;++i){auto& profile=out.profiles[i];profile.profile=rows[i];size_t cells{};
    if(pattern_start>=metadata.patterns||!pattern_count)continue;
    if(!chart.copy_profile(node,rows[i].ordinal,pattern_start,profile.cells,size_t(pattern_count),cells,err))return false;
    profile.cell_count=cells;out.pattern_count=cells;
  }
  page=out;return true;
}
bool workspace::finish_native_chart_session(const char* name,native_chart_session_handle handle,object_handle& result,
    resident_native_chart_session_report& report,error& err) noexcept {
  return materialize_native_chart_session(name,handle,result,report,false,err);
}
bool workspace::checkpoint_native_chart_session(const char* name,native_chart_session_handle handle,object_handle& result,
    resident_native_chart_session_report& report,error& err) noexcept {
  return materialize_native_chart_session(name,handle,result,report,true,err);
}
bool workspace::materialize_native_chart_session(const char* name,native_chart_session_handle handle,object_handle& result,
    resident_native_chart_session_report& report,bool checkpoint,error& err) noexcept {
  err={};if(!valid_native_chart_session(handle,err)||!describe_native_chart_session(report,err))return false;
  auto& owner=*native_chart_session_;
  auto& attempted=checkpoint?owner.checkpoint_attempted:owner.finish_attempted;
  if(attempted)return fail(err,errc::resource_limit,0,checkpoint?
      "native chart checkpoint attempt already spent on this Source":"native chart finish attempt already spent");
  if(!owner.policy.max_outputs)return fail(err,errc::unsupported,0,checkpoint?
      "score-only native chart cannot checkpoint":"score-only native chart cannot finish");
  const auto& chart=report.operation.chart;
  if(checkpoint&&(!chart.terminal||!chart.completed||!chart.optimal||!report.family_lower_bound_available||
      !report.native_upper_bound_available||report.family_lower_bound!=report.native_upper_bound))
    return fail(err,errc::invalid_graph,0,"native chart checkpoint needs an exact current Source");
  uint32_t slot{};if(!graph_slot(name,slot,err))return false;
  if(!options_.working_bytes||!options_.output_bytes||!options_.tile_sites)
    return fail(err,errc::resource_limit,0,"native chart finish needs positive witness/output/tile limits");
  uint64_t extra{},reservation{};
  if(!checked_add(options_.working_bytes,options_.output_bytes,extra)||!checked_add(reserved_bytes(),extra,reservation))
    return fail(err,errc::overflow,0,"native chart finish reservation overflows");
  if(!admission(extra,false,err))return false;
  attempted=true;resident_native_dag_chart_report attempt{};const auto started=clock_ns();
  attempt.policy=owner.policy;attempt.policy.limits.cancellation=cancellation(options_);attempt.chart=report.operation.chart;
  attempt.source_slot=owner.source.slot;attempt.source_generation=owner.source.generation;
  attempt.reserved_bytes=reservation;attempt.attempted=true;
  memory_budget working{options_.working_bytes};detail::staged_graph_output output{*memory_,{&attempt,observe_output}};
  const auto stopped=[&]() noexcept {if(!cancellation(options_).stop_requested())return false;
    attempt.cancelled=true;(void)fail(err,errc::resource_limit,0,"native chart finish cancelled");return true;};
  const bool accepted=[&]() noexcept {
    if(owner.poisoned)return fail(err,errc::invalid_graph,0,"native chart certificate is invalid");
    if(stopped())return false;
    if(!attempt.chart.initialized||!attempt.chart.witness_available)
      return fail(err,errc::resource_limit,0,"native chart has no coherent root witness");
    const auto* source=graph_view(owner.source,err);if(!source)return false;
    if(!build_native_chart_witness(*source,owner.value,owner.scratch,working,output,attempt,false,err)||stopped())return false;
    publish_native_chart_output(name,slot,output,result,attempt);
    owner.checked={result,owner.source,attempt.verification.score,attempt.verification.ua_score};return true;
  }();
  const auto cause=err;if(!attempt.published)output.clear();
  attempt.working=observed(working);attempt.controller=observed(owner.controller);attempt.scratch=observed(owner.scratch);
  attempt.policy.limits.cancellation={};attempt.total_ns=clock_ns()-started;classify_native_chart_report(attempt);
  if(!accepted&&(cause.code==errc::invalid_graph||cause.code==errc::malformed)){
    owner.poisoned=true;attempt.outcome=native_dag_chart_outcome::invalid;attempt.score_available=false;
  }
  owner.last=attempt;error observation{};
  if(!describe_native_chart_session(report,observation)){err=observation;return false;}
  report.finish_admitted=!checkpoint;report.checkpoint_admitted=checkpoint;
  report.operation.attempted=true;report.operation.reserved_bytes=reservation;
  report.operation.total_ns=attempt.total_ns;err=cause;return accepted;
}
bool workspace::end_native_chart_session(native_chart_session_handle handle,resident_native_chart_session_report& report,error& err) noexcept {
  err={};if(!valid_native_chart_session(handle,err)||!describe_native_chart_session(report,err))return false;
  clear_native_chart_session();report.active=false;report.ended=true;
  report.operation.controller.current_bytes=report.operation.scratch.current_bytes=0;
  report.operation.reserved_bytes=reserved_bytes();return true;
}
} // namespace ogi_phylo::larch3
