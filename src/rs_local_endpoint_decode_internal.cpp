#include "rs_local_endpoint_decode_internal.hpp"

namespace ogi_phylo::rs_local_endpoint_detail {
bool decode_work_bound(uint64_t nodes,uint64_t leaves,uint64_t& bound,error& err) noexcept {
  bound=0;
  if(!nodes||!leaves)
    return fail(err,errc::invalid_graph,0,"RS local endpoint needs positive binary dimensions");
  uint64_t expected{};
  if(!checked_mul(leaves,2,expected))
    return fail(err,errc::overflow,leaves,"RS local endpoint binary dimensions overflow");
  --expected;
  if(nodes!=expected)
    return fail(err,errc::invalid_graph,nodes,"RS local endpoint dimensions are not binary");
  const auto width=leaves<2?uint64_t{2}:leaves;
  uint64_t logarithm{},remaining=width-1;
  while(remaining){++logarithm;remaining>>=1;}
  uint64_t node_work{},edge_work{},member_work{},total{};
  if(!checked_mul(nodes,16,node_work)||!checked_mul(nodes-1,8,edge_work)||
     !checked_mul(leaves,logarithm+4,member_work)||!checked_add(node_work,edge_work,total)||
     !checked_add(total,member_work,total)||!checked_add(total,32,total))
    return fail(err,errc::overflow,nodes,"RS local endpoint decode work bound overflows");
  bound=total;return true;
}

bool decode_key(ogi::span<const uint64_t> words,ogi::span<const uint64_t> members,
    rs_materialize_detail::tree& out,memory_budget& memory,rs_context_limits limits,
    uint64_t& work_count,bool& cancelled,error& err) noexcept {
  rs_context_detail::meter meter{limits,work_count,cancelled,err};
  if(!meter.take(0))return false;
  if(words.empty()||!words.data||words.size()%2||members.empty()||!members.data)
    return fail(err,errc::invalid_graph,0,"RS local endpoint key or member span is invalid");
  const auto nodes=uint64_t(words.size()/2),leaves=uint64_t(members.size());
  uint64_t bound{};if(!decode_work_bound(nodes,leaves,bound,err))return false;
  const auto began=work_count;
  const auto take=[&](uint64_t count=1) noexcept {
    if(work_count<began||work_count-began>bound||count>bound-(work_count-began))
      return fail(err,errc::overflow,work_count,"RS local endpoint decoder exceeded its literal work bound");
    return meter.take(count);
  };
  for(size_t i=0;i<members.size();++i){
    if(!take())return false;
    if(members[i]==__UINT64_MAX__||(i&&members[i-1]>=members[i]))
      return fail(err,errc::invalid_graph,i,"RS local endpoint members are not unique sorted ranks");
  }
  struct frame {uint64_t node{},next{};};
  buffer<frame> pending{memory,true};buffer<uint8_t> seen{memory,true};
  out.nodes.clear();out.children.clear();
  if(!take(0)||!out.nodes.resize(size_t(nodes),err)||!out.children.resize(size_t(nodes-1),err)||
     !pending.reserve(size_t(nodes),err)||!seen.resize(size_t(leaves),err))return false;
  uint64_t next_child{},leaf_count{},internal_count{};
  for(uint64_t id=0;id<nodes;++id){
    if(!take(3))return false;
    while(!pending.empty()&&pending[pending.size()-1].next==2){
      if(!take())return false;
      pending.pop();
    }
    if(id){
      if(pending.empty())return fail(err,errc::invalid_graph,id,"RS local endpoint key has extra roots");
      auto& parent=pending[pending.size()-1];
      if(!take())return false;
      if(parent.next>=2)
        return fail(err,errc::invalid_graph,id,"RS local endpoint parent arity is invalid");
      const auto child=out.nodes[size_t(parent.node)].children_begin+parent.next++;
      if(child>=out.children.size())
        return fail(err,errc::invalid_graph,id,"RS local endpoint child span is invalid");
      out.children[size_t(child)]=id;memory.note_copy(sizeof(uint64_t));
    }
    const auto tag=words[size_t(2*id)],value=words[size_t(2*id+1)];
    rs_materialize_detail::node node{};
    if(tag==0){
      size_t low{},high=members.size();
      while(low<high){
        if(!take())return false;
        const auto middle=low+(high-low)/2;
        if(members[middle]<value)low=middle+1;else high=middle;
      }
      if(!take())return false;
      if(low==members.size()||members[low]!=value||seen[low])
        return fail(err,errc::invalid_graph,value,"RS local endpoint changes or repeats a member");
      seen[low]=1;node.logical_leaf=value;++leaf_count;
    }else if(tag==1){
      if(value||next_child>nodes-1||nodes-1-next_child<2)
        return fail(err,errc::invalid_graph,id,"RS local endpoint internal token or arity is invalid");
      node.children_begin=next_child;node.child_count=2;next_child+=2;++internal_count;
    }else return fail(err,errc::invalid_graph,id,"RS local endpoint token tag is invalid");
    out.nodes[size_t(id)]=node;memory.note_copy(sizeof(node));
    if(tag==1){
      if(!take()||!pending.push({id,0},err))return false;
      memory.note_copy(sizeof(frame));
    }
  }
  while(!pending.empty()){
    if(!take())return false;
    if(pending[pending.size()-1].next!=2)
      return fail(err,errc::invalid_graph,pending[pending.size()-1].node,"RS local endpoint key is truncated");
    pending.pop();
  }
  if(next_child!=nodes-1||leaf_count!=leaves||internal_count!=leaves-1)
    return fail(err,errc::invalid_graph,leaf_count,"RS local endpoint key coverage is incomplete");
  for(size_t rank=0;rank<seen.size();++rank){
    if(!take())return false;
    if(!seen[rank])return fail(err,errc::invalid_graph,rank,"RS local endpoint omits a member");
  }
  return take(0);
}
} // namespace ogi_phylo::rs_local_endpoint_detail
