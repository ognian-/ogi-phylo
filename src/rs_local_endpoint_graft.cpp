#include "rs_local_endpoint_graft_internal.hpp"

namespace ogi_phylo::rs_local_endpoint_detail {
bool graft(const rs_context_detail::fixed_tree& whole,const rs_materialize_detail::tree& local,uint64_t cut,
    rs_materialize_detail::tree& out,memory_budget& scratch,rs_context_limits limits,
    uint64_t& count,bool& cancelled,error& err) noexcept {
  rs_context_detail::meter work{limits,count,cancelled,err};
  if(whole.nodes.empty()||local.nodes.empty()||!out.nodes.empty()||!out.children.empty())
    return fail(err,errc::invalid_graph,0,"endpoint lift needs a fixed source and fresh destination");
  struct queued {uint64_t id{};bool local{};};buffer<queued> queue{scratch,true};
  if(!work.take()||!queue.push({0,false},err))return false;
  scratch.note_copy(sizeof(queued));
  uint64_t replacements{};
  for(size_t id=0;id<queue.size();++id){
    if(!work.take())return false;
    auto current=queue[id];
    if(!current.local&&whole.nodes[size_t(current.id)].source==cut){current={0,true};++replacements;}
    rs_materialize_detail::node node{};node.children_begin=out.children.size();
    node.logical_leaf=current.local?local.nodes[size_t(current.id)].logical_leaf:whole.nodes[size_t(current.id)].logical_leaf;
    node.child_count=current.local?local.nodes[size_t(current.id)].child_count:whole.nodes[size_t(current.id)].child_count;
    const auto first=current.local?local.nodes[size_t(current.id)].children_begin:whole.nodes[size_t(current.id)].children_begin;
    for(uint64_t side=0;side<node.child_count;++side){
      if(!work.take())return false;
      if(queue.size()>=whole.nodes.size())return fail(err,errc::invalid_graph,id,"endpoint whole lift exceeds carrier");
      const auto child=current.local?local.children[size_t(first+side)]:whole.children[size_t(first+side)];
      const auto next=queue.size();
      if(!queue.push({child,current.local},err)||!out.children.push(next,err))return false;
      scratch.note_copy(sizeof(queued)+sizeof(uint64_t));
    }
    if(!out.nodes.push(node,err))return false;
    scratch.note_copy(sizeof(node));
  }
  return (replacements==1&&out.nodes.size()==whole.nodes.size())||
    fail(err,errc::invalid_graph,replacements,"endpoint whole lift must replace one complete clade");
}
}
