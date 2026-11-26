#include <ogi_phylo/grammar_production_edit.hpp>
#include "graph_internal.hpp"

namespace ogi_phylo {
namespace {
bool active(const working_tree& tree,uint64_t node) noexcept {
  return node<tree.node_slots()&&tree.node_at(node).active;
}

bool incoming(const working_tree& tree,uint64_t child,grammar_production_removal& row,error& err) noexcept {
  if(!active(tree,child))return fail(err,errc::invalid_graph,child,"grammar production child is inactive");
  const auto id=tree.node_at(child).parent_edge;
  if(id>=tree.edge_slots())return fail(err,errc::invalid_graph,child,"grammar production incoming edge is absent");
  const auto& edge=tree.edge_at(id);
  if(!edge.active||edge.child!=child||!active(tree,edge.parent))
    return fail(err,errc::invalid_graph,child,"grammar production incoming edge changed");
  row={id,{edge.parent,child}};return true;
}

bool preserves_frontier(const grammar_production_edit& edit,uint64_t ua) noexcept {
  // Each removed child boundary is consumed exactly once by its new parent.
  // The retired junction is replaced by one fresh production with two atoms.
  uint32_t ua_before{},ua_after{},fresh_parents{},fresh_children{};
  for(uint32_t i=0;i<edit.before_count;++i){
    const auto& row=edit.before[i];
    if(row.arc.parent==ua)++ua_before;
    for(uint32_t j=0;j<i;++j)if(edit.before[j].edge==row.edge)return false;
    uint32_t after{};
    for(uint32_t j=0;j<edit.after_count;++j)if(edit.after[j].child==row.arc.child)++after;
    if(after!=(row.arc.child==edit.retired?0U:1U))return false;
  }
  for(uint32_t i=0;i<edit.after_count;++i){
    const auto& row=edit.after[i];
    if(row.parent==ua)++ua_after;
    if(row.parent==grammar_fresh_production)++fresh_children;
    if(row.child==grammar_fresh_production){++fresh_parents;continue;}
    if(row.parent==row.child||row.child==ua||
       (edit.retired!=spr_no_id&&row.parent==edit.retired))return false;
    uint32_t before{};
    for(uint32_t j=0;j<edit.before_count;++j)if(edit.before[j].arc.child==row.child)++before;
    if(before!=1)return false;
  }
  return ua_before==ua_after&&fresh_parents==1&&fresh_children==2;
}
} // namespace

bool plan_grammar_production_edit(const working_tree& tree,uint64_t donor,uint64_t receiver,
    grammar_production_edit& out,error& err) noexcept {
  err={};
  if(!tree.usable()||tree.trial_pending())
    return fail(err,errc::invalid_graph,0,"grammar production edit needs a restored working TREE");
  const auto ua=tree.root();
  if(donor==ua||receiver==ua||donor==tree.tree_root()||donor==receiver)
    return fail(err,errc::invalid_graph,donor,"grammar production donor or receiver is invalid");
  grammar_production_removal cut{},attachment{};
  if(!incoming(tree,donor,cut,err)||!incoming(tree,receiver,attachment,err))return false;
  const auto source=cut.arc.parent,destination=attachment.arc.parent;
  const auto& junction=tree.node_at(source);
  if(junction.kind!=node_kind::inner||junction.child_count<2)
    return fail(err,errc::invalid_graph,source,"grammar production source has no surviving children");
  grammar_production_edit edit{.working=&tree,.donor=donor,.receiver=receiver,
    .source_parent=source,.receiver_parent=destination,.grown_under=destination};
  for(auto n=receiver;n!=ua;){
    if(n==donor)return fail(err,errc::invalid_graph,receiver,"grammar production receiver lies inside the donor");
    if(++edit.ancestor_steps>tree.live_node_count())
      return fail(err,errc::invalid_graph,n,"grammar production ancestor path is cyclic");
    grammar_production_removal step{};
    if(!incoming(tree,n,step,err))return false;
    n=step.arc.parent;
  }
  edit.before[edit.before_count++]=cut;
  if(junction.child_count==2){
    if(receiver==source||destination==source)
      return fail(err,errc::invalid_graph,receiver,"grammar production binary junction would reproduce the old topology");
    grammar_production_removal old_junction{},bridge{};
    if(!incoming(tree,source,old_junction,err))return false;
    const auto sibling_edge=junction.first_child==cut.edge?junction.last_child:junction.first_child;
    if(sibling_edge>=tree.edge_slots())
      return fail(err,errc::invalid_graph,source,"grammar production binary sibling edge is absent");
    const auto sibling=tree.edge_at(sibling_edge).child;
    if(!incoming(tree,sibling,bridge,err))return false;
    if(bridge.edge!=sibling_edge||bridge.arc.parent!=source||sibling==donor)
      return fail(err,errc::invalid_graph,source,"grammar production binary sibling edge changed");
    edit.retired=source;edit.bridge=sibling;
    edit.before[edit.before_count++]=old_junction;
    edit.before[edit.before_count++]=bridge;
    edit.after[edit.after_count++]={old_junction.arc.parent,sibling};
  }
  edit.before[edit.before_count++]=attachment;
  edit.after[edit.after_count++]={destination,grammar_fresh_production};
  edit.after[edit.after_count++]={grammar_fresh_production,receiver};
  edit.after[edit.after_count++]={grammar_fresh_production,donor};
  if(!preserves_frontier(edit,ua))
    return fail(err,errc::invalid_graph,donor,"grammar production edit does not preserve its frontier");
  out=edit;return true;
}
} // namespace ogi_phylo
