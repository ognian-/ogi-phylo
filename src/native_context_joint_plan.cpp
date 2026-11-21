#include "native_context_joint_plan.hpp"
namespace ogi_phylo::native_context_detail {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
struct pair {uint64_t family{},witness{};};
bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
 return checked_add(value,amount,value)||fail(err,errc::overflow,0,"joint scaffold count overflows");
}
}
bool prepare_joint_plan(const graph& family,const witness_data& original,const uint64_t* carriers,size_t count,
    memory_budget& query,native_context_joint_policy policy,joint_plan& plan,native_context_joint_report& report,
    error& err,ogi::stop_token stop) noexcept {
 const auto& whole=original.whole;context_work work{policy.preparation_work,report.preparation_work,err,stop};
 if(!family.finalized||!family.memory||family.root>=family.nodes.size())
  return fail(err,errc::invalid_graph,0,"joint FAMILY must be a finalized whole grammar");
 if(family.nodes.size()>policy.chart.max_nodes||family.edges.size()>policy.chart.max_edges)
  return fail(err,errc::resource_limit,0,"joint FAMILY exceeds captured graph caps");
 const load_options checking{.memory=&query,.max_nodes=policy.chart.max_nodes,.max_edges=policy.chart.max_edges};
 const auto began=clock_ns();const bool valid=validate_semantics(family,checking,err);
 if(!add(report.validation_ns,clock_ns()-began,err)||!valid||!work.take(0))return false;
 if(family.nodes[family.root].kind!=node_kind::ua||family.nodes[family.root].genome.id||family.nodes[family.root].genome.count)
  return fail(err,errc::invalid_graph,0,"joint FAMILY requires ordinary reference UA");
 int order{};
 if(!compare_context_text(whole,whole.reference_id,family,family.reference_id,order,work)||order)
  return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"joint FAMILY reference identity differs");
 if(!compare_context_text(whole,whole.reference_sequence,family,family.reference_sequence,order,work)||order)
  return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"joint FAMILY reference sequence differs");
 buffer<uint64_t> leaf_map{query,true},source_to_witness{query,true};
 buffer<uint8_t> seen_leaves{query,true},touch{query,true},ports{query,true},seen{query,true},active{query,true},terminal{query,true};
 if(!work.take(family.nodes.size())||!leaf_map.resize(family.nodes.size(),err)||
    !work.take(family.nodes.size())||!source_to_witness.resize(family.nodes.size(),err)||
    !work.take(whole.nodes.size())||!seen_leaves.resize(whole.nodes.size(),err)||!touch.resize(whole.nodes.size(),err)||!ports.resize(whole.nodes.size(),err)||
    !work.take(family.nodes.size())||!seen.resize(family.nodes.size(),err)||!active.resize(family.nodes.size(),err)||!terminal.resize(family.nodes.size(),err))return false;
 for(auto& id:leaf_map)id=none;for(auto& id:source_to_witness)id=none;
 uint64_t leaves{};
 for(uint64_t id=0;id<family.nodes.size();++id){
  if(!work.take())return false;const auto& n=family.nodes[id];if(n.kind!=node_kind::leaf)continue;
  if(n.compat_sample_present&&(!n.compat_sample.size||(n.sample_count&&
     (!compare_context_text(family,n.compat_sample,family,family.samples[n.samples_begin],order,work)||order))))
   return err.code!=errc::none?false:fail(err,errc::invalid_graph,id,"joint FAMILY leaf aliases differ");
  uint64_t original_leaf{};if(!original.find_leaf(family,id,original_leaf,work))return false;
  if(seen_leaves[size_t(original_leaf)])return fail(err,errc::invalid_graph,id,"joint FAMILY repeats an original leaf");
  seen_leaves[size_t(original_leaf)]=1;leaf_map[size_t(id)]=original_leaf;++leaves;
 }
 if(leaves!=original.sorted.size())return fail(err,errc::invalid_graph,leaves,"joint FAMILY observation universe differs");
 for(size_t i=0;i<count;++i){
  ports[size_t(carriers[i])]=uint8_t(i+1);
  for(auto node=carriers[i];node!=none;node=original.parent[size_t(node)]){if(!work.take())return false;touch[size_t(node)]=1;}
 }
 buffer<pair> queue{query,true};buffer<uint64_t> closure{query,true};
 if(!queue.push({family.root,whole.root},err))return false;
 for(size_t at=0;at<queue.size();++at){
  if(!work.take())return false;const auto item=queue[at];const auto fn=item.family,wn=item.witness;
  if(fn>=family.nodes.size()||wn>=whole.nodes.size()||seen[size_t(fn)])
   return fail(err,errc::invalid_graph,fn,"joint fixed scaffold repeats or escapes a node");
  seen[size_t(fn)]=255;source_to_witness[size_t(fn)]=wn;if(touch[size_t(wn)])active[size_t(fn)]=1;
  const auto& f=family.nodes[fn];const auto& w=whole.nodes[wn];
  if(f.kind!=w.kind)return fail(err,errc::invalid_graph,fn,"joint fixed scaffold node kind differs");
  if(w.kind==node_kind::leaf){if(leaf_map[size_t(fn)]!=wn)return fail(err,errc::invalid_graph,fn,"joint fixed leaf differs");continue;}
  uint64_t cursor{};
  for(uint64_t j=0;j<w.outgoing_count;++j){
   if(!work.take())return false;const auto& we=whole.edges[whole.outgoing[w.outgoing_begin+j]];
   if(cursor>=f.outgoing_count)return fail(err,errc::invalid_graph,fn,"joint fixed scaffold is missing a child group");
   const auto first=cursor;const auto& first_edge=family.edges[family.outgoing[f.outgoing_begin+cursor]];
   if(first_edge.clade!=we.clade)return fail(err,errc::invalid_graph,fn,"joint fixed scaffold child groups differ");
   do{if(!work.take())return false;++cursor;}
   while(cursor<f.outgoing_count&&family.edges[family.outgoing[f.outgoing_begin+cursor]].clade==we.clade);
   if(ports[size_t(we.child)]){
    const auto port=ports[size_t(we.child)];closure.clear();
    for(auto k=first;k<cursor;++k)if(!closure.push(family.edges[family.outgoing[f.outgoing_begin+k]].child,err))return false;
    uint64_t local_leaves{};
    for(size_t head=0;head<closure.size();++head){
     if(!work.take())return false;const auto id=closure[head];
     if(seen[size_t(id)]==port)continue;
     if(seen[size_t(id)])return fail(err,errc::invalid_graph,id,"joint port crosses another port or fixed scaffold");
     seen[size_t(id)]=port;active[size_t(id)]=1;const auto& node=family.nodes[id];
     if(node.kind==node_kind::leaf){
      auto ancestor=leaf_map[size_t(id)];const auto original_leaf=ancestor;
      while(original.depth[size_t(ancestor)]>original.depth[size_t(we.child)]){if(!work.take())return false;ancestor=original.parent[size_t(ancestor)];}
      if(ancestor!=we.child)return fail(err,errc::invalid_graph,id,"joint port includes a leaf outside its given carrier");
      terminal[size_t(id)]=1;source_to_witness[size_t(id)]=original_leaf;++local_leaves;
     }else if(node.kind!=node_kind::inner)return fail(err,errc::invalid_graph,id,"joint port contains another UA");
     for(uint64_t k=0;k<node.outgoing_count;++k){if(!work.take()||!closure.push(family.edges[family.outgoing[node.outgoing_begin+k]].child,err))return false;}
    }
    if(local_leaves!=original.counts[size_t(we.child)])return fail(err,errc::invalid_graph,we.child,"joint port does not cover its exact carrier");
   }else{
    if(cursor-first!=1)return fail(err,errc::invalid_graph,fn,"joint fixed scaffold has an alternative outside the ports");
    if(!touch[size_t(we.child)]&&touch[size_t(wn)]){active[size_t(first_edge.child)]=terminal[size_t(first_edge.child)]=1;++report.fixed_roots;}
    if(!queue.push({first_edge.child,we.child},err))return false;
   }
  }
  if(cursor!=f.outgoing_count)return fail(err,errc::invalid_graph,fn,"joint fixed scaffold has an extra child group");
 }
 for(uint64_t id=0;id<family.nodes.size();++id){if(!work.take())return false;
  if(!seen[size_t(id)])return fail(err,errc::invalid_graph,id,"joint FAMILY contains geometry outside the validated scaffold and ports");
 }
 for(const auto id:family.topological){
  if(!work.take())return false;if(!active[size_t(id)])continue;
  if(!plan.active_nodes.push(id,err))return false;
  if(terminal[size_t(id)]){
   if(source_to_witness[size_t(id)]==none)return fail(err,errc::invalid_graph,id,"joint terminal lacks original witness provenance");
   if(!plan.terminal_source_nodes.push(id,err)||!plan.terminal_witness_nodes.push(source_to_witness[size_t(id)],err))return false;
  }
 }
 report.active_nodes=plan.active_nodes.size();report.terminals=plan.terminal_source_nodes.size();
 report.hidden_nodes=family.nodes.size()-report.active_nodes;report.scaffold_verified=true;
 if(report.active_nodes>policy.max_active_nodes||report.terminals>policy.max_terminals)
  return fail(err,errc::resource_limit,report.active_nodes,"joint active scaffold exceeds declared profile caps");
 return true;
}
} // namespace ogi_phylo::native_context_detail
