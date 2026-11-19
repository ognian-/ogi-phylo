#include <ogi_phylo/chart_spr_guidance.hpp>

namespace ogi_phylo {
namespace {
struct source_slot {
  uint64_t graph_node{spr_no_id},work_node{spr_no_id},attachment_records{};
  bool proper{},attachment_available{},row_seen{};
};
struct meter {
  chart_spr_guidance_report& report;error& err;ogi::stop_token stop;
  bool take(uint64_t amount,uint64_t& phase) noexcept {
    if(stop.stop_requested()){
      report.cancelled=true;return fail(err,errc::unsupported,report.work,"chart SPR guidance cancelled");}
    if(amount>report.max_work-report.work){
      report.work_limited=true;return fail(err,errc::resource_limit,report.work,"chart SPR guidance WORK exhausted");}
    report.work+=amount;phase+=amount;return true;
  }
};
bool finite(uint64_t value) noexcept {return value&&value!=__UINT64_MAX__;}
bool span_valid(const void* data,size_t count,size_t width,size_t alignment) noexcept {
  if(!count)return true;
  uint64_t bytes{};const auto address=reinterpret_cast<uintptr_t>(data);
  return data&&address%alignment==0&&checked_mul(count,width,bytes)&&bytes<=__SIZE_MAX__&&
    bytes<=__UINTPTR_MAX__-address;
}
bool better(const chart_spr_source_choice& a,const chart_spr_source_choice& b) noexcept {
  const bool ag=a.inside_gap_available&&a.inside_gap,bg=b.inside_gap_available&&b.inside_gap;
  if(ag!=bg)return ag;
  if(ag&&a.inside_gap!=b.inside_gap)return a.inside_gap>b.inside_gap;
  if(a.frozen_attachment_records!=b.frozen_attachment_records)return a.frozen_attachment_records>b.frozen_attachment_records;
  if(a.unfinished_frontier!=b.unfinished_frontier)return a.unfinished_frontier;
  if(a.frontier_rows!=b.frontier_rows)return a.frontier_rows>b.frontier_rows;
  return a.source_node!=b.source_node?a.source_node<b.source_node:a.work_node<b.work_node;
}
}

bool rank_chart_spr_sources(const graph& chart_source,const working_tree& working,
    const uint64_t* source_to_chart,size_t map_count,
    const dag_fitch_chart_node_metrics* rows,size_t row_count,
    memory_budget& query,chart_spr_guidance_options options,
    chart_spr_guidance_result& result,chart_spr_guidance_report& report,error& err,ogi::stop_token stop) noexcept {
  const auto* source=working.source();const auto n=chart_source.nodes.size();
  if(!finite(options.max_work)||!finite(options.max_chart_nodes)||!finite(options.max_source_nodes)||
     !finite(options.max_work_slots)||!finite(options.max_rows)||!options.top_k||options.top_k>chart_spr_guidance_capacity||
     !chart_source.finalized||!chart_source.memory||!n||chart_source.root>=n||
     !working.usable()||working.trial_pending()||working.anchor_provenance()||!source||!source->finalized||!source->memory||
     !working.memory()||source->root>=source->nodes.size()||map_count!=source->nodes.size()||
     &query==source->memory||&query==chart_source.memory||&query==working.memory()||
     !span_valid(source_to_chart,map_count,sizeof(uint64_t),alignof(uint64_t))||
     !span_valid(rows,row_count,sizeof(dag_fitch_chart_node_metrics),alignof(dag_fitch_chart_node_metrics)))
    return fail(err,errc::invalid_graph,0,"chart SPR guidance needs finite caps, frozen maps and distinct QUERY");
  if(n>options.max_chart_nodes||map_count>options.max_source_nodes||working.node_slots()>options.max_work_slots||row_count>options.max_rows)
    return fail(err,errc::resource_limit,0,"chart SPR guidance input exceeds caps");
  uint64_t payload{};
  if(!checked_mul(n,sizeof(source_slot),payload)||payload>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"chart SPR guidance index extent overflows");
  result={};report={};err={};const auto began=clock_ns();report.attempted=true;
  report.max_work=options.max_work;report.chart_nodes=n;report.source_nodes=map_count;
  report.work_slots=working.node_slots();
  meter work{report,err,stop};chart_spr_guidance_result staged{};
  staged.priority_source=source;staged.chart_source=&chart_source;
  const bool complete=[&]() noexcept {
    buffer<source_slot> index{query,true};
    if(!work.take(0,report.index_work))return false;
    if(n>report.max_work-report.work)return work.take(n,report.index_work);
    if(!index.resize(size_t(n),err))return false;
    report.work+=n;report.index_work+=n;report.scratch_payload_bytes=payload;
    for(size_t i=0;i<map_count;++i){
      if(!work.take(1,report.map_work))return false;
      const auto id=source_to_chart[i];
      if(id>=n||index[size_t(id)].graph_node!=spr_no_id||source->nodes[i].kind!=chart_source.nodes[id].kind)
        return fail(err,errc::invalid_graph,i,"chart SPR guidance map is not a unique kind-preserving SOURCE map");
      index[size_t(id)].graph_node=i;++report.map_entries;
    }
    if(source_to_chart[size_t(source->root)]!=chart_source.root)
      return fail(err,errc::invalid_graph,source->root,"chart SPR guidance UA provenance differs");
    for(uint64_t id=0;id<working.node_slots();++id){
      if(!work.take(1,report.work_node_work))return false;
      const auto& node=working.node_at(id);if(!node.active)continue;
      if(node.source_node==spr_no_id){++report.unmapped_work_nodes;continue;}
      if(node.source_node>=map_count)return fail(err,errc::invalid_graph,id,"chart SPR guidance WORK provenance is outside SOURCE");
      auto& slot=index[size_t(source_to_chart[size_t(node.source_node)])];
      if(slot.work_node!=spr_no_id)return fail(err,errc::invalid_graph,id,"chart SPR guidance WORK provenance is duplicated");
      slot.work_node=id;
      if(id==working.root()||id==working.tree_root())continue;
      if(node.parent_edge>=working.edge_slots())return fail(err,errc::invalid_graph,id,"chart SPR guidance source has no parent edge");
      const auto& parent_edge=working.edge_at(node.parent_edge);
      if(!parent_edge.active||parent_edge.child!=id||parent_edge.parent>=working.node_slots()||!working.node_at(parent_edge.parent).active)
        return fail(err,errc::invalid_graph,id,"chart SPR guidance source parent is invalid");
      slot.proper=true;++report.proper_sources;
      if(!options.attachment_record_pressure)continue;
      if(!work.take(1,report.attachment_work))return false;
      const auto& frozen=source->nodes[node.source_node];
      if(frozen.incoming_count==1){
        if(frozen.incoming_begin>=source->incoming.size())return fail(err,errc::invalid_graph,id,"chart SPR guidance frozen incoming range is invalid");
        const auto edge_id=source->incoming[frozen.incoming_begin];
        if(!work.take(1,report.attachment_work))return false;
        if(edge_id>=source->edges.size())return fail(err,errc::invalid_graph,id,"chart SPR guidance frozen edge is outside SOURCE");
        const auto& edge=source->edges[edge_id];
        if(edge.child!=node.source_node||edge.parent>=source->nodes.size())
          return fail(err,errc::invalid_graph,id,"chart SPR guidance frozen attachment is invalid");
        if(working.node_at(parent_edge.parent).source_node==edge.parent){
          slot.attachment_records=edge.mutation_count;slot.attachment_available=true;
        }
      }
      if(slot.attachment_available)++report.attachment_available_sources;
      else ++report.attachment_unavailable_sources;
    }
    for(size_t i=0;i<row_count;++i){
      if(!work.take(1,report.row_work))return false;
      ++report.rows_examined;const auto& row=rows[i];
      if(row.source_node>=n)return fail(err,errc::invalid_graph,i,"chart SPR guidance summary is outside SOURCE");
      auto& slot=index[size_t(row.source_node)];
      if(slot.row_seen)return fail(err,errc::invalid_graph,i,"chart SPR guidance summary is duplicated");
      slot.row_seen=true;
      if(row.is_ua!=(row.source_node==chart_source.root))return fail(err,errc::invalid_graph,i,"chart SPR guidance summary UA identity differs");
      const bool comparable=row.frontier_complete&&row.coherent_inside_available&&row.relaxed_inside_available&&!row.is_ua;
      if(comparable&&row.coherent_inside<row.relaxed_inside)
        return fail(err,errc::invalid_graph,i,"chart SPR guidance local lower bound exceeds coherent inside cost");
      if(slot.work_node==spr_no_id){++report.absent_rows;continue;}
      if(!slot.proper||row.is_ua){++report.nonproper_rows;continue;}
      ++report.mapped_rows;
      if(comparable)++report.comparable_gap_rows;else ++report.unavailable_gap_rows;
      if(options.require_inside_gap&&!comparable)continue;
      if(!comparable&&!slot.attachment_available&&!row.frontier_started){++report.unavailable_pressure_rows;continue;}
      chart_spr_source_choice candidate{};candidate.source_node=row.source_node;candidate.work_node=slot.work_node;
      candidate.inside_gap_available=comparable;
      if(comparable){candidate.inside_gap=row.coherent_inside-row.relaxed_inside;if(candidate.inside_gap)++report.positive_gap_rows;}
      candidate.attachment_records_available=slot.attachment_available;candidate.frozen_attachment_records=slot.attachment_records;
      candidate.frontier_available=row.frontier_started;candidate.unfinished_frontier=row.frontier_started&&!row.frontier_complete;
      if(row.frontier_started){candidate.frontier_rows=row.frontier_rows;++report.frontier_rows_available;}
      uint64_t at{};
      for(;at<staged.count;++at){
        if(!work.take(1,report.rank_work))return false;
        ++report.rank_comparisons;if(better(candidate,staged.selected[at]))break;
      }
      if(at==options.top_k)continue;
      const auto last=staged.count<options.top_k?staged.count:options.top_k-1;
      for(auto j=last;j>at;--j){
        if(!work.take(1,report.rank_work))return false;
        staged.selected[j]=staged.selected[j-1];++report.rank_shifts;
      }
      if(!work.take(1,report.rank_work))return false;
      staged.selected[at]=candidate;if(staged.count<options.top_k)++staged.count;
    }
    if(!staged.count){report.unavailable=true;return fail(err,errc::unsupported,0,"chart SPR guidance has no available mapped source comparisons/pressure");}
    for(uint64_t i=0;i<staged.count;++i){
      if(!work.take(1,report.output_work))return false;
      staged.work_sources[i]=staged.selected[i].work_node;
    }
    if(!work.take(0,report.output_work))return false;
    staged.ready=true;result=staged;report.selected_sources=staged.count;return true;
  }();
  report.completed=complete;report.total_ns=clock_ns()-began;return complete;
}

} // namespace ogi_phylo
