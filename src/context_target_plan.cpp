#include "context_geometry_plan.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
struct row_state {
  uint64_t depth{},nodes{1},leaves{},coverage_carrier{none},exploration_carrier{none};
  bool hot{},selected{};
};
struct meter {
  context_target_report& report;const context_target_limits& limits;error& problem;ogi::stop_token stop;
  bool take(uint64_t amount,uint64_t& phase) noexcept {
    if(stop.stop_requested()){
      report.cancelled=true;report.stop=context_target_stop::cancelled;
      return fail(problem,errc::unsupported,report.work,"context target planning cancelled");
    }
    if(amount>limits.max_work-report.work){
      report.stop=context_target_stop::work_limit;
      return fail(problem,errc::resource_limit,report.work,"context target planning WORK exhausted");
    }
    report.work+=amount;phase+=amount;return true;
  }
  bool invalid(uint64_t at,const char* message) noexcept {
    report.stop=context_target_stop::invalid;return fail(problem,errc::invalid_graph,at,message);
  }
};
bool finite(uint64_t n) noexcept {return n&&n!=none;}
bool eligible(const dag_witness_tension_row& row,const context_target_limits& limits) noexcept {
  return row.proper&&row.subtree_leaves>=limits.min_leaves&&row.subtree_leaves<=limits.max_leaves;
}
bool carrier_before(const dag_witness_tension_row* rows,uint64_t a,uint64_t b) noexcept {
  if(b==none)return true;const auto& x=rows[a];const auto& y=rows[b];
  if(x.tau!=y.tau)return x.tau>y.tau;
  if(x.preorder!=y.preorder)return x.preorder<y.preorder;
  return x.witness_node<y.witness_node;
}
bool candidate_before(const dag_witness_tension_row* rows,const buffer<row_state>& state,
    uint64_t a,uint64_t b,bool coverage) noexcept {
  if(b==none)return true;
  const auto ac=coverage?state[a].coverage_carrier:state[a].exploration_carrier;
  const auto bc=coverage?state[b].coverage_carrier:state[b].exploration_carrier;
  if(rows[ac].tau!=rows[bc].tau)return rows[ac].tau>rows[bc].tau;
  if(rows[a].subtree_leaves!=rows[b].subtree_leaves)return rows[a].subtree_leaves>rows[b].subtree_leaves;
  if(rows[a].preorder!=rows[b].preorder)return rows[a].preorder<rows[b].preorder;
  return rows[a].witness_node<rows[b].witness_node;
}
bool ranges_overlap(const void* a,uint64_t an,const void* b,uint64_t bn) noexcept {
  if(!an||!bn)return false;
  const auto x=reinterpret_cast<uintptr_t>(a),y=reinterpret_cast<uintptr_t>(b);
  return x<=y?y-x<an:x-y<bn;
}
}

bool plan_context_targets(const graph& witness,const dag_witness_tension_row* rows,size_t row_count,
    memory_budget& query,context_target_limits limits,buffer<context_target>& targets,
    context_target_report& report,error& problem,ogi::stop_token stop) noexcept {
  const uint64_t n=witness.nodes.size();uint64_t input_bytes{},output_bytes{};
  if(!finite(limits.min_leaves)||limits.min_leaves<2||!finite(limits.max_leaves)||limits.min_leaves>limits.max_leaves||
     !finite(limits.max_hot_carriers)||!finite(limits.max_targets)||limits.coverage_targets>limits.max_targets||
     !finite(limits.max_witness_nodes)||!finite(limits.max_work)||!witness.finalized||!witness.memory||
     &query==witness.memory||!n||n>__SIZE_MAX__||witness.root>=n||row_count!=n||!rows||
     reinterpret_cast<uintptr_t>(rows)%alignof(dag_witness_tension_row)||
     !checked_mul(row_count,sizeof(dag_witness_tension_row),input_bytes)||
     input_bytes>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(rows)||
     !checked_mul(targets.capacity(),sizeof(context_target),output_bytes)||
     ranges_overlap(rows,input_bytes,targets.data(),output_bytes))
    return fail(problem,errc::invalid_graph,0,"context target plan needs finite caps, matching rows and distinct storage");
  if(n>limits.max_witness_nodes)return fail(problem,errc::resource_limit,n,"context target witness cap exhausted");
  targets.clear();report={};problem={};report.attempted=true;report.rows=n;
  const auto began=clock_ns(),copies_before=query.tracked_copy_bytes();meter work{report,limits,problem,stop};
  const bool completed=[&]() noexcept {
    if(!work.take(0,report.validation_work))return false;
    if(witness.edges.size()!=n-1||witness.outgoing.size()!=n-1||witness.incoming.size()!=n-1)
      return work.invalid(0,"context target witness is not an ordinary TREE");
    const auto& ua=witness.nodes[witness.root];
    if(ua.kind!=node_kind::ua||ua.incoming_count||ua.outgoing_count!=1||ua.outgoing_begin>=witness.outgoing.size())
      return work.invalid(witness.root,"context target witness needs one real root below UA");
    const auto root_edge=witness.outgoing[ua.outgoing_begin];
    if(root_edge>=witness.edges.size())return work.invalid(root_edge,"context target UA edge is invalid");
    const auto real_root=witness.edges[root_edge].child;
    if(real_root>=n||real_root==witness.root)return work.invalid(real_root,"context target real root is invalid");
    buffer<uint64_t> position{query,true};buffer<row_state> state{query,true};
    struct payload_observer {
      context_target_report& report;const buffer<uint64_t>& position;const buffer<row_state>& state;
      ~payload_observer(){report.scratch_payload_bytes=position.capacity()*sizeof(uint64_t)+state.capacity()*sizeof(row_state);}
    } payload{report,position,state};
    if(!work.take(n,report.validation_work)||!position.resize(size_t(n),problem))return false;
    if(!work.take(n,report.validation_work)||!state.resize(size_t(n),problem))return false;
    for(uint64_t i=0;i<n;++i)position[size_t(i)]=none;
    // The row map and parent chain establish one connected acyclic TREE before
    // the reverse pass checks exact subtree counts and stored-child order.
    for(uint64_t i=0;i<n;++i){
      if(!work.take(1,report.validation_work))return false;const auto& row=rows[i];
      const auto id=row.witness_node;
      if(!row.complete||row.preorder!=i||id>=n||position[size_t(id)]!=none)
        return work.invalid(i,"context target row is incomplete, repeated or out of preorder");
      position[size_t(id)]=i;const auto& node=witness.nodes[id];
      const bool is_ua=id==witness.root,is_leaf=node.kind==node_kind::leaf,is_root=id==real_root;
      if((is_ua&&node.kind!=node_kind::ua)||(!is_ua&&node.kind!=node_kind::inner&&!is_leaf)||
         row.is_ua!=is_ua||row.is_leaf!=is_leaf||row.is_tree_root!=is_root||
         row.proper!=(!is_ua&&!is_root&&!is_leaf)||
         (is_leaf&&(node.outgoing_count||row.tau))||(!is_leaf&&!node.outgoing_count))
        return work.invalid(i,"context target row flags disagree with witness node");
      if(node.outgoing_begin>witness.outgoing.size()||node.outgoing_count>witness.outgoing.size()-node.outgoing_begin||
         node.incoming_begin>witness.incoming.size()||node.incoming_count>witness.incoming.size()-node.incoming_begin)
        return work.invalid(id,"context target adjacency range is invalid");
      if(is_ua){
        if(i||row.parent_witness!=none||node.incoming_count)
          return work.invalid(i,"context target UA row has an invalid parent or preorder");
      }else{
        if(node.incoming_count!=1||row.parent_witness>=n)
          return work.invalid(id,"context target node needs one witness parent");
        if(!work.take(1,report.validation_work))return false;
        const auto edge_id=witness.incoming[node.incoming_begin];
        if(edge_id>=witness.edges.size())return work.invalid(edge_id,"context target incoming edge is invalid");
        const auto& edge=witness.edges[edge_id];
        if(edge.child!=id||edge.parent!=row.parent_witness||position[size_t(row.parent_witness)]==none||
           position[size_t(row.parent_witness)]>=i)
          return work.invalid(id,"context target parent disagrees with witness preorder");
        state[size_t(i)].depth=state[size_t(position[size_t(row.parent_witness)])].depth+1;
      }
      state[size_t(i)].leaves=uint64_t(is_leaf);
      if(eligible(row,limits))++report.eligible_rows;
      if(row.proper&&row.tau&&row.subtree_leaves>=limits.min_leaves)++report.hot_carriers_available;
    }
    for(uint64_t at=n;at;--at){
      const auto i=at-1;if(!work.take(1,report.validation_work))return false;
      const auto& row=rows[i];const auto& node=witness.nodes[row.witness_node];auto& current=state[size_t(i)];
      uint64_t next=i+1;
      for(uint64_t j=0;j<node.outgoing_count;++j){
        if(!work.take(1,report.validation_work))return false;
        const auto edge_id=witness.outgoing[node.outgoing_begin+j];
        if(edge_id>=witness.edges.size())return work.invalid(edge_id,"context target outgoing edge is invalid");
        const auto& edge=witness.edges[edge_id];
        if(edge.parent!=row.witness_node||edge.child>=n||position[size_t(edge.child)]!=next)
          return work.invalid(edge_id,"context target stored-child preorder disagrees with rows");
        const auto& child=witness.nodes[edge.child];
        if(child.incoming_count!=1||child.incoming_begin>=witness.incoming.size()||witness.incoming[child.incoming_begin]!=edge_id)
          return work.invalid(edge_id,"context target reciprocal adjacency is invalid");
        const auto& child_state=state[size_t(next)];
        if(child_state.nodes>n-next)return work.invalid(next,"context target subtree extent exceeds rows");
        next+=child_state.nodes;
      }
      if(current.nodes!=row.subtree_nodes||current.leaves!=row.subtree_leaves||
         current.nodes>n-i||next!=i+current.nodes)
        return work.invalid(i,"context target subtree counts disagree with witness");
      if(row.parent_witness!=none){
        auto& parent=state[size_t(position[size_t(row.parent_witness)])];
        if(current.nodes>n-parent.nodes||current.leaves>n-parent.leaves)
          return work.invalid(i,"context target subtree accumulation exceeds witness");
        parent.nodes+=current.nodes;parent.leaves+=current.leaves;
      }
    }
    // Repeated bounded scans avoid a second all-row ordering/storage owner.
    // Work limits remain effective even for unusually large caller caps.
    const auto carrier_cap=limits.max_hot_carriers<n?limits.max_hot_carriers:n;
    for(uint64_t count=0;count<carrier_cap;++count){
      uint64_t best=none;
      for(uint64_t i=0;i<n;++i){
        if(!work.take(1,report.carrier_work))return false;const auto& row=rows[i];
        if(!state[size_t(i)].hot&&row.proper&&row.tau&&row.subtree_leaves>=limits.min_leaves&&carrier_before(rows,i,best))best=i;
      }
      if(best==none)break;state[size_t(best)].hot=true;++report.hot_carriers_selected;
      const auto end=best+state[size_t(best)].nodes;
      for(uint64_t i=best;i<end;++i){
        if(!work.take(1,report.expansion_work))return false;if(!eligible(rows[i],limits))continue;
        auto& candidate=state[size_t(i)];
        if(candidate.exploration_carrier==none){candidate.exploration_carrier=best;++report.exploration_candidates;++report.candidate_rows;}
        // A maximal affordable descendant has no affordable parent inside
        // this carrier. In a TREE, subtree leaf counts are monotone upward.
        const bool frontier=i==best||rows[position[size_t(rows[i].parent_witness)]].subtree_leaves>limits.max_leaves;
        if(frontier&&candidate.coverage_carrier==none){candidate.coverage_carrier=best;++report.coverage_candidates;}
      }
    }
    report.hot_carriers_omitted=report.hot_carriers_available-report.hot_carriers_selected;
    const auto target_cap=limits.max_targets<n?limits.max_targets:n;
    if(!work.take(0,report.output_work)||!targets.reserve(size_t(target_cap),problem))return false;
    auto select=[&](bool coverage,uint64_t quota) noexcept {
      for(uint64_t count=0;count<quota&&targets.size()<target_cap;++count){
        uint64_t best=none;
        for(uint64_t i=0;i<n;++i){
          if(!work.take(1,report.selection_work))return false;const auto& candidate=state[size_t(i)];
          const auto origin=coverage?candidate.coverage_carrier:candidate.exploration_carrier;
          if(!candidate.selected&&origin!=none&&candidate_before(rows,state,i,best,coverage))best=i;
        }
        if(best==none)break;auto& chosen=state[size_t(best)];
        const auto carrier=coverage?chosen.coverage_carrier:chosen.exploration_carrier;
        const auto& row=rows[best];const auto& from=rows[carrier];context_target output{};
        output.tension_row=best;output.witness_node=row.witness_node;output.carrier_row=carrier;output.carrier_witness=from.witness_node;
        output.own_tau=row.tau;output.inherited_pressure=from.tau;output.subtree_nodes=row.subtree_nodes;output.subtree_leaves=row.subtree_leaves;
        output.descendant_distance=chosen.depth-state[size_t(carrier)].depth;
        output.origin=coverage?context_target_origin::coverage:context_target_origin::exploration;
        if(!checked_mul(row.subtree_nodes,row.subtree_leaves,output.estimated_structural_work)){
          output.estimated_structural_work=none;output.estimate_saturated=true;
        }
        bool new_carrier=true;
        for(const auto& previous:targets){
          if(!work.take(1,report.selection_work))return false;
          if(previous.carrier_row==carrier)new_carrier=false;
          const auto p=previous.tension_row;
          if((p<=best&&best-p<state[size_t(p)].nodes)||(best<=p&&p-best<chosen.nodes))++report.overlapping_pairs;
        }
        if(!work.take(1,report.output_work)||!targets.push(output,problem))return false;
        chosen.selected=true;++report.selected;if(new_carrier)++report.represented_carriers;
        if(coverage)++report.coverage_selected;else ++report.exploration_selected;
        if(!row.tau)++report.zero_tau_selected;report.output_row_bytes+=sizeof(context_target);
      }
      return true;
    };
    if(!select(true,limits.coverage_targets)||!select(false,target_cap))return false;
    report.unselected_candidates=report.candidate_rows-report.selected;
    for(uint64_t i=0;i<n;++i){
      if(!work.take(1,report.selection_work))return false;
      if(state[size_t(i)].coverage_carrier!=none&&!state[size_t(i)].selected)++report.unselected_frontier;
    }
    report.truncated=report.hot_carriers_omitted||report.unselected_candidates||report.unselected_frontier;
    return true;
  }();
  report.completed=completed;report.total_ns=clock_ns()-began;
  report.scratch_copy_bytes=query.tracked_copy_bytes()-copies_before;
  report.output_payload_bytes=targets.capacity()*sizeof(context_target);
  if(!completed){
    targets.clear();
    if(report.stop==context_target_stop::none)report.stop=problem.code==errc::resource_limit?context_target_stop::memory_limit:context_target_stop::invalid;
  }
  return completed;
}

bool native_context_detail::plan_geometry_context_targets(const graph& witness,
    const buffer<uint64_t>& source_map,context_target_limits limits,uint64_t explicit_target,
    memory_budget& query,buffer<dag_witness_tension_row>& rows,buffer<uint64_t>& selected,
    buffer<context_target>& planned,uint64_t& work,error& err,ogi::stop_token stop) noexcept {
  work=0;
  const auto count=witness.nodes.size();
  if(!count||count>limits.max_witness_nodes||witness.root>=count||witness.topological.size()!=count||
     witness.edges.size()!=count-1||witness.incoming.size()!=count-1||source_map.size()!=count||
     witness.nodes[witness.root].outgoing_count!=1)
    return fail(err,errc::invalid_graph,0,"geometry planner needs an ordinary witness TREE below UA");
  const auto take=[&](uint64_t amount) noexcept {
    if(stop.stop_requested())return fail(err,errc::resource_limit,work,"geometry planner cancelled");
    if(amount>limits.max_work-work)return fail(err,errc::resource_limit,work,"geometry planner WORK exhausted");
    work+=amount;return true;
  };
  if(!take(count)||!rows.resize(count,err))return false;
  // The freshly verified TREE is finalized in parent-before-child order.
  // Accumulate subtree size into each parent without evaluating any patterns.
  for(size_t at=count;at;--at){
    if(!take(1))return false;
    const auto id=witness.topological[at-1];
    if(id>=count||rows[size_t(id)].complete)
      return fail(err,errc::invalid_graph,id,"geometry planner witness order differs");
    auto& row=rows[size_t(id)];const auto& node=witness.nodes[id];
    row.witness_node=id;row.source_node=source_map[size_t(id)];
    row.is_ua=id==witness.root;row.is_leaf=node.kind==node_kind::leaf;
    ++row.subtree_nodes;row.subtree_leaves+=uint64_t(row.is_leaf);row.complete=true;
    if(row.is_ua)continue;
    if(!take(1))return false;
    if(node.incoming_count!=1||node.incoming_begin>=witness.incoming.size())
      return fail(err,errc::invalid_graph,id,"geometry planner TREE node needs one parent");
    const auto edge_id=witness.incoming[node.incoming_begin];
    if(edge_id>=witness.edges.size())return fail(err,errc::invalid_graph,edge_id,"geometry planner incoming edge is invalid");
    const auto& edge=witness.edges[edge_id];
    if(edge.child!=id||edge.parent>=count||rows[size_t(edge.parent)].complete)
      return fail(err,errc::invalid_graph,id,"geometry planner TREE parent disagrees with order");
    row.parent_witness=edge.parent;row.is_tree_root=edge.parent==witness.root;
    row.proper=!row.is_tree_root&&!row.is_leaf;
    auto& parent=rows[size_t(edge.parent)];
    parent.subtree_nodes+=row.subtree_nodes;parent.subtree_leaves+=row.subtree_leaves;
  }
  if(rows[size_t(witness.root)].subtree_nodes!=count)
    return fail(err,errc::invalid_graph,witness.root,"geometry planner TREE is disconnected");
  if(explicit_target!=none){
    if(!take(1))return false;
    if(explicit_target<count){
      const auto& row=rows[size_t(explicit_target)];
      if(row.proper&&row.subtree_leaves>=limits.min_leaves&&row.subtree_leaves<=limits.max_leaves)
        return selected.push(explicit_target,err);
    }
    return fail(err,errc::invalid_graph,explicit_target,"explicit context target is not a proper eligible witness clade");
  }
  buffer<uint8_t> chosen{query,true};
  if(!take(count)||!chosen.resize(count,err))return false;
  const auto select=[&](bool coverage,uint64_t limit) noexcept {
    while(selected.size()<limit){
      if(!take(count))return false;
      uint64_t best=none;
      for(size_t i=0;i<count;++i){
        const auto& row=rows[i];
        if(chosen[i]||!row.proper||row.subtree_leaves<limits.min_leaves||row.subtree_leaves>limits.max_leaves)continue;
        const auto& parent=rows[size_t(row.parent_witness)];
        if(coverage&&parent.proper&&parent.subtree_leaves<=limits.max_leaves)continue;
        if(best==none||row.subtree_leaves>rows[size_t(best)].subtree_leaves)best=i;
      }
      if(best==none)break;
      const auto& row=rows[size_t(best)];chosen[size_t(best)]=1;
      if(!take(1)||!selected.push(best,err)||!planned.push({.tension_row=best,.witness_node=best,
          .carrier_row=none,.carrier_witness=none,.subtree_nodes=row.subtree_nodes,.subtree_leaves=row.subtree_leaves,
          .estimated_structural_work=row.subtree_nodes*row.subtree_leaves,
          .origin=coverage?context_target_origin::coverage:context_target_origin::exploration},err))return false;
    }
    return true;
  };
  return select(true,limits.coverage_targets)&&select(false,limits.max_targets);
}
} // namespace ogi_phylo
