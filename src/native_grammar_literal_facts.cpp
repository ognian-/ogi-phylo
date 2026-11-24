#include "native_grammar_literal_internal.hpp"

namespace ogi_phylo::native_literal_detail {
namespace {
text_ref leaf_name(const graph& g,uint64_t id) noexcept {
  const auto& n=g.nodes[id];return n.sample_count?g.samples[n.samples_begin]:n.compat_sample;
}
bool text_compare(const graph& a,text_ref x,const graph& b,text_ref y,int& order,work& w) noexcept {
  if(x.offset>a.strings.size()||x.size>a.strings.size()-x.offset||y.offset>b.strings.size()||y.size>b.strings.size()-y.offset)
    return w.invalid(0,"literal text extent invalid");
  for(uint64_t k=0;k<smaller(x.size,y.size);++k){if(!w.take())return false;
    const auto p=a.strings[x.offset+k],q=b.strings[y.offset+k];if(p!=q){order=p<q?-1:1;return true;}}
  order=x.size<y.size?-1:x.size>y.size?1:0;return true;
}
struct name_order {facts& f;work& w;};
bool by_name(void* raw,uint64_t a,uint64_t b,int& order) noexcept {
  auto& c=*static_cast<name_order*>(raw);return text_compare(*c.f.current,leaf_name(*c.f.current,c.f.owners[a]),
    *c.f.current,leaf_name(*c.f.current,c.f.owners[b]),order,c.w);
}
struct shape_order {const shape& value;work& w;};
bool by_group(void* raw,uint64_t a,uint64_t b,int& order) noexcept {
  auto& c=*static_cast<shape_order*>(raw);if(!c.w.take())return false;
  const auto x=c.value.groups[a].leaves.id,y=c.value.groups[b].leaves.id;order=x<y?-1:x>y?1:0;return true;
}
bool by_clade(void* raw,uint64_t a,uint64_t b,int& order) noexcept {
  auto& c=*static_cast<shape_order*>(raw);if(!c.w.take())return false;
  const auto x=c.value.leaves[a].id,y=c.value.leaves[b].id;
  order=x<y?-1:x>y?1:a<b?-1:a>b?1:0;return true;
}
bool unite(leaf_set_handle a,leaf_set_handle b,leaf_set_handle& into,bool& overlap,work& w) noexcept {
  if(!w.take(2))return false;const auto before=w.f.sets.metrics().union_node_visits,began=clock_ns();
  const bool okay=w.f.sets.unite(a,b,into,overlap,w.problem);
  const auto after=w.f.sets.metrics().union_node_visits;
  accumulate(w.f.metrics.set_node_visits,after==none||before==none||after<before?none:after-before);
  accumulate(w.f.metrics.set_ns,clock_ns()-began);return okay;
}
bool one_name(const graph& g,uint64_t id,work& w) noexcept {
  const auto& n=g.nodes[id];if(n.sample_count>1||(!n.sample_count&&!n.compat_sample_present))
    return w.unsupported(id,"literal core requires singly named uncondensed leaves",native_grammar_literal_refusal::unsupported_observation);
  const auto name=leaf_name(g,id);if(!name.size||name.offset>g.strings.size()||name.size>g.strings.size()-name.offset)
    return w.invalid(id,"literal leaf name extent invalid");
  if(n.sample_count&&n.compat_sample_present){int order{};
    if(!text_compare(g,g.samples[n.samples_begin],g,n.compat_sample,order,w))return false;
    if(order)return w.unsupported(id,"literal leaf aliases disagree",native_grammar_literal_refusal::unsupported_observation);}
  return true;
}
uint64_t hash_word(uint64_t h,uint64_t n) noexcept {for(unsigned k=0;k<8;++k){h=(h^(n&255))*1099511628211ULL;n>>=8;}return h;}
struct hash_order {const buffer<uint64_t>& hashes;work& w;};
bool by_hash(void* raw,uint64_t a,uint64_t b,int& order) noexcept {
  auto& c=*static_cast<hash_order*>(raw);if(!c.w.take())return false;const auto x=c.hashes[a],y=c.hashes[b];
  order=x<y?-1:x>y?1:a<b?-1:a>b?1:0;return true;
}
}
bool frame(const graph& current,facts& f,work& w) noexcept {
  if(!w.take())return false;
  return (&current==f.current&&current.finalized&&current.memory==f.current_memory&&
    current.nodes.size()==f.source_nodes&&current.edges.size()==f.source_edges&&current.root==f.source_root)||
    w.invalid(0,"literal Current epoch changed");
}
bool input_ready(const graph& g,uint64_t nodes,uint64_t edges,bool tree,memory_budget& query,work& w) noexcept {
  if(!w.take(0))return false;
  if(g.nodes.size()>nodes||g.edges.size()>edges)return w.capacity(g.nodes.size(),"literal input graph cap",native_grammar_patch_stop::source_limit);
  if(!g.memory||!g.finalized||!g.nodes.size()||g.nodes.size()>=__SIZE_MAX__||g.root>=g.nodes.size())
    return w.invalid(0,"literal needs finalized bounded graphs");
  const auto began=clock_ns();const load_options options{.memory=&query,.max_nodes=nodes,.max_edges=edges};validation_metrics validated{};
  const bool valid=validate_semantics(g,options,w.problem,&validated)&&validate_genome_consistency(g,options,w.problem);
  accumulate(w.f.metrics.validation_ns,clock_ns()-began);if(!valid||!w.take(0))return false;
  const auto& ua=g.nodes[g.root];if(ua.kind!=node_kind::ua||ua.genome.id||ua.genome.count||!ua.outgoing_count)
    return w.unsupported(g.root,"literal core requires ordinary reference UA",native_grammar_literal_refusal::unsupported_observation);
  if(tree&&(!validated.tree_fast_path||ua.outgoing_count!=1))return w.invalid(g.root,"literal input must be one ordinary TREE");
  for(uint64_t k=0;k<ua.outgoing_count;++k){if(!w.take())return false;
    if(g.edges[g.outgoing[ua.outgoing_begin+k]].clade)return w.invalid(g.root,"literal UA has multiple typed groups");}
  const auto ref=g.reference_sequence;if(ref.offset>g.strings.size()||ref.size>g.strings.size()-ref.offset)
    return w.invalid(0,"literal reference extent invalid");
  for(uint64_t k=0;k<ref.size;++k){if(!w.take())return false;if(base(g.strings[ref.offset+k])<0)
    return w.unsupported(k,"literal reference must be concrete",native_grammar_literal_refusal::unsupported_observation);}
  // Literal/W internal assignments are not observations or copied payload.
  // Current anchors/transitions retain the existing concrete-record scope.
  if(!tree)for(uint64_t k=0;k<g.mutations.size();++k){if(!w.take())return false;const auto& m=g.mutations[k];
    if(m.allele_count!=1||m.alleles_begin>=g.alleles.size()||g.alleles[m.alleles_begin]<0||g.alleles[m.alleles_begin]>3)
      return w.unsupported(k,"literal requires concrete singleton mutation records",native_grammar_literal_refusal::unsupported_observation);}
  return true;
}
bool initialize_names(facts& f,work& w) noexcept {
  const auto& g=*f.current;if(!w.take(g.nodes.size())||!f.blocks.resize(g.nodes.size(),w.problem))return false;
  for(uint64_t id=0;id<g.nodes.size();++id){if(!w.take())return false;if(g.nodes[id].kind!=node_kind::leaf)continue;
    if(!one_name(g,id,w)||!f.owners.push(id,w.problem))return false;f.owner.note_copy(sizeof(uint64_t));}
  if(f.owners.empty()||f.owners.size()>uint64_t(INT64_MAX))return w.invalid(0,"literal named universe extent invalid");
  buffer<uint64_t> order{f.owner},owners{f.owner};if(!order.resize(f.owners.size(),w.problem)||!owners.resize(f.owners.size(),w.problem))return false;
  for(uint64_t k=0;k<order.size();++k){if(!w.take())return false;order[k]=k;}name_order sorted{f,w};
  if(!ogi::fallible_sort_u64(order.data(),order.size(),by_name,&sorted))return false;
  for(uint64_t k=0;k<order.size();++k){if(!w.take())return false;if(k){int relation{};if(!by_name(&sorted,order[k-1],order[k],relation))return false;
      if(!relation)return w.unsupported(k,"literal Current repeats a named observation",native_grammar_literal_refusal::unsupported_observation);}
    owners[k]=f.owners[order[k]];if(!f.sets.singleton(k,f.blocks[owners[k]],w.problem))return false;}
  f.owner.note_copy(order.size()*sizeof(uint64_t));f.owners=static_cast<buffer<uint64_t>&&>(owners);return true;
}
bool build_shape(const graph& g,uint64_t root,shape& into,memory_budget& query,work& w) noexcept {
  auto& f=w.f;if(root>=g.nodes.size())return w.invalid(root,"literal subtree root absent");
  int relation{};if(!text_compare(*f.current,f.current->reference_id,g,g.reference_id,relation,w)||relation||
    !text_compare(*f.current,f.current->reference_sequence,g,g.reference_sequence,relation,w)||relation)
    return w.problem.code!=errc::none?false:w.invalid(0,"literal reference identity changed");
  into.source=&g;uint64_t extent{};if(!checked_add(g.nodes.size(),1,extent)||extent>__SIZE_MAX__)
    return fail(w.problem,errc::overflow,0,"literal shape extent overflow");
  if(!w.take(g.nodes.size())||!into.leaves.resize(g.nodes.size(),w.problem)||!into.offsets.resize(size_t(extent),w.problem)||
    !into.reached.resize(g.nodes.size(),w.problem))return false;
  buffer<uint64_t> queue{query};if(!queue.push(root,w.problem))return false;into.reached[root]=1;
  for(size_t at=0;at<queue.size();++at){const auto& n=g.nodes[queue[at]];for(uint64_t k=0;k<n.outgoing_count;++k){if(!w.take())return false;
      const auto child=g.edges[g.outgoing[n.outgoing_begin+k]].child;if(!into.reached[child]){into.reached[child]=1;if(!queue.push(child,w.problem))return false;}}}
  for(uint64_t id=0;id<g.nodes.size();++id){if(!w.take())return false;into.offsets[id]=into.groups.size();if(!into.reached[id])continue;const auto& n=g.nodes[id];
    for(uint64_t k=0;k<n.outgoing_count;){const auto begin=n.outgoing_begin+k,clade=g.edges[g.outgoing[begin]].clade;
      do{if(!w.take())return false;++k;}while(k<n.outgoing_count&&g.edges[g.outgoing[n.outgoing_begin+k]].clade==clade);
      if(!into.groups.push({id,clade,begin,n.outgoing_begin+k-begin,{}},w.problem))return false;}
    if(n.kind!=node_kind::leaf)continue;if(!one_name(g,id,w))return false;const auto wanted=leaf_name(g,id);uint64_t low{},high=f.owners.size();
    while(low<high){const auto mid=low+(high-low)/2;if(!text_compare(*f.current,leaf_name(*f.current,f.owners[mid]),g,wanted,relation,w))return false;if(relation<0)low=mid+1;else high=mid;}
    if(low==f.owners.size()||!text_compare(*f.current,leaf_name(*f.current,f.owners[low]),g,wanted,relation,w)||relation)
      return w.problem.code!=errc::none?false:w.invalid(id,"literal unknown named observation");
    bool same{};if(!same_genome(*f.current,f.owners[low],g,id,same,w))return false;if(!same)return w.invalid(id,"literal leaf observation changed");
    into.leaves[id]=f.blocks[f.owners[low]];
  }
  into.offsets[g.nodes.size()]=into.groups.size();if(!into.sorted.resize(into.groups.size(),w.problem))return false;
  for(size_t at=g.topological.size();at;){const auto id=g.topological[--at];if(!into.reached[id])continue;if(!w.take())return false;
    for(uint64_t k=into.offsets[id];k<into.offsets[id+1];++k){auto& p=into.groups[k];p.leaves=into.leaves[g.edges[g.outgoing[p.begin]].child];
      if(!p.leaves.count)return w.invalid(id,"literal child has empty coverage");
      for(uint64_t j=1;j<p.count;++j){if(!w.take())return false;if(into.leaves[g.edges[g.outgoing[p.begin+j]].child].id!=p.leaves.id)
        return w.invalid(id,"literal alternatives change typed coverage");}
      leaf_set_handle combined{};bool overlap{};if(!unite(into.leaves[id],p.leaves,combined,overlap,w))return false;
      if(overlap)return w.invalid(id,"literal child groups overlap");into.leaves[id]=combined;into.sorted[k]=k;
    }
    shape_order sorted{into,w};const auto first=into.offsets[id],count=into.offsets[id+1]-first;
    if(!ogi::fallible_sort_u64(count?into.sorted.data()+first:nullptr,size_t(count),by_group,&sorted))return false;
  }
  return true;
}
bool same_partition(const shape& a,uint64_t x,const shape& b,uint64_t y,work& w) noexcept {
  if(!w.take())return false;if(a.source->nodes[x].kind!=b.source->nodes[y].kind||a.leaves[x].id!=b.leaves[y].id||a.offsets[x+1]-a.offsets[x]!=b.offsets[y+1]-b.offsets[y])return false;
  for(uint64_t k=0;k<a.offsets[x+1]-a.offsets[x];++k){if(!w.take())return false;
    if(a.groups[a.sorted[a.offsets[x]+k]].leaves.id!=b.groups[b.sorted[b.offsets[y]+k]].leaves.id)return false;}
  return true;
}
bool same_genome(const graph& a,uint64_t x,const graph& b,uint64_t y,bool& equal,work& w) noexcept {
  equal=false;if(x>=a.nodes.size()||y>=b.nodes.size())return w.invalid(x,"literal genome node absent");
  auto left=a.genome_storage.begin(a.nodes[x].genome),right=b.genome_storage.begin(b.nodes[y].genome);
  for(;;){if(!w.take(2))return false;genome_entry p{},q{};const bool lp=a.genome_storage.next(left,p),rp=b.genome_storage.next(right,q);
    if(lp!=rp)return true;if(!lp){equal=true;return true;}if(p.position!=q.position||p.base!=q.base)return true;}
}
bool canonical_unique(const graph& current,const shape& actual,memory_budget& memory,work& w) noexcept {
  buffer<uint64_t> hashes{memory},order{memory};if(!w.take(current.nodes.size())||!hashes.resize(current.nodes.size(),w.problem)||!order.resize(current.nodes.size(),w.problem))return false;
  for(uint64_t id=0;id<current.nodes.size();++id){uint64_t h=hash_word(1469598103934665603ULL,uint64_t(current.nodes[id].kind));h=hash_word(h,actual.leaves[id].id);h=hash_word(h,actual.offsets[id+1]-actual.offsets[id]);
    for(uint64_t k=actual.offsets[id];k<actual.offsets[id+1];++k){if(!w.take())return false;h=hash_word(h,actual.groups[actual.sorted[k]].leaves.id);}
    auto cursor=current.genome_storage.begin(current.nodes[id].genome);for(;;){if(!w.take())return false;genome_entry e{};if(!current.genome_storage.next(cursor,e))break;h=hash_word(hash_word(h,uint64_t(e.position)),uint64_t(e.base));}hashes[id]=h;order[id]=id;
  }
  hash_order sorted{hashes,w};if(!ogi::fallible_sort_u64(order.data(),order.size(),by_hash,&sorted))return false;
  for(size_t i=0;i<order.size();++i)for(size_t j=i+1;j<order.size()&&hashes[order[i]]==hashes[order[j]];++j){if(!w.take())return false;
    if(!same_partition(actual,order[i],actual,order[j],w)){if(w.problem.code!=errc::none)return false;continue;}bool same{};
    if(!same_genome(current,order[i],current,order[j],same,w))return false;if(same)return w.unsupported(order[j],"literal Current has duplicate canonical identities",native_grammar_literal_refusal::source_canonical_duplicate);}
  return true;
}
bool ancestors(const graph& g,uint64_t parent,buffer<uint8_t>& forbidden,memory_budget& memory,work& w) noexcept {
  buffer<uint64_t> queue{memory};if(parent>=g.nodes.size())return w.invalid(parent,"literal parent absent");
  if(!w.take(g.nodes.size())||!forbidden.resize(g.nodes.size(),w.problem)||!queue.push(parent,w.problem))return false;forbidden[parent]=1;
  for(size_t at=0;at<queue.size();++at){const auto& n=g.nodes[queue[at]];for(uint64_t k=0;k<n.incoming_count;++k){if(!w.take())return false;
    const auto p=g.edges[g.incoming[n.incoming_begin+k]].parent;if(!forbidden[p]){forbidden[p]=1;if(!queue.push(p,w.problem))return false;}}}return true;
}
bool edge_present(const graph& g,uint64_t parent,uint64_t child,uint64_t clade,bool& found,work& w) noexcept {
  found=false;if(parent>=g.nodes.size()||child>=g.nodes.size())return w.invalid(parent,"literal required node absent");const auto& n=g.nodes[parent];
  for(uint64_t k=0;k<n.outgoing_count;++k){if(!w.take())return false;const auto& edge=g.edges[g.outgoing[n.outgoing_begin+k]];
    if(edge.clade==clade&&edge.child==child){found=true;break;}}return true;
}
bool checked_port(const graph& g,facts& f,native_grammar_literal_port port,uint64_t& attachment,work& w) noexcept {
  attachment=none;if(port.parent>=g.nodes.size()||port.anchor>=g.nodes.size()||port.parent==g.root||
    g.nodes[port.parent].kind!=node_kind::inner||g.nodes[port.anchor].kind!=node_kind::inner)
    return w.invalid(port.parent,"literal requires actual proper inner port/anchor");
  const auto& n=g.nodes[port.parent];for(uint64_t k=0;k<n.outgoing_count;++k){if(!w.take())return false;const auto id=g.outgoing[n.outgoing_begin+k];const auto& edge=g.edges[id];
    if(edge.clade==port.clade&&edge.child==port.anchor){attachment=id;break;}}
  if(attachment==none)return w.invalid(port.anchor,"literal anchor is not attached at actual port");
  const auto leaves=f.actual.leaves[port.anchor];if(!leaves.count||leaves.count>=f.actual.leaves[g.root].count)
    return w.invalid(port.anchor,"literal region must exclude some original taxa");
  return true;
}
bool membership::find(uint64_t node,uint64_t wanted,uint64_t& row,work& w) const noexcept {
  row=none;if(node>=first.size())return false;for(uint64_t k=0;k<count[node];++k){if(!w.take())return false;
    const auto at=first[node]+k;if(rows[at].target==wanted){row=at;return true;}}return false;
}
bool membership::initialize(work& w) noexcept {
  const auto& g=*source.source;const auto& t=*target.source;
  uint64_t extent{};if(!checked_add(g.nodes.size(),t.nodes.size(),extent))return fail(w.problem,errc::overflow,0,"literal membership extent overflow");
  if(!w.take(extent)||!first.resize(g.nodes.size(),w.problem)||!count.resize(g.nodes.size(),w.problem)||
    !targets.resize(t.nodes.size(),w.problem)||!target_order.resize(t.nodes.size(),w.problem))return false;
  for(uint64_t i=0;i<t.nodes.size();++i)target_order[i]=i;shape_order sorted{target,w};
  if(!ogi::fallible_sort_u64(target_order.data(),target_order.size(),by_clade,&sorted))return false;
  for(size_t at=g.topological.size();at;){const auto node=g.topological[--at];first[node]=rows.size();const auto clade=source.leaves[node].id;size_t low{},high=target_order.size();
    while(low<high){if(!w.take())return false;const auto mid=low+(high-low)/2;if(target.leaves[target_order[mid]].id<clade)low=mid+1;else high=mid;}
    for(size_t j=low;j<target_order.size()&&target.leaves[target_order[j]].id==clade;++j){if(!w.take())return false;const auto wanted=target_order[j];
      if(!target.reached[wanted]||g.nodes[node].kind!=t.nodes[wanted].kind||source.offsets[node+1]-source.offsets[node]!=target.offsets[wanted+1]-target.offsets[wanted])continue;
      const auto checkpoint=choices.size();bool okay=true;
      for(uint64_t k=0;k<source.offsets[node+1]-source.offsets[node];++k){if(!w.take())return false;
        const auto& a=source.groups[source.sorted[source.offsets[node]+k]];const auto& b=target.groups[target.sorted[target.offsets[wanted]+k]];
        if(a.leaves.id!=b.leaves.id||b.count!=1){okay=false;break;}const auto child=t.edges[t.outgoing[b.begin]].child;uint64_t selected=none;
        for(uint64_t z=0;z<a.count;++z){if(!w.take())return false;const auto edge=g.outgoing[a.begin+z];uint64_t child_row{};
          if(find(g.edges[edge].child,child,child_row,w)){selected=edge;break;}if(w.problem.code!=errc::none)return false;}
        if(selected==none){okay=false;break;}if(!choices.push(selected,w.problem))return false;
      }
      if(!okay){if(!choices.resize(checkpoint,w.problem))return false;continue;}
      if(!rows.push({wanted,checkpoint,choices.size()-checkpoint},w.problem))return false;++count[node];targets[wanted]=1;
    }
  }
  return true;
}
bool membership::witness(uint64_t root,uint64_t wanted,buffer<uint64_t>& edges,memory_budget& memory,work& w) const noexcept {
  buffer<uint64_t> nodes{memory},pending{memory};if(!nodes.push(root,w.problem)||!pending.push(wanted,w.problem))return false;
  while(!nodes.empty()){const auto node=nodes[nodes.size()-1],t=pending[pending.size()-1];nodes.pop();pending.pop();uint64_t row{};
    if(!find(node,t,row,w))return w.problem.code!=errc::none?false:w.invalid(node,"literal coherent witness disappeared");const auto& m=rows[row];
    for(uint64_t k=0;k<m.count;++k){if(!w.take())return false;const auto edge=choices[m.first+k];const auto& p=target.groups[target.sorted[target.offsets[t]+k]];
      if(!edges.push(edge,w.problem)||!nodes.push(source.source->edges[edge].child,w.problem)||!pending.push(target.source->edges[target.source->outgoing[p.begin]].child,w.problem))return false;}
  }
  return true;
}
} // namespace ogi_phylo::native_literal_detail

namespace ogi_phylo {
using namespace native_literal_detail;
native_grammar_literal_preparation::~native_grammar_literal_preparation(){reset();}
void native_grammar_literal_preparation::reset() noexcept {if(state_){state_->~state();memory_->deallocate(state_);}state_=nullptr;memory_=nullptr;}
bool native_grammar_literal_preparation::inspect(native_grammar_literal_preparation_report& report,error& e) const noexcept {
  if(!state_)return fail(e,errc::invalid_graph,0,"literal preparation unavailable");report=state_->value.metrics;e={};return true;
}
bool native_grammar_literal_preparation::initialize(const graph& current,memory_budget& owner,memory_budget& query,
    native_grammar_literal_limits limits,native_grammar_literal_preparation_report& report,error& e,ogi::stop_token stop,uint64_t call) noexcept {
  report={};e={};
  if(state_||!finite(owner.limit())||!finite(query.limit())||&owner==&query||&owner==current.memory||&query==current.memory||
    !finite(limits.max_source_nodes)||!finite(limits.max_source_edges)||!finite(limits.max_literal_nodes)||!finite(limits.max_literal_edges)||
    !finite(limits.max_output_nodes)||!finite(limits.max_output_edges)||!finite(limits.max_plan_nodes)||limits.max_plan_nodes>128||
    !finite(limits.max_plan_edges)||limits.max_plan_edges>1024||!finite(limits.max_work)||(!call&&call!=none))
    return fail(e,errc::invalid_graph,0,"literal initialize needs fresh finite distinct ownership and limits");
  report.attempted=true;const auto began=clock_ns(),oc=owner.tracked_copy_bytes(),qc=query.tracked_copy_bytes();
  void* allocation=owner.allocate(sizeof(state),e);if(!allocation){report.total_ns=clock_ns()-began;report.copy_bytes=copy_delta(owner,oc,query,qc);return false;}
  memory_=&owner;state_=::new(allocation)state{owner};auto& f=state_->value;f.current=&current;f.current_memory=current.memory;
  f.source_nodes=current.nodes.size();f.source_edges=current.edges.size();f.source_root=current.root;f.limits=limits;f.metrics.attempted=true;
  work w{f,e,stop,call};const bool okay=[&]() noexcept {
    if(!input_ready(current,limits.max_source_nodes,limits.max_source_edges,false,query,w)||
      !f.pool.initialize(owner,storage_backend::chain,e)||!f.sets.initialize(owner,f.pool,e)||!initialize_names(f,w)||
      !build_shape(current,current.root,f.actual,query,w))return false;
    if(f.actual.leaves[current.root].count!=f.owners.size())return w.invalid(current.root,"literal Current omits original named observations");
    if(!canonical_unique(current,f.actual,query,w))return false;
    f.metrics.nodes=current.nodes.size();f.metrics.edges=current.edges.size();f.metrics.named_leaves=f.owners.size();f.metrics.prepared=true;return true;
  }();
  f.metrics.total_ns=clock_ns()-began;f.metrics.copy_bytes=copy_delta(owner,oc,query,qc);report=f.metrics;
  if(!okay)reset();return okay;
}
} // namespace ogi_phylo
