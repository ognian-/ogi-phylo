#include <ogi_phylo/dag_fitch_chart_extension.hpp>
#include <ogi_phylo/leaf_set.hpp>
#include <ogi/fallible_sort_u64.hpp>
namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t n) noexcept {return n&&n!=none;}
struct meter {
 dag_fitch_chart_extension_report& report;uint64_t limit;error& problem;ogi::stop_token stop;
 bool take(uint64_t n=1) noexcept {
  if(stop.stop_requested()){report.cancelled=true;report.stop=dag_fitch_chart_extension_stop::cancelled;
   return fail(problem,errc::resource_limit,report.work,"Source extension checking cancelled");}
  if(n>limit-report.work){report.stop=dag_fitch_chart_extension_stop::work_limit;
   return fail(problem,errc::resource_limit,report.work,"Source extension checking WORK exhausted");}
  report.work+=n;return true;
 }
 bool unsupported(uint64_t at,const char* why) noexcept {report.stop=dag_fitch_chart_extension_stop::unsupported;return fail(problem,errc::unsupported,at,why);}
 bool invalid(uint64_t at,const char* why) noexcept {report.stop=dag_fitch_chart_extension_stop::invalid;return fail(problem,errc::invalid_graph,at,why);}
};
struct local {
 memory_budget& memory;
 buffer<uint64_t> leaves,rank,offsets,first,last,group_order,genome_hash,node_order;
 buffer<leaf_set_handle> sets,group_sets;
 explicit local(memory_budget& q) noexcept:memory{q},leaves{q,true},rank{q,true},offsets{q,true},first{q,true},last{q,true},group_order{q,true},
  genome_hash{q,true},node_order{q,true},sets{q,true},group_sets{q,true}{}
};
uint64_t hash_step(uint64_t hash,uint64_t n) noexcept {
 for(unsigned i=0;i<8;++i){hash=(hash^(n&255))*1099511628211ULL;n>>=8;}return hash;
}
bool valid_text(const graph& g,text_ref t) noexcept {return t.offset<=g.strings.size()&&t.size<=g.strings.size()-t.offset;}
text_ref name(const graph& g,uint64_t id) noexcept {const auto& n=g.nodes[id];return n.sample_count?g.samples[n.samples_begin]:n.compat_sample;}
bool text_compare(const graph& a,text_ref x,const graph& b,text_ref y,int& order,meter& w) noexcept {
 if(!valid_text(a,x)||!valid_text(b,y))return w.invalid(0,"Source extension text range is invalid");
 const auto n=x.size<y.size?x.size:y.size;
 for(uint64_t i=0;i<n;++i){if(!w.take())return false;const auto p=a.strings[x.offset+i],q=b.strings[y.offset+i];
  if(p!=q){order=p<q?-1:1;return true;}}
 order=x.size<y.size?-1:x.size>y.size?1:0;return true;
}
struct leaf_order {const graph& g;meter& w;};
bool compare_leaf(void* raw,uint64_t a,uint64_t b,int& order) noexcept {
 auto& c=*static_cast<leaf_order*>(raw);return text_compare(c.g,name(c.g,a),c.g,name(c.g,b),order,c.w);
}
bool genome_compare(const graph& a,uint64_t x,const graph& b,uint64_t y,int& order,meter& w) noexcept {
 auto p=a.genome_storage.begin(a.nodes[x].genome),q=b.genome_storage.begin(b.nodes[y].genome);
 for(;;){if(!w.take(2))return false;genome_entry u{},v{};
  const bool up=a.genome_storage.next(p,u),vp=b.genome_storage.next(q,v);
  if(up!=vp){order=up?1:-1;return true;}if(!up){order=0;return true;}
  if(u.position!=v.position||u.base!=v.base){order=u.position!=v.position?(u.position<v.position?-1:1):(u.base<v.base?-1:1);return true;}
 }
}
bool domain(const graph& g,local& d,meter& w) noexcept {
 const auto& ua=g.nodes[g.root];if(ua.kind!=node_kind::ua||ua.genome.id||ua.genome.count||!ua.outgoing_count)
  return w.unsupported(g.root,"Source extension needs ordinary reference UA");
 for(uint64_t j=0;j<ua.outgoing_count;++j){if(!w.take())return false;if(g.edges[g.outgoing[ua.outgoing_begin+j]].clade)
  return w.unsupported(g.root,"Source extension UA needs one child group");}
 for(uint64_t i=0;i<g.reference_sequence.size;++i){if(!w.take())return false;const auto c=g.strings[g.reference_sequence.offset+i];
  if(c!='A'&&c!='C'&&c!='G'&&c!='T'&&c!='a'&&c!='c'&&c!='g'&&c!='t')return w.unsupported(i,"Source extension requires concrete reference");}
 for(uint64_t i=0;i<g.mutations.size();++i){if(!w.take())return false;const auto& m=g.mutations[i];
  if(m.allele_count!=1||m.alleles_begin>=g.alleles.size()||g.alleles[m.alleles_begin]<0||g.alleles[m.alleles_begin]>3)
   return w.unsupported(i,"Source extension requires singleton concrete records");}
 for(uint64_t i=0;i<g.nodes.size();++i){if(!w.take())return false;const auto& n=g.nodes[i];if(n.kind!=node_kind::leaf)continue;
  if(n.sample_count>1||(!n.sample_count&&!n.compat_sample_present)||
     (n.sample_count&&(n.samples_begin>=g.samples.size()||!valid_text(g,g.samples[n.samples_begin])||!g.samples[n.samples_begin].size))||
     (n.compat_sample_present&&(!valid_text(g,n.compat_sample)||!n.compat_sample.size)))
   return w.unsupported(i,"Source extension requires unique singly named leaves");
  if(n.sample_count&&n.compat_sample_present){int cmp{};if(!text_compare(g,n.compat_sample,g,g.samples[n.samples_begin],cmp,w))return false;
   if(cmp)return w.unsupported(i,"Source extension leaf aliases conflict");}
  if(!d.leaves.push(i,w.problem))return false;d.memory.note_copy(sizeof(uint64_t));
 }
 leaf_order order{g,w};if(!ogi::fallible_sort_u64(d.leaves.data(),d.leaves.size(),compare_leaf,&order))return false;
 if(d.leaves.empty())return w.unsupported(0,"Source extension needs named leaves");
 for(size_t i=1;i<d.leaves.size();++i){int cmp{};if(!text_compare(g,name(g,d.leaves[i-1]),g,name(g,d.leaves[i]),cmp,w))return false;
  if(!cmp)return w.unsupported(i,"Source extension leaf names are not unique");}
 return true;
}
struct group_order {const local& d;meter& w;};
bool compare_group(void* raw,uint64_t a,uint64_t b,int& order) noexcept {
 auto& c=*static_cast<group_order*>(raw);if(!c.w.take())return false;const auto x=c.d.group_sets[size_t(a)].id,y=c.d.group_sets[size_t(b)].id;
 order=x<y?-1:x>y?1:0;return true;
}
bool prepare(const graph& g,local& d,leaf_set_store& sets,memory_budget& query,meter& w) noexcept {
 const auto n=g.nodes.size();if(n==__SIZE_MAX__)return w.invalid(n,"Source extension node extent overflows");
 if(!w.take(n)||!d.rank.resize(n,w.problem)||!d.offsets.resize(n+1,w.problem)||!d.sets.resize(n,w.problem)||
    !d.genome_hash.resize(n,w.problem)||!d.node_order.resize(n,w.problem))return false;
 for(size_t i=0;i<n;++i){d.rank[i]=none;d.node_order[i]=i;query.note_copy(sizeof(uint64_t));}
 for(size_t i=0;i<d.leaves.size();++i){if(!w.take())return false;const auto id=d.leaves[i];d.rank[size_t(id)]=i;query.note_copy(sizeof(uint64_t));
  if(!sets.singleton(i,d.sets[size_t(id)],w.problem))return false;}
 uint64_t max_groups{};
 for(uint64_t id=0;id<n;++id){if(!w.take())return false;d.offsets[size_t(id)]=d.first.size();query.note_copy(sizeof(uint64_t));const auto& node=g.nodes[id];
  for(uint64_t at=0;at<node.outgoing_count;){const auto begin=node.outgoing_begin+at;const auto group=g.edges[g.outgoing[begin]].clade;
   do {if(!w.take())return false;++at;}while(at<node.outgoing_count&&g.edges[g.outgoing[node.outgoing_begin+at]].clade==group);
   if(!d.first.push(begin,w.problem))return false;query.note_copy(sizeof(uint64_t));
   if(!d.last.push(node.outgoing_begin+at,w.problem))return false;query.note_copy(sizeof(uint64_t));
  }
  const auto count=d.first.size()-d.offsets[size_t(id)];if(count>max_groups)max_groups=count;
  uint64_t hash{};
  // Leaves are keyed by the already checked name/observation join. Their
  // absolute genomes need no second hash scan for normal-merge node keys.
  if(node.kind!=node_kind::leaf){auto cursor=g.genome_storage.begin(node.genome);hash=1469598103934665603ULL;
   for(;;){if(!w.take())return false;genome_entry entry{};if(!g.genome_storage.next(cursor,entry))break;
    hash=hash_step(hash,uint64_t(entry.position));hash=hash_step(hash,uint64_t(entry.base));}
  }
  d.genome_hash[size_t(id)]=hash;query.note_copy(sizeof(uint64_t));
 }
 d.offsets[n]=d.first.size();query.note_copy(sizeof(uint64_t));if(!d.group_sets.resize(d.first.size(),w.problem)||!d.group_order.resize(d.first.size(),w.problem))return false;
 leaf_set_workspace workspace{query};if(max_groups>1&&!workspace.reserve(size_t(max_groups),w.problem))return false;
 for(uint64_t at=n;at;--at){if(!w.take())return false;const auto id=g.topological[at-1];const auto first=d.offsets[size_t(id)],last=d.offsets[size_t(id+1)];
  for(auto group=first;group<last;++group){leaf_set_handle expected{};
   for(auto k=d.first[size_t(group)];k<d.last[size_t(group)];++k){if(!w.take())return false;const auto child=d.sets[size_t(g.edges[g.outgoing[k]].child)];
    if(k==d.first[size_t(group)])expected=child;else if(child.id!=expected.id)return w.invalid(id,"Source alternatives have different exact named clades");}
   d.group_sets[size_t(group)]=expected;d.group_order[size_t(group)]=group;query.note_copy(sizeof(leaf_set_handle)+sizeof(uint64_t));
  }
  if(g.nodes[id].kind!=node_kind::leaf){bool overlap{};if(!w.take(last-first)||
    !sets.unite_many(last>first?d.group_sets.data()+first:nullptr,size_t(last-first),workspace,d.sets[size_t(id)],overlap,w.problem))return false;
   if(overlap)return w.invalid(id,"Source child clades overlap in named taxa");}
  group_order order{d,w};if(!ogi::fallible_sort_u64(last>first?d.group_order.data()+first:nullptr,size_t(last-first),compare_group,&order))return false;
 }
 if(d.sets[size_t(g.root)].count!=d.leaves.size())return w.invalid(g.root,"Source root does not cover its named leaves");
 return true;
}
bool key_compare(const graph& a,const local& x,uint64_t u,const graph& b,const local& y,uint64_t v,int& order,meter& w) noexcept {
 if(!w.take())return false;const auto ak=a.nodes[u].kind,bk=b.nodes[v].kind;
 if(ak!=bk){order=unsigned(ak)<unsigned(bk)?-1:1;return true;}
 if(ak==node_kind::leaf){const auto p=x.rank[size_t(u)],q=y.rank[size_t(v)];order=p<q?-1:p>q?1:0;return true;}
 const auto xb=x.offsets[size_t(u)],xe=x.offsets[size_t(u+1)],yb=y.offsets[size_t(v)],ye=y.offsets[size_t(v+1)];
 if(xe-xb!=ye-yb){order=xe-xb<ye-yb?-1:1;return true;}
 for(uint64_t i=0;i<xe-xb;++i){if(!w.take())return false;
  const auto p=x.group_sets[size_t(x.group_order[size_t(xb+i)])].id,q=y.group_sets[size_t(y.group_order[size_t(yb+i)])].id;
  if(p!=q){order=p<q?-1:1;return true;}
 }
 const auto p=x.genome_hash[size_t(u)],q=y.genome_hash[size_t(v)];if(p!=q){order=p<q?-1:1;return true;}
 return genome_compare(a,u,b,v,order,w);
}
struct node_order {const graph& g;const local& d;meter& w;};
bool compare_node(void* raw,uint64_t a,uint64_t b,int& order) noexcept {
 auto& c=*static_cast<node_order*>(raw);return key_compare(c.g,c.d,a,c.g,c.d,b,order,c.w);
}
int tuple_compare(uint64_t a,uint64_t b,uint64_t c,uint64_t x,uint64_t y,uint64_t z) noexcept {
 return a!=x?(a<x?-1:1):b!=y?(b<y?-1:1):c<z?-1:c>z?1:0;
}
struct edge_order {const graph& g;meter& w;};
bool compare_edge(void* raw,uint64_t a,uint64_t b,int& order) noexcept {
 auto& c=*static_cast<edge_order*>(raw);if(!c.w.take())return false;const auto& x=c.g.edges[a];const auto& y=c.g.edges[b];
 order=tuple_compare(x.parent,x.clade,x.child,y.parent,y.clade,y.child);return true;
}
} // namespace
struct dag_fitch_chart_extension::state {
 const graph* old{};const graph* next{};bool ready{};
 buffer<uint64_t> nodes,edges,old_offsets,groups,new_offsets,preimages;
 buffer<uint8_t> changed_nodes,changed_groups;
 explicit state(memory_budget& owner) noexcept:nodes{owner},edges{owner},old_offsets{owner},groups{owner},new_offsets{owner},preimages{owner},
  changed_nodes{owner},changed_groups{owner}{}
};
dag_fitch_chart_extension::~dag_fitch_chart_extension(){if(state_){state_->~state();memory_->deallocate(state_);}}
bool dag_fitch_chart_extension::usable() const noexcept {return state_&&state_->ready;}
bool dag_fitch_chart_extension::is_for(const graph& old,const graph& next) const noexcept {return usable()&&state_->old==&old&&state_->next==&next;}
dag_fitch_chart_extension_view dag_fitch_chart_extension::view() const noexcept {
 if(!usable())return {};const auto& s=*state_;
 return {s.nodes.data(),s.edges.data(),s.old_offsets.data(),s.groups.data(),s.new_offsets.data(),s.preimages.data(),s.changed_nodes.data(),s.changed_groups.data(),
  s.nodes.size(),s.edges.size(),s.groups.size(),s.preimages.size(),s.next->edges.size(),s.changed_groups.size()};
}
bool dag_fitch_chart_extension::initialize(const graph& old,const graph& next,memory_budget& owner,memory_budget& query,
 dag_fitch_chart_extension_limits limits,dag_fitch_chart_extension_report& report,error& problem,ogi::stop_token stop) noexcept {
 return initialize_impl(old,next,owner,query,limits,report,problem,stop,reference_id_policy::exact);
}
bool dag_fitch_chart_extension::initialize_impl(const graph& old,const graph& next,memory_budget& owner,memory_budget& query,
 dag_fitch_chart_extension_limits limits,dag_fitch_chart_extension_report& report,error& problem,ogi::stop_token stop,
 reference_id_policy id_policy) noexcept {
 if(attempted_||!finite(limits.max_nodes)||!finite(limits.max_edges)||!finite(limits.max_work)||!finite(owner.limit())||!finite(query.limit())||
    &owner==&query||&owner==old.memory||&owner==next.memory||&query==old.memory||&query==next.memory)
  return fail(problem,errc::invalid_graph,0,"Source extension needs fresh maps, finite caps and distinct private providers");
 attempted_=true;report=dag_fitch_chart_extension_report{};problem={};report.attempted=true;
 report.old_nodes=old.nodes.size();report.old_edges=old.edges.size();report.new_nodes=next.nodes.size();report.new_edges=next.edges.size();
 const auto began=clock_ns(),oc=owner.tracked_copy_bytes(),qc=query.tracked_copy_bytes();meter w{report,limits.max_work,problem,stop};
 const bool okay=[&]() noexcept {
  if(!w.take(0))return false;
  if(old.nodes.size()>limits.max_nodes||next.nodes.size()>limits.max_nodes||old.edges.size()>limits.max_edges||next.edges.size()>limits.max_edges){
   report.stop=dag_fitch_chart_extension_stop::source_limit;return fail(problem,errc::resource_limit,limits.max_nodes,"Source extension graph cap exhausted");}
  if(!old.finalized||!next.finalized||!old.memory||!next.memory||old.root>=old.nodes.size()||next.root>=next.nodes.size())
   return w.invalid(0,"Source extension needs finalized owned graphs");
  {const auto t=clock_ns();const load_options options{.memory=&query,.max_nodes=limits.max_nodes,.max_edges=limits.max_edges};
   const bool valid=validate_semantics(old,options,problem)&&(&old==&next||validate_semantics(next,options,problem));report.validation_ns=clock_ns()-t;
   if(!valid)return false;
  }
  local a{query},b{query};if(!domain(old,a,w)||!domain(next,b,w))return false;
  int cmp{};
  if(!text_compare(old,old.reference_id,next,next.reference_id,cmp,w))return false;
  if(cmp){
   if(id_policy!=reference_id_policy::merge_projection||next.reference_id.size)
    return w.unsupported(0,"Source extension reference IDs differ");
   report.reference_id_projected=true;
  }
  if(!text_compare(old,old.reference_sequence,next,next.reference_sequence,cmp,w))return false;
  if(cmp||a.leaves.size()!=b.leaves.size())return w.unsupported(0,"Source extension observation universes differ");
  for(size_t i=0;i<a.leaves.size();++i){
   if(!text_compare(old,name(old,a.leaves[i]),next,name(next,b.leaves[i]),cmp,w))return false;
   if(cmp)return w.unsupported(i,"Source extension named leaves differ");
   if(!genome_compare(old,a.leaves[i],next,b.leaves[i],cmp,w))return false;
   if(cmp)return w.unsupported(i,"Source extension original observations differ");
  }
  report.observations_preserved=true;
  storage_pool pool;leaf_set_store sets;
  if(!pool.initialize(query,storage_backend::chain,problem)||!sets.initialize(query,pool,problem)||
     !prepare(old,a,sets,query,w)||!prepare(next,b,sets,query,w))return false;
  report.old_groups=a.first.size();report.new_groups=b.first.size();
  node_order ao{old,a,w},bo{next,b,w};
  if(!ogi::fallible_sort_u64(a.node_order.data(),a.node_order.size(),compare_node,&ao)||
     !ogi::fallible_sort_u64(b.node_order.data(),b.node_order.size(),compare_node,&bo))return false;
  for(size_t i=1;i<b.node_order.size();++i){
   if(!key_compare(next,b,b.node_order[i-1],next,b,b.node_order[i],cmp,w))return false;
   if(!cmp)return w.unsupported(b.node_order[i],"Source extension NEW canonical node key is ambiguous");
  }
  void* allocation=owner.allocate(sizeof(state),problem);if(!allocation)return false;
  memory_=&owner;state_=::new(allocation) state{owner};auto& s=*state_;
  if(!s.nodes.resize(old.nodes.size(),problem)||!s.edges.resize(old.edges.size(),problem)||!s.old_offsets.resize(old.nodes.size()+1,problem)||
     !s.groups.resize(a.first.size(),problem)||!s.new_offsets.resize(next.nodes.size()+1,problem)||!s.preimages.resize(next.nodes.size(),problem)||
     !s.changed_nodes.resize(next.nodes.size(),problem)||!s.changed_groups.resize(b.first.size(),problem))return false;
  for(size_t i=0;i<a.offsets.size();++i){if(!w.take())return false;s.old_offsets[i]=a.offsets[i];owner.note_copy(sizeof(uint64_t));}
  for(size_t i=0;i<b.offsets.size();++i){if(!w.take())return false;s.new_offsets[i]=b.offsets[i];owner.note_copy(sizeof(uint64_t));}
  size_t cursor{};
  for(const auto id:a.node_order){
   while(cursor<b.node_order.size()){
    if(!key_compare(old,a,id,next,b,b.node_order[cursor],cmp,w))return false;
    if(cmp<=0)break;++cursor;
   }
   if(cursor==b.node_order.size()||cmp<0)return w.unsupported(id,"Source extension lost an old node key");
   const auto target=b.node_order[cursor];s.nodes[size_t(id)]=target;owner.note_copy(sizeof(uint64_t));++report.mapped_nodes;
   if(s.preimages[size_t(target)]++)++report.folded_nodes;
   const auto first=a.offsets[size_t(id)],last=a.offsets[size_t(id+1)],begin=b.offsets[size_t(target)];
   for(uint64_t j=0;j<last-first;++j){if(!w.take())return false;
    const auto group=a.group_order[size_t(first+j)],mapped=b.group_order[size_t(begin+j)];
    s.groups[size_t(group)]=mapped;owner.note_copy(sizeof(uint64_t));++report.mapped_groups;
   }
  }
  if(s.nodes[size_t(old.root)]!=next.root)return w.unsupported(old.root,"Source extension does not preserve the UA root");
  buffer<uint64_t> ordered_edges{query,true};buffer<uint8_t> seen{query,true};
  if(!ordered_edges.resize(next.edges.size(),problem)||!seen.resize(next.edges.size(),problem))return false;
  for(size_t i=0;i<ordered_edges.size();++i){if(!w.take())return false;ordered_edges[i]=i;query.note_copy(sizeof(uint64_t));}
  edge_order eo{next,w};if(!ogi::fallible_sort_u64(ordered_edges.data(),ordered_edges.size(),compare_edge,&eo))return false;
  for(uint64_t id=0;id<old.edges.size();++id){if(!w.take())return false;const auto& edge=old.edges[id];
   auto lo=a.offsets[size_t(edge.parent)],hi=a.offsets[size_t(edge.parent+1)];
   while(lo<hi){if(!w.take())return false;const auto mid=lo+(hi-lo)/2,clade=old.edges[old.outgoing[a.first[size_t(mid)]]].clade;
    if(clade<edge.clade)lo=mid+1;else hi=mid;}
   if(lo==a.offsets[size_t(edge.parent+1)]||old.edges[old.outgoing[a.first[size_t(lo)]]].clade!=edge.clade)
    return w.invalid(id,"old Source edge has no child group");
   const auto group=s.groups[size_t(lo)],parent=s.nodes[size_t(edge.parent)],child=s.nodes[size_t(edge.child)];
   const auto clade=next.edges[next.outgoing[b.first[size_t(group)]]].clade;
   lo=0;hi=ordered_edges.size();
   while(lo<hi){if(!w.take())return false;const auto mid=lo+(hi-lo)/2;const auto& candidate=next.edges[ordered_edges[size_t(mid)]];
    if(tuple_compare(candidate.parent,candidate.clade,candidate.child,parent,clade,child)<0)lo=mid+1;else hi=mid;}
   if(lo==ordered_edges.size())return w.unsupported(id,"Source extension lost an old production");
   const auto target=ordered_edges[size_t(lo)];const auto& candidate=next.edges[target];
   if(tuple_compare(candidate.parent,candidate.clade,candidate.child,parent,clade,child))return w.unsupported(id,"Source extension lost an old production");
   s.edges[size_t(id)]=target;seen[size_t(target)]=1;owner.note_copy(sizeof(uint64_t));++report.mapped_edges;
  }
  for(uint64_t id=0;id<next.nodes.size();++id){if(!w.take())return false;const bool folded_or_new=s.preimages[size_t(id)]!=1;bool changed=folded_or_new;
   for(auto group=b.offsets[size_t(id)];group<b.offsets[size_t(id+1)];++group){bool more=folded_or_new;
    for(auto at=b.first[size_t(group)];at<b.last[size_t(group)];++at){if(!w.take())return false;if(!seen[size_t(next.outgoing[at])])more=true;}
    if(more){s.changed_groups[size_t(group)]=1;++report.changed_groups;changed=true;}
   }
   if(changed){s.changed_nodes[size_t(id)]=1;++report.changed_nodes;}
  }
  if(!w.take(0))return false;
  report.many_to_one=report.folded_nodes!=0;report.cross_products_possible=report.many_to_one;
  report.productions_preserved=true;s.old=&old;s.next=&next;s.ready=true;report.completed=true;return true;
 }();
 if(!okay&&report.stop==dag_fitch_chart_extension_stop::none)
  report.stop=problem.code==errc::resource_limit?dag_fitch_chart_extension_stop::memory_limit:
   problem.code==errc::unsupported?dag_fitch_chart_extension_stop::unsupported:dag_fitch_chart_extension_stop::invalid;
 report.owner_current_bytes=owner.current();report.owner_peak_bytes=owner.peak();report.query_peak_bytes=query.peak();
 const auto oa=owner.tracked_copy_bytes(),qa=query.tracked_copy_bytes();
 if(oc==none||qc==none||oa==none||qa==none||oa<oc||qa<qc||!checked_add(oa-oc,qa-qc,report.copy_bytes))report.copy_bytes=none;
 report.total_ns=clock_ns()-began;if(okay)problem={};return okay;
}
} // namespace ogi_phylo
