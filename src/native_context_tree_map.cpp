#include "native_context_search_internal.hpp"
#include <ogi/fallible_sort_u64.hpp>
namespace ogi_phylo::native_context_detail {
namespace {
struct name_order {const graph& whole;context_work& work;};
bool compare_names(void* raw,uint64_t a,uint64_t b,int& order) noexcept {
  auto& value=*static_cast<name_order*>(raw);
  return compare_context_text(value.whole,context_name(value.whole,a),value.whole,context_name(value.whole,b),order,value.work);
}
}
bool map_context_tree(const state& context,const graph& local,buffer<local_node>& topology,
    uint64_t& root,uint64_t& local_leaves,context_work& work) noexcept {
  const auto& w=context.witness;const auto& b=context.basis();root=none;local_leaves=0;
  if(!local.finalized||!local.memory||local.memory==&context.owner||local.memory==&context.scratch||
     local.nodes.size()>context.limits.max_nodes||local.root>=local.nodes.size())
    return fail(work.problem,errc::invalid_graph,0,"native context local input needs bounded independent TREE ownership");
  uint64_t final_nodes{};
  if(w.nodes.size()<b.local_witness.size()||!checked_add(w.nodes.size()-b.local_witness.size(),local.nodes.size()-1,final_nodes)||final_nodes>context.limits.max_nodes)
    return fail(work.problem,errc::resource_limit,local.nodes.size(),"native context local topology exceeds whole output node cap");
  if(!work.take(0))return false;
  const load_options intake{.memory=&context.scratch,.max_nodes=context.limits.max_nodes,.max_edges=context.limits.max_nodes};validation_metrics valid{};
  if(!validate_semantics(local,intake,work.problem,&valid)||!valid.tree_fast_path||local.nodes[local.root].kind!=node_kind::ua||
     local.nodes[local.root].outgoing_count!=1||local.nodes[local.root].genome.id||local.nodes[local.root].genome.count)
    return work.problem.code!=errc::none?false:fail(work.problem,errc::invalid_graph,local.root,"native context local topology needs one ordinary reference UA");
  int order{};
  if(!compare_context_text(w,w.reference_sequence,local,local.reference_sequence,order,work)||order)
    return work.problem.code!=errc::none?false:fail(work.problem,errc::invalid_graph,0,"native context local reference sequence differs");
  if(!compare_context_text(w,w.reference_id,local,local.reference_id,order,work)||order)
    return work.problem.code!=errc::none?false:fail(work.problem,errc::invalid_graph,0,"native context local reference identity differs");
  if(topology.size()<local.nodes.size()&&!topology.resize(local.nodes.size(),work.problem))return false;
  for(auto& node:topology){if(!work.take())return false;node={};}
  buffer<uint8_t> seen{context.scratch,true};buffer<uint64_t> sorted{context.scratch,true};
  if(!seen.resize(w.nodes.size(),work.problem))return false;
  const auto* shared=b.shared_witness;
  if(!shared){
    for(const auto leaf:context.leaves())if(!sorted.push(leaf,work.problem))return false;
    name_order names{w,work};if(!ogi::fallible_sort_u64(sorted.data(),sorted.size(),compare_names,&names))return false;
  }
  root=local.edges[local.outgoing[local.nodes[local.root].outgoing_begin]].child;
  for(uint64_t id=0;id<local.nodes.size();++id){
    if(!work.take())return false;if(id==local.root)continue;
    const auto& source=local.nodes[id];auto& destination=topology[size_t(id)];destination.active=true;
    if(source.kind==node_kind::leaf){
      uint64_t original=none;
      if(shared){if(!shared->find_leaf(local,id,original,work))return false;}
      else{
        if(source.sample_count>1||(!source.sample_count&&(!source.compat_sample_present||!source.compat_sample.size)))return fail(work.problem,errc::invalid_graph,id,"native context local terminal is not singly named");
        uint64_t low{},high=sorted.size();const auto wanted=context_name(local,id);
        while(low<high){const auto mid=low+(high-low)/2;if(!compare_context_text(w,context_name(w,sorted[size_t(mid)]),local,wanted,order,work))return false;if(order<0)low=mid+1;else high=mid;}
        if(low==sorted.size())return fail(work.problem,errc::invalid_graph,id,"native context local taxon absent from carrier");original=sorted[size_t(low)];
        if(!compare_context_text(w,context_name(w,original),local,wanted,order,work)||order)return work.problem.code!=errc::none?false:fail(work.problem,errc::invalid_graph,id,"native context local taxon absent from carrier");
        uint64_t cells{};if(!checked_add(source.genome.count,w.nodes[original].genome.count,cells)||!checked_add(cells,1,cells))return fail(work.problem,errc::overflow,id,"native context leaf comparison overflows");
        if(!work.take(cells)||!local.genome_storage.compare(source.genome,w.genome_storage,w.nodes[original].genome,order,work.problem))return false;
        if(order)return fail(work.problem,errc::invalid_graph,id,"native context local original genome differs");
      }
      if(original>=context.members().size()||!context.members()[size_t(original)]||seen[size_t(original)])return fail(work.problem,errc::invalid_graph,id,"native context local leaf set differs from carrier");
      seen[size_t(original)]=1;destination.witness_leaf=original;++local_leaves;
    }else if(source.kind!=node_kind::inner)return fail(work.problem,errc::invalid_graph,id,"native context local subtree contains another UA");
    for(uint64_t j=0;j<source.outgoing_count;++j){
      if(!work.take())return false;const auto child=local.edges[local.outgoing[source.outgoing_begin+j]].child;
      auto& c=topology[size_t(child)];c.parent=id;c.previous=destination.last;
      if(destination.last!=none)topology[size_t(destination.last)].next=child;else destination.first=child;
      destination.last=child;++destination.children;
    }
  }
  return local_leaves==context.leaves().size()||fail(work.problem,errc::invalid_graph,local_leaves,"native context local terminal count differs");
}
} // namespace ogi_phylo::native_context_detail
