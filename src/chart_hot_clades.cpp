#include <ogi_phylo/chart_hot_clades.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
struct chart_slot {uint64_t witness{none};bool row_seen{};};
struct node_slot {uint64_t parent{none},edge{none},begin{none},end{},leaves{},records{};};
struct dfs_frame {uint64_t node{},next{};};
struct meter {
  chart_hot_clade_report& report;error& err;ogi::stop_token stop;
  bool check(uint64_t amount) noexcept {
    if(stop.stop_requested()){report.cancelled=true;return fail(err,errc::unsupported,report.work,"hot clade planning cancelled");}
    if(amount>report.max_work-report.work){report.work_limited=true;return fail(err,errc::resource_limit,report.work,"hot clade planning WORK exhausted");}
    return true;
  }
  bool take(uint64_t amount,uint64_t& phase) noexcept {
    if(!check(amount))return false;
    report.work+=amount;phase+=amount;return true;
  }
  template<class T> bool initialize(buffer<T>& out,size_t count) noexcept {
    if(!check(count)||!out.resize(count,err))return false;
    report.work+=count;report.index_work+=count;return true;
  }
};
bool finite(uint64_t value) noexcept {return value&&value!=none;}
bool span_valid(const void* data,size_t count,size_t width,size_t alignment) noexcept {
  if(!count)return true;
  uint64_t bytes{};const auto address=reinterpret_cast<uintptr_t>(data);
  return data&&address%alignment==0&&checked_mul(count,width,bytes)&&bytes<=__SIZE_MAX__&&bytes<=__UINTPTR_MAX__-address;
}
bool add(uint64_t& target,uint64_t value,error& err) noexcept {
  return checked_add(target,value,target)||fail(err,errc::overflow,value,"hot clade aggregate overflows");
}
bool better(const chart_hot_clade_choice& a,const chart_hot_clade_choice& b) noexcept {
  const auto left=static_cast<__uint128_t>(a.inside_gap)*b.estimated_pairs;
  const auto right=static_cast<__uint128_t>(b.inside_gap)*a.estimated_pairs;
  if(left!=right)return left>right;
  if(a.inside_gap!=b.inside_gap)return a.inside_gap>b.inside_gap;
  if(a.internal_records!=b.internal_records)return a.internal_records>b.internal_records;
  if(a.subtree_leaves!=b.subtree_leaves)return a.subtree_leaves<b.subtree_leaves;
  return a.source_node!=b.source_node?a.source_node<b.source_node:a.witness_root<b.witness_root;
}
}

bool rank_chart_hot_clades(const graph& chart_source,const graph& witness,
    const uint64_t* witness_to_chart,size_t map_count,
    const dag_fitch_chart_node_metrics* rows,size_t row_count,
    memory_budget& query,chart_hot_clade_options options,
    chart_hot_clade_result& result,chart_hot_clade_report& report,error& err,ogi::stop_token stop) noexcept {
  const auto cn=chart_source.nodes.size(),wn=witness.nodes.size(),we=witness.edges.size();
  if(!finite(options.max_work)||!finite(options.max_chart_nodes)||!finite(options.max_witness_nodes)||
     !finite(options.max_witness_edges)||!finite(options.max_rows)||!finite(options.min_leaves)||!finite(options.max_leaves)||
     options.min_leaves>options.max_leaves||!options.max_candidates||options.max_candidates>chart_hot_clade_candidate_capacity||
     !options.max_clades||options.max_clades>chart_hot_clade_capacity||options.max_clades>options.max_candidates||
     !chart_source.finalized||!chart_source.memory||!cn||chart_source.root>=cn||
     !witness.finalized||!witness.memory||!wn||witness.root>=wn||map_count!=wn||
     &query==chart_source.memory||&query==witness.memory||
     !span_valid(witness_to_chart,map_count,sizeof(uint64_t),alignof(uint64_t))||
     !span_valid(rows,row_count,sizeof(dag_fitch_chart_node_metrics),alignof(dag_fitch_chart_node_metrics)))
    return fail(err,errc::invalid_graph,0,"hot clade planning needs finite caps, frozen maps and distinct QUERY");
  if(cn>options.max_chart_nodes||wn>options.max_witness_nodes||we>options.max_witness_edges||row_count>options.max_rows)
    return fail(err,errc::resource_limit,0,"hot clade planning input exceeds caps");
  if(we!=wn-1||witness.outgoing.size()!=we||witness.incoming.size()!=we||
     witness.nodes[witness.root].kind!=node_kind::ua||witness.nodes[witness.root].incoming_count||witness.nodes[witness.root].outgoing_count!=1)
    return fail(err,errc::invalid_graph,0,"hot clade planning requires a complete ordinary TREE");
  uint64_t chart_bytes{},node_bytes{},order_bytes{},stack_bytes{},payload{};
  if(!checked_mul(cn,sizeof(chart_slot),chart_bytes)||!checked_mul(wn,sizeof(node_slot),node_bytes)||
     !checked_mul(wn,sizeof(uint64_t),order_bytes)||!checked_mul(wn,sizeof(dfs_frame),stack_bytes)||
     chart_bytes>__SIZE_MAX__||node_bytes>__SIZE_MAX__||order_bytes>__SIZE_MAX__||stack_bytes>__SIZE_MAX__||
     !checked_add(chart_bytes,node_bytes,payload)||!checked_add(payload,order_bytes,payload)||!checked_add(payload,stack_bytes,payload))
    return fail(err,errc::overflow,0,"hot clade query extent overflows");
  result={};report={};err={};report.attempted=true;report.max_work=options.max_work;
  report.chart_nodes=cn;report.witness_nodes=wn;report.witness_edges=we;const auto began=clock_ns();
  meter work{report,err,stop};chart_hot_clade_result staged{};staged.chart_source=&chart_source;staged.region_source=&witness;
  const bool complete=[&]() noexcept {
    buffer<chart_slot> chart{query,true};buffer<node_slot> nodes{query,true};
    buffer<uint64_t> order{query,true};buffer<dfs_frame> stack{query,true};
    struct payload_observer {
      chart_hot_clade_report& report;const buffer<chart_slot>& chart;const buffer<node_slot>& nodes;
      const buffer<uint64_t>& order;const buffer<dfs_frame>& stack;
      ~payload_observer(){report.scratch_payload_bytes=uint64_t(chart.capacity())*sizeof(chart_slot)+uint64_t(nodes.capacity())*sizeof(node_slot)+
        uint64_t(order.capacity())*sizeof(uint64_t)+uint64_t(stack.capacity())*sizeof(dfs_frame);}
    } observed_payload{report,chart,nodes,order,stack};
    if(!work.initialize(chart,cn)||!work.initialize(nodes,wn)||!order.reserve(wn,err)||!stack.reserve(wn,err))return false;
    for(size_t i=0;i<map_count;++i){
      if(!work.take(1,report.map_work))return false;
      const auto id=witness_to_chart[i];
      if(id>=cn||chart[size_t(id)].witness!=none||witness.nodes[i].kind!=chart_source.nodes[id].kind)
        return fail(err,errc::invalid_graph,i,"hot clade map is not unique and kind-preserving");
      chart[size_t(id)].witness=i;++report.map_entries;
    }
    if(witness_to_chart[size_t(witness.root)]!=chart_source.root)
      return fail(err,errc::invalid_graph,witness.root,"hot clade UA provenance differs");
    const auto enter=[&](uint64_t id,uint64_t parent,uint64_t edge) noexcept {
      if(!work.take(1,report.topology_work))return false;
      if(id>=wn||nodes[size_t(id)].begin!=none)return fail(err,errc::invalid_graph,id,"hot clade TREE repeats a node");
      const auto& node=witness.nodes[id];
      if((node.kind!=node_kind::ua&&node.kind!=node_kind::inner&&node.kind!=node_kind::leaf)||
         node.outgoing_begin>we||node.outgoing_count>we-node.outgoing_begin||
         (id!=witness.root&&(node.kind==node_kind::ua||node.incoming_count!=1||node.incoming_begin>=we||witness.incoming[node.incoming_begin]!=edge))||
         (node.kind==node_kind::leaf&&node.outgoing_count)||(id!=witness.root&&node.kind==node_kind::inner&&node.outgoing_count<2))
        return fail(err,errc::invalid_graph,id,"hot clade TREE node geometry is invalid");
      auto& local=nodes[size_t(id)];local.parent=parent;local.edge=edge;local.begin=order.size();
      if(node.kind==node_kind::leaf)local.leaves=1;
      return order.push(id,err)&&stack.push({id,0},err);
    };
    if(!enter(witness.root,none,none))return false;
    uint64_t edges_seen{};
    while(!stack.empty()){
      if(!work.take(1,report.topology_work))return false;
      auto& frame=stack[stack.size()-1];const auto id=frame.node;const auto& node=witness.nodes[id];
      if(frame.next<node.outgoing_count){
        const auto edge_id=witness.outgoing[node.outgoing_begin+frame.next++];
        if(edge_id>=we)return fail(err,errc::invalid_graph,id,"hot clade outgoing edge is outside TREE");
        const auto& edge=witness.edges[edge_id];
        if(edge.parent!=id||edge.child>=wn||edge.mutation_begin>witness.mutations.size()||edge.mutation_count>witness.mutations.size()-edge.mutation_begin)
          return fail(err,errc::invalid_graph,edge_id,"hot clade TREE edge geometry is invalid");
        ++edges_seen;if(!enter(edge.child,id,edge_id))return false;
      }else{
        auto& local=nodes[size_t(id)];local.end=order.size();
        if(local.parent!=none){
          if(!work.take(1,report.record_work))return false;
          auto& parent=nodes[size_t(local.parent)];uint64_t records=local.records;
          if(!add(records,witness.edges[local.edge].mutation_count,err)||!add(parent.records,records,err)||!add(parent.leaves,local.leaves,err))return false;
        }
        stack.pop();
      }
    }
    if(order.size()!=wn||edges_seen!=we||order.size()<2)return fail(err,errc::invalid_graph,order.size(),"hot clade TREE has unreachable records");
    const auto real_root=order[1];report.witness_leaves=nodes[size_t(witness.root)].leaves;
    report.witness_records=nodes[size_t(witness.root)].records;staged.witness_leaves=report.witness_leaves;
    for(size_t i=0;i<row_count;++i){
      if(!work.take(1,report.row_work))return false;
      ++report.rows_examined;const auto& row=rows[i];
      if(row.source_node>=cn)return fail(err,errc::invalid_graph,i,"hot clade summary is outside chart SOURCE");
      auto& mapped=chart[size_t(row.source_node)];
      if(mapped.row_seen)return fail(err,errc::invalid_graph,i,"hot clade summary is duplicated");
      mapped.row_seen=true;
      if(row.is_ua!=(row.source_node==chart_source.root))return fail(err,errc::invalid_graph,i,"hot clade summary UA identity differs");
      const bool comparable=!row.is_ua&&row.frontier_complete&&row.coherent_inside_available&&row.relaxed_inside_available;
      if(comparable&&row.coherent_inside<row.relaxed_inside)
        return fail(err,errc::invalid_graph,i,"hot clade local lower bound exceeds coherent inside cost");
      if(mapped.witness==none){++report.absent_rows;continue;}
      const auto root=mapped.witness;
      if(root==witness.root||root==real_root||witness.nodes[root].kind!=node_kind::inner){++report.nonproper_rows;continue;}
      if(!comparable){++report.incomplete_rows;continue;}
      if(row.coherent_inside==row.relaxed_inside){++report.zero_gap_rows;continue;}
      const auto& local=nodes[size_t(root)];
      if(local.leaves<options.min_leaves||local.leaves>options.max_leaves){++report.leaf_limit_rows;continue;}
      chart_hot_clade_choice candidate{};
      candidate.source_node=row.source_node;candidate.witness_root=root;candidate.parent=local.parent;candidate.incoming_edge=local.edge;
      candidate.preorder_begin=local.begin;candidate.preorder_end=local.end;candidate.subtree_nodes=local.end-local.begin;
      candidate.subtree_leaves=local.leaves;candidate.coherent_inside=row.coherent_inside;candidate.relaxed_inside=row.relaxed_inside;
      candidate.inside_gap=row.coherent_inside-row.relaxed_inside;candidate.internal_records=local.records;
      const auto descendants=candidate.subtree_nodes-1;
      if(!descendants||!checked_mul(descendants,descendants,candidate.estimated_pairs))
        return fail(err,errc::overflow,root,"hot clade estimated pair envelope overflows");
      ++report.eligible_rows;uint64_t at{};
      for(;at<staged.candidate_count;++at){
        if(!work.take(1,report.rank_work))return false;
        ++report.ratio_comparisons;if(better(candidate,staged.candidates[at]))break;
      }
      if(at==options.max_candidates)continue;
      const auto last=staged.candidate_count<options.max_candidates?staged.candidate_count:options.max_candidates-1;
      for(auto j=last;j>at;--j){
        if(!work.take(1,report.rank_work))return false;
        staged.candidates[j]=staged.candidates[j-1];++report.rank_shifts;
      }
      if(!work.take(1,report.rank_work))return false;
      staged.candidates[at]=candidate;if(staged.candidate_count<options.max_candidates)++staged.candidate_count;
    }
    report.retained_candidates=staged.candidate_count;report.discarded_candidates=report.eligible_rows-staged.candidate_count;
    report.candidate_truncated=staged.candidate_truncated=report.discarded_candidates!=0;
    for(uint64_t i=0;i<staged.candidate_count&&staged.count<options.max_clades;++i){
      const auto& candidate=staged.candidates[i];bool overlaps{};
      for(uint64_t j=0;j<staged.count;++j){
        if(!work.take(1,report.portfolio_work))return false;
        ++report.overlap_checks;const auto& selected=staged.selected[j];
        if(candidate.preorder_begin<selected.preorder_end&&selected.preorder_begin<candidate.preorder_end){overlaps=true;break;}
      }
      if(overlaps){++report.overlap_rejections;continue;}
      if(!work.take(1,report.output_work))return false;
      staged.selected[staged.count]=candidate;staged.work_roots[staged.count]=candidate.witness_root;++staged.count;
      if(!add(staged.covered_nodes,candidate.subtree_nodes,err)||!add(staged.covered_leaves,candidate.subtree_leaves,err))return false;
    }
    if(!staged.count){report.unavailable=true;return fail(err,errc::unsupported,0,"no positive complete mapped hot clade satisfies leaf bounds");}
    if(!work.check(0))return false;
    report.selected_clades=staged.count;report.covered_nodes=staged.covered_nodes;report.covered_leaves=staged.covered_leaves;
    staged.ready=true;result=staged;return true;
  }();
  report.completed=complete;report.total_ns=clock_ns()-began;return complete;
}

} // namespace ogi_phylo
