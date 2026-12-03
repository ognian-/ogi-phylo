#include "larch3_native_chart_session_owner.hpp"
#include <ogi_phylo/larch3_native_chart_part.hpp>

namespace ogi_phylo::larch3 {
namespace {
using native_chart_session_detail::cancellation;
using native_chart_session_detail::observed;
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

} // namespace ogi_phylo::larch3
