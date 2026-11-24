#include "native_grammar_literal_internal.hpp"

namespace ogi_phylo {
using namespace native_literal_detail;
void native_grammar_literal_plan::reset() noexcept {
  rows_.clear();children_.clear();witnesses_.clear();current_=nullptr;port_={};root_={};ready_=false;
}
native_grammar_literal_view native_grammar_literal_plan::view() const noexcept {
  if(!ready_)return {};
  return {current_,port_,root_,rows_.data(),rows_.size(),children_.data(),children_.size(),witnesses_.data(),witnesses_.size()};
}
void native_grammar_literal_witness_map::reset() noexcept {
  nodes_.clear();edges_.clear();proper_.clear();current_=nullptr;witness_=nullptr;ready_=false;
}
bool native_grammar_literal_witness_map::port(const graph& current,const graph& witness,uint64_t carrier,
    native_grammar_literal_port& result,error& e) const noexcept {
  e={};result={};
  if(!ready_||current_!=&current||witness_!=&witness||carrier>=nodes_.size()||carrier>=proper_.size()||
    witness.nodes.size()!=nodes_.size()||witness.edges.size()!=edges_.size())
    return fail(e,errc::invalid_graph,carrier,"literal witness port map belongs to another frame");
  if(!proper_[carrier])return fail(e,errc::unsupported,carrier,"literal witness carrier is not a proper inner region");
  const auto& n=witness.nodes[carrier];
  if(n.incoming_count!=1||n.incoming_begin>=witness.incoming.size())return fail(e,errc::invalid_graph,carrier,"literal witness mapped incoming edge changed");
  const auto we=witness.incoming[n.incoming_begin];if(we>=edges_.size()||edges_[we]>=current.edges.size())
    return fail(e,errc::invalid_graph,we,"literal witness mapped Source edge absent");
  const auto& edge=current.edges[edges_[we]];
  const auto& wanted=witness.edges[we];
  if(wanted.child!=carrier||wanted.parent>=nodes_.size()||edge.parent!=nodes_[wanted.parent]||
    edge.child!=nodes_[carrier]||edge.parent>=current.nodes.size()||edge.child>=current.nodes.size())
    return fail(e,errc::invalid_graph,we,"literal witness selected edge changed");
  result={edge.parent,edge.clade,edge.child};return true;
}

bool native_grammar_literal_preparation::plan(const graph& current,const graph& literal,uint64_t root,
    native_grammar_literal_port port,native_grammar_literal_plan& output,memory_budget& query,
    native_grammar_literal_plan_report& report,error& e,ogi::stop_token stop,uint64_t call) noexcept {
  output.reset();report={};e={};
  if(!state_)return fail(e,errc::invalid_graph,0,"literal planning needs prepared Current");
  auto& f=state_->value;
  if(!finite(query.limit())||!finite(output.memory_.limit())||!call||&query==&f.owner||&query==current.memory||&query==literal.memory||
    &output.memory_==&f.owner||&output.memory_==&query||&output.memory_==current.memory||&output.memory_==literal.memory)
    return fail(e,errc::invalid_graph,0,"literal planning needs finite distinct providers");
  report.attempted=true;report.literal_root=root;const auto began=clock_ns(),before=f.metrics.work;
  const auto oc=f.owner.tracked_copy_bytes(),qc=query.tracked_copy_bytes(),pc=output.memory_.tracked_copy_bytes();
  work w{f,e,stop,call,&report.refusal};
  struct footer {
    facts& f;work& w;native_grammar_literal_plan_report& report;memory_budget& query;memory_budget& plan;
    uint64_t began,before,oc,qc,pc;
    ~footer(){report.work=f.metrics.work-before;report.total_ns=clock_ns()-began;report.cancelled=w.cancelled;
      report.copy_bytes=copy_delta(f.owner,oc,query,qc);const auto now=plan.tracked_copy_bytes();
      accumulate(report.copy_bytes,now==none||now<pc?none:now-pc);
      if(w.problem.code==errc::resource_limit&&!w.cancelled)report.refusal=native_grammar_literal_refusal::capacity;
      accumulate(f.metrics.plan_calls,1);accumulate(f.metrics.plan_work,report.work);accumulate(f.metrics.copy_bytes,report.copy_bytes);accumulate(f.metrics.total_ns,report.total_ns);}
  } observed{f,w,report,query,output.memory_,began,before,oc,qc,pc};
  if(!frame(current,f,w)||!input_ready(literal,f.limits.max_literal_nodes,f.limits.max_literal_edges,true,query,w))return false;
  if(root>=literal.nodes.size()||root==literal.root)return w.invalid(root,"literal production root must exclude local UA");
  uint64_t attachment{};if(!checked_port(current,f,port,attachment,w))return false;
  shape target{query};if(!build_shape(literal,root,target,query,w))return false;
  if(target.leaves[root].id!=f.actual.leaves[port.anchor].id)return w.invalid(root,"literal subtree does not cover actual port observations");
  membership member{f.actual,target,query};if(!member.initialize(w))return false;
  buffer<uint8_t> forbidden{query},needed{query};buffer<uint64_t> chosen{query},pending{query};
  buffer<native_grammar_literal_ref> mapped{query};
  if(!ancestors(current,port.parent,forbidden,query,w)||!w.take(literal.nodes.size())||
    !needed.resize(literal.nodes.size(),e)||!chosen.resize(literal.nodes.size(),e)||!mapped.resize(literal.nodes.size(),e))return false;
  for(uint64_t t=0;t<literal.nodes.size();++t){if(!w.take())return false;chosen[t]=none;mapped[t]={};}
  // Preserve the released endpoint planner's stable lowest Current-node choice.
  for(uint64_t id=0;id<current.nodes.size();++id)for(uint64_t k=0;k<member.count[id];++k){if(!w.take())return false;
    const auto t=member.rows[member.first[id]+k].target;if(chosen[t]==none&&!forbidden[id])chosen[t]=id;}
  auto witness=[&](uint64_t id) noexcept {
    if(!w.take())return false;const auto& edge=current.edges[id];
    if(!output.witnesses_.push({edge.parent,edge.child,edge.clade,id},e))return false;
    output.memory_.note_copy(sizeof(native_grammar_literal_witness));return true;
  };
  if(!pending.push(root,e))return false;
  for(size_t at=0;at<pending.size();++at){const auto t=pending[at];if(needed[t])continue;if(!w.take())return false;needed[t]=1;
    if(++report.planned_nodes>f.limits.max_plan_nodes)return w.capacity(t,"literal node closure exceeds declared inventory");
    if(chosen[t]!=none){++report.reused_subtrees;mapped[t].current=chosen[t];buffer<uint64_t> edges{query};
      if(!member.witness(chosen[t],t,edges,query,w))return false;for(const auto edge:edges)if(!witness(edge))return false;continue;}
    if(literal.nodes[t].kind!=node_kind::inner)return w.unsupported(t,"literal leaf is unavailable in Current",native_grammar_literal_refusal::unsupported_observation);
    for(uint64_t k=target.offsets[t];k<target.offsets[t+1];++k){if(!w.take())return false;const auto& part=target.groups[k];
      if(part.count!=1)return w.invalid(t,"literal request must be one TREE");
      if(!pending.push(literal.edges[literal.outgoing[part.begin]].child,e))return false;}
  }
  for(size_t at=literal.topological.size();at;){const auto t=literal.topological[--at];if(!needed[t]||mapped[t].current!=none||mapped[t].row!=none)continue;
    for(uint64_t id=0;id<current.nodes.size();++id){if(!w.take())return false;
      if(!same_partition(f.actual,id,target,t,w)){if(e.code!=errc::none)return false;continue;}bool equal{};
      if(!same_genome(current,id,current,port.anchor,equal,w))return false;
      if(equal){if(forbidden[id])return w.unsupported(id,"literal canonical identity is a forbidden ancestor",native_grammar_literal_refusal::forbidden_ancestor);
        report.blocker_node=id;report.blocker_origin=t;
        return w.unsupported(t,"literal insufficient canonical Current collision",native_grammar_literal_refusal::insufficient_current_family);}}
    for(const auto& row:output.rows_){if(!w.take())return false;
      if(same_partition(target,row.origin,target,t,w))return w.unsupported(t,"literal repeated planned canonical identity",native_grammar_literal_refusal::repeated_literal_identity);
      if(e.code!=errc::none)return false;}
    const auto first=output.children_.size(),count=target.offsets[t+1]-target.offsets[t];
    if(!count)return w.invalid(t,"literal inner partition is empty");
    if(count>f.limits.max_plan_edges-output.children_.size()||output.children_.size()+count>=f.limits.max_plan_edges)
      return w.capacity(t,"literal edge closure exceeds declared inventory");
    for(uint64_t k=target.offsets[t];k<target.offsets[t+1];++k){if(!w.take())return false;const auto& part=target.groups[k];
      const auto child=literal.edges[literal.outgoing[part.begin]].child;const auto ref=mapped[child];
      if((ref.current==none)==(ref.row==none))return w.invalid(t,"literal child-before-parent reference absent");
      if(!output.children_.push(ref,e))return false;output.memory_.note_copy(sizeof(ref));}
    mapped[t].row=output.rows_.size();if(!output.rows_.push({t,first,count},e))return false;
    output.memory_.note_copy(sizeof(native_grammar_literal_row));
  }
  output.root_=mapped[root];bool attached{};
  if(output.root_.current!=none&&!edge_present(current,port.parent,output.root_.current,port.clade,attached,w))return false;
  if(!witness(attachment))return false;
  output.current_=&current;output.port_=port;output.ready_=true;
  report.productions=output.rows_.size();report.required_edges=output.children_.size()+1;report.witness_edges=output.witnesses_.size();
  report.changed=!attached;report.completed=true;return true;
}

bool native_grammar_literal_preparation::capture_witness(const graph& current,const graph& witness,
    native_grammar_literal_witness_map& output,memory_budget& query,native_grammar_literal_witness_report& report,
    error& e,ogi::stop_token stop,uint64_t call) noexcept {
  output.reset();report={};e={};if(!state_)return fail(e,errc::invalid_graph,0,"literal witness capture needs prepared Current");
  auto& f=state_->value;
  if(!finite(query.limit())||!finite(output.memory_.limit())||!call||&query==&f.owner||&query==current.memory||&query==witness.memory||
    &output.memory_==&f.owner||&output.memory_==&query||&output.memory_==current.memory||&output.memory_==witness.memory)
    return fail(e,errc::invalid_graph,0,"literal witness capture needs distinct finite providers");
  report.attempted=true;const auto began=clock_ns(),before=f.metrics.work;
  const auto oc=f.owner.tracked_copy_bytes(),qc=query.tracked_copy_bytes(),pc=output.memory_.tracked_copy_bytes();work w{f,e,stop,call};
  struct footer {
    facts& f;work& w;native_grammar_literal_witness_report& r;memory_budget& q;memory_budget& out;
    uint64_t began,before,oc,qc,pc;
    ~footer(){r.work=f.metrics.work-before;r.total_ns=clock_ns()-began;r.cancelled=w.cancelled;r.copy_bytes=copy_delta(f.owner,oc,q,qc);
      const auto now=out.tracked_copy_bytes();accumulate(r.copy_bytes,now==none||now<pc?none:now-pc);
      accumulate(f.metrics.copy_bytes,r.copy_bytes);accumulate(f.metrics.total_ns,r.total_ns);}
  } observed{f,w,report,query,output.memory_,began,before,oc,qc,pc};
  if(!frame(current,f,w)||!input_ready(witness,f.limits.max_literal_nodes,f.limits.max_literal_edges,true,query,w))return false;
  shape target{query};if(!build_shape(witness,witness.root,target,query,w))return false;
  if(target.leaves[witness.root].id!=f.actual.leaves[current.root].id)return w.invalid(witness.root,"literal witness named universe changed");
  report.observations_verified=true;report.witness_nodes=witness.nodes.size();report.witness_edges=witness.edges.size();
  membership member{f.actual,target,query};if(!member.initialize(w))return false;uint64_t row{};
  if(!member.find(current.root,witness.root,row,w)){if(e.code!=errc::none)return false;report.completed=true;return true;}
  uint64_t extent{};if(!checked_add(witness.nodes.size(),witness.edges.size(),extent))return fail(e,errc::overflow,0,"literal witness map extent overflow");
  if(!w.take(extent)||!output.nodes_.resize(witness.nodes.size(),e)||
    !output.edges_.resize(witness.edges.size(),e)||!output.proper_.resize(witness.nodes.size(),e))return false;
  for(uint64_t n=0;n<output.nodes_.size();++n)output.nodes_[n]=none;
  for(uint64_t edge=0;edge<output.edges_.size();++edge)output.edges_[edge]=none;
  buffer<uint64_t> source_nodes{query},targets{query};
  if(!source_nodes.push(current.root,e)||!targets.push(witness.root,e))return false;
  while(!source_nodes.empty()){
    const auto id=source_nodes[source_nodes.size()-1],t=targets[targets.size()-1];source_nodes.pop();targets.pop();
    if(!w.take())return false;if(output.nodes_[t]!=none)return w.invalid(t,"literal witness mapping repeats a TREE node");
    output.nodes_[t]=id;if(!member.find(id,t,row,w))return e.code!=errc::none?false:w.invalid(t,"literal whole witness derivation disappeared");
    const auto& found=member.rows[row];
    for(uint64_t k=0;k<found.count;++k){if(!w.take())return false;const auto edge=member.choices[found.first+k];
      const auto& tg=target.groups[target.sorted[target.offsets[t]+k]];const auto we=witness.outgoing[tg.begin];
      if(output.edges_[we]!=none)return w.invalid(we,"literal witness mapping repeats an edge");output.edges_[we]=edge;++report.selected_edges;
      if(!source_nodes.push(current.edges[edge].child,e)||!targets.push(witness.edges[we].child,e))return false;
    }
  }
  for(uint64_t n=0;n<witness.nodes.size();++n){if(!w.take())return false;if(output.nodes_[n]==none)return w.invalid(n,"literal witness map omits a node");
    const auto& node=witness.nodes[n];if(node.kind!=node_kind::inner||node.incoming_count!=1||target.leaves[n].count>=target.leaves[witness.root].count)continue;
    const auto we=witness.incoming[node.incoming_begin],se=output.edges_[we];if(se>=current.edges.size())return w.invalid(we,"literal witness incoming Source map absent");
    const auto& actual=current.edges[se];output.proper_[n]=uint8_t(actual.parent!=current.root&&current.nodes[actual.parent].kind==node_kind::inner&&current.nodes[actual.child].kind==node_kind::inner);
  }
  for(const auto edge:output.edges_)if(edge==none)return w.invalid(0,"literal witness map omits an edge");
  output.memory_.note_copy((output.nodes_.size()+output.edges_.size())*sizeof(uint64_t)+output.proper_.size());
  output.current_=&current;output.witness_=&witness;output.ready_=true;
  report.member=report.maps_ready=report.completed=true;return true;
}
} // namespace ogi_phylo
