#include <ogi_phylo/native_grammar_patch.hpp>
#include <ogi_phylo/leaf_set.hpp>
#include <ogi/fallible_sort_u64.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t value) noexcept {return value&&value!=none;}
bool empty(const graph& g) noexcept {
 return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.mutations.size()&&!g.alleles.size()&&
  !g.strings.size()&&!g.samples.size()&&!g.annotations.size()&&!g.outgoing.size()&&!g.incoming.size()&&!g.topological.size();
}
bool configuration(const graph& source,const graph& output,const load_options& options,memory_budget& query,
 uint64_t sn,uint64_t se,uint64_t on,uint64_t oe,uint64_t work) noexcept {
 return finite(sn)&&finite(se)&&finite(on)&&finite(oe)&&finite(work)&&finite(query.limit())&&options.memory&&
  finite(options.memory->limit())&&finite(options.max_nodes)&&finite(options.max_edges)&&options.workers&&options.workers<=256&&
  !options.root_boundary.storage&&!options.root_boundary.genome.id&&!options.root_boundary.genome.count&&
  &source!=&output&&source.memory!=options.memory&&&query!=source.memory&&&query!=options.memory&&empty(output);
}
struct meter {
 uint64_t& work;uint64_t limit;native_grammar_patch_stop& reason;bool& cancelled;error& problem;ogi::stop_token stop;
 bool take(uint64_t amount=1) noexcept {
  if(stop.stop_requested()){cancelled=true;reason=native_grammar_patch_stop::cancelled;return fail(problem,errc::resource_limit,work,"native grammar operation cancelled");}
  if(amount>limit-work){reason=native_grammar_patch_stop::work_limit;return fail(problem,errc::resource_limit,work,"native grammar WORK exhausted");}
  work+=amount;return true;
 }
 bool invalid(uint64_t at,const char* why) noexcept {reason=native_grammar_patch_stop::invalid;return fail(problem,errc::invalid_graph,at,why);}
 bool unsupported(uint64_t at,const char* why) noexcept {reason=native_grammar_patch_stop::unsupported;return fail(problem,errc::unsupported,at,why);}
 bool output_limit(uint64_t at) noexcept {reason=native_grammar_patch_stop::output_limit;return fail(problem,errc::resource_limit,at,"native grammar output cap exhausted");}
 bool add(uint64_t& value,uint64_t amount) noexcept {
  uint64_t next{};if(!checked_add(value,amount,next))return invalid(value,"native grammar extent overflow");value=next;return true;
 }
};
bool text_valid(const graph& g,text_ref text) noexcept {return text.offset<=g.strings.size()&&text.size<=g.strings.size()-text.offset;}
text_ref leaf_name(const graph& g,uint64_t id) noexcept {
 const auto& n=g.nodes[id];return n.sample_count?g.samples[n.samples_begin]:n.compat_sample;
}
bool text_compare(const graph& a,text_ref x,const graph& b,text_ref y,int& order,meter& w) noexcept {
 if(!text_valid(a,x)||!text_valid(b,y))return w.invalid(0,"native grammar text range invalid");
 const auto length=x.size<y.size?x.size:y.size;
 for(uint64_t i=0;i<length;++i){if(!w.take())return false;const auto p=a.strings[x.offset+i],q=b.strings[y.offset+i];
  if(p!=q){order=p<q?-1:1;return true;}}
 order=x.size<y.size?-1:x.size>y.size?1:0;return true;
}
int base(uint8_t c) noexcept {switch(c){case 'A':case 'a':return 0;case 'C':case 'c':return 1;case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;}}
bool genome_compare(const graph& a,uint64_t x,const graph& b,uint64_t y,int& order,meter& w) noexcept {
 auto p=a.genome_storage.begin(a.nodes[x].genome),q=b.genome_storage.begin(b.nodes[y].genome);
 for(;;){if(!w.take(2))return false;genome_entry u{},v{};const bool up=a.genome_storage.next(p,u),vp=b.genome_storage.next(q,v);
  if(up!=vp){order=up?1:-1;return true;}if(!up){order=0;return true;}
  if(u.position!=v.position||u.base!=v.base){order=u.position!=v.position?(u.position<v.position?-1:1):(u.base<v.base?-1:1);return true;}
 }
}
bool source_ready(const graph& g,memory_budget& query,uint64_t max_nodes,uint64_t max_edges,uint64_t& validation_ns,meter& w) noexcept {
 if(!w.take(0))return false;
 if(g.nodes.size()>max_nodes||g.edges.size()>max_edges){w.reason=native_grammar_patch_stop::source_limit;return fail(w.problem,errc::resource_limit,g.nodes.size(),"native grammar Source cap exhausted");}
 if(!g.finalized||!g.memory||!g.nodes.size()||g.nodes.size()>=__SIZE_MAX__||g.edges.size()>__SIZE_MAX__||g.root>=g.nodes.size())
  return w.invalid(0,"native grammar needs a finalized bounded Source");
 const auto began=clock_ns();const load_options options{.memory=&query,.max_nodes=max_nodes,.max_edges=max_edges};
 const bool valid=validate_semantics(g,options,w.problem);validation_ns=clock_ns()-began;if(!valid||!w.take(0))return false;
 const auto& ua=g.nodes[g.root];
 if(ua.kind!=node_kind::ua||ua.genome.id||ua.genome.count||!ua.outgoing_count)return w.unsupported(g.root,"native grammar needs ordinary reference UA");
 for(uint64_t k=0;k<ua.outgoing_count;++k){if(!w.take())return false;if(g.edges[g.outgoing[ua.outgoing_begin+k]].clade)
  return w.unsupported(g.root,"native grammar UA must have one clade");}
 if(!text_valid(g,g.reference_id)||!text_valid(g,g.reference_sequence))return w.invalid(0,"native grammar reference range invalid");
 for(uint64_t i=0;i<g.reference_sequence.size;++i){if(!w.take())return false;if(base(g.strings[g.reference_sequence.offset+i])<0)
  return w.unsupported(i,"native grammar requires concrete reference");}
 for(uint64_t i=0;i<g.mutations.size();++i){if(!w.take())return false;const auto& m=g.mutations[i];
  if(m.allele_count!=1||m.alleles_begin>=g.alleles.size()||g.alleles[m.alleles_begin]<0||g.alleles[m.alleles_begin]>3)
   return w.unsupported(i,"native grammar requires concrete singleton records");}
 return true;
}
struct leaf_order {const graph& g;meter& w;};
bool compare_leaf(void* context,uint64_t a,uint64_t b,int& order) noexcept {
 auto& c=*static_cast<leaf_order*>(context);return text_compare(c.g,leaf_name(c.g,a),c.g,leaf_name(c.g,b),order,c.w);
}
bool named_leaves(const graph& g,buffer<uint64_t>& leaves,meter& w) noexcept {
 for(uint64_t id=0;id<g.nodes.size();++id){if(!w.take())return false;const auto& n=g.nodes[id];if(n.kind!=node_kind::leaf)continue;
  if(n.sample_count>1||(!n.sample_count&&!n.compat_sample_present))return w.unsupported(id,"native grammar requires singly named leaves");
  if((n.sample_count&&(!text_valid(g,g.samples[n.samples_begin])||!g.samples[n.samples_begin].size))||
     (n.compat_sample_present&&(!text_valid(g,n.compat_sample)||!n.compat_sample.size)))return w.unsupported(id,"native grammar leaf name is empty or invalid");
  if(n.sample_count&&n.compat_sample_present){int order{};if(!text_compare(g,g.samples[n.samples_begin],g,n.compat_sample,order,w))return false;
   if(order)return w.unsupported(id,"native grammar leaf name aliases disagree");}
  if(!leaves.push(id,w.problem))return false;
 }
 leaf_order order{g,w};if(!ogi::fallible_sort_u64(leaves.data(),leaves.size(),compare_leaf,&order))return false;
 if(leaves.empty())return w.unsupported(0,"native grammar requires named leaves");
 for(size_t k=1;k<leaves.size();++k){int comparison{};if(!text_compare(g,leaf_name(g,leaves[k-1]),g,leaf_name(g,leaves[k]),comparison,w))return false;
  if(!comparison)return w.unsupported(leaves[k],"native grammar requires unique leaf names");}
 return true;
}
struct shape {
 buffer<uint64_t> leaves,offsets,first,last,group_order,node_order,genome_hash;
 buffer<leaf_set_handle> nodes,groups;
 explicit shape(memory_budget& q) noexcept:leaves{q,true},offsets{q,true},first{q,true},last{q,true},group_order{q,true},
  node_order{q,true},genome_hash{q,true},nodes{q,true},groups{q,true}{}
};
struct set_usage {
 uint64_t& visits;uint64_t& ns;
 template<class Call> bool invoke(leaf_set_store& sets,Call call,meter& w) noexcept {
  const auto before=sets.metrics();const auto began=clock_ns();const bool okay=call();const auto after=sets.metrics();
  if(after.union_node_visits<before.union_node_visits||after.multiway_node_visits<before.multiway_node_visits)
   return w.invalid(w.work,"native grammar set diagnostic counter overflow");
  uint64_t delta{};if(!checked_add(after.union_node_visits-before.union_node_visits,after.multiway_node_visits-before.multiway_node_visits,delta))
   return w.invalid(w.work,"native grammar set diagnostic extent overflow");
  if(!w.add(visits,delta)||!w.add(ns,clock_ns()-began))return false;
  return okay;
 }
};
uint64_t hash_step(uint64_t h,uint64_t n) noexcept {for(unsigned i=0;i<8;++i){h=(h^(n&255))*1099511628211ULL;n>>=8;}return h;}
struct group_order {const shape& d;meter& w;};
bool compare_group(void* context,uint64_t a,uint64_t b,int& order) noexcept {
 auto& c=*static_cast<group_order*>(context);if(!c.w.take())return false;const auto x=c.d.groups[size_t(a)].id,y=c.d.groups[size_t(b)].id;
 order=x<y?-1:x>y?1:0;return true;
}
bool prepare_shape(const graph& g,shape& d,leaf_set_store& sets,set_usage& usage,memory_budget& query,meter& w) noexcept {
 if(!named_leaves(g,d.leaves,w))return false;const auto n=size_t(g.nodes.size());
 if(!w.take(n)||!d.offsets.resize(n+1,w.problem)||!d.nodes.resize(n,w.problem)||!d.node_order.resize(n,w.problem)||!d.genome_hash.resize(n,w.problem))return false;
 for(size_t i=0;i<d.leaves.size();++i){if(!w.take()||!sets.singleton(i,d.nodes[size_t(d.leaves[i])],w.problem))return false;}
 uint64_t max_groups{};
 for(uint64_t id=0;id<n;++id){if(!w.take())return false;d.offsets[size_t(id)]=d.first.size();d.node_order[size_t(id)]=id;const auto& node=g.nodes[id];
  for(uint64_t at=0;at<node.outgoing_count;){const auto begin=node.outgoing_begin+at,clade=g.edges[g.outgoing[begin]].clade;
   do{if(!w.take())return false;++at;}while(at<node.outgoing_count&&g.edges[g.outgoing[node.outgoing_begin+at]].clade==clade);
   if(!d.first.push(begin,w.problem)||!d.last.push(node.outgoing_begin+at,w.problem))return false;
  }
  const auto count=d.first.size()-d.offsets[size_t(id)];if(count>max_groups)max_groups=count;
  auto cursor=g.genome_storage.begin(node.genome);uint64_t hash=1469598103934665603ULL;
  for(;;){if(!w.take())return false;genome_entry entry{};if(!g.genome_storage.next(cursor,entry))break;
   hash=hash_step(hash,uint64_t(entry.position));hash=hash_step(hash,uint64_t(entry.base));}
  d.genome_hash[size_t(id)]=hash;
 }
 d.offsets[n]=d.first.size();if(!d.groups.resize(d.first.size(),w.problem)||!d.group_order.resize(d.first.size(),w.problem))return false;
 leaf_set_workspace workspace{query};if(max_groups>1&&!workspace.reserve(size_t(max_groups),w.problem))return false;
 for(size_t at=n;at;--at){if(!w.take())return false;const auto id=g.topological[at-1],first=d.offsets[size_t(id)],last=d.offsets[size_t(id+1)];
  for(auto group=first;group<last;++group){leaf_set_handle expected{};
   for(auto k=d.first[size_t(group)];k<d.last[size_t(group)];++k){if(!w.take())return false;const auto child=d.nodes[size_t(g.edges[g.outgoing[k]].child)];
    if(k==d.first[size_t(group)])expected=child;else if(expected.id!=child.id)return w.invalid(id,"native grammar alternatives disagree on named clade");}
   d.groups[size_t(group)]=expected;d.group_order[size_t(group)]=group;
  }
  if(g.nodes[id].kind!=node_kind::leaf){bool overlap{};if(!w.take(last-first)||
    !usage.invoke(sets,[&]() noexcept {return sets.unite_many(last>first?d.groups.data()+first:nullptr,size_t(last-first),workspace,d.nodes[size_t(id)],overlap,w.problem);},w))return false;
   if(overlap)return w.invalid(id,"native grammar child families overlap");}
  group_order order{d,w};if(!ogi::fallible_sort_u64(last>first?d.group_order.data()+first:nullptr,size_t(last-first),compare_group,&order))return false;
 }
 return d.nodes[size_t(g.root)].count==d.leaves.size()||w.invalid(g.root,"native grammar root omits named leaves");
}
struct key_order {const graph& g;const shape& d;meter& w;};
bool compare_key(void* context,uint64_t a,uint64_t b,int& order) noexcept {
 auto& c=*static_cast<key_order*>(context);if(!c.w.take())return false;const auto ak=c.g.nodes[a].kind,bk=c.g.nodes[b].kind;
 if(ak!=bk){order=unsigned(ak)<unsigned(bk)?-1:1;return true;}
 if(ak==node_kind::leaf)return text_compare(c.g,leaf_name(c.g,a),c.g,leaf_name(c.g,b),order,c.w);
 const auto ab=c.d.offsets[size_t(a)],ae=c.d.offsets[size_t(a+1)],bb=c.d.offsets[size_t(b)],be=c.d.offsets[size_t(b+1)];
 if(ae-ab!=be-bb){order=ae-ab<be-bb?-1:1;return true;}
 for(uint64_t k=0;k<ae-ab;++k){if(!c.w.take())return false;const auto x=c.d.groups[size_t(c.d.group_order[size_t(ab+k)])].id,y=c.d.groups[size_t(c.d.group_order[size_t(bb+k)])].id;
  if(x!=y){order=x<y?-1:1;return true;}}
 const auto x=c.d.genome_hash[size_t(a)],y=c.d.genome_hash[size_t(b)];if(x!=y){order=x<y?-1:1;return true;}
 return genome_compare(c.g,a,c.g,b,order,c.w);
}
bool unique_keys(const graph& g,shape& d,meter& w) noexcept {
 key_order order{g,d,w};if(!ogi::fallible_sort_u64(d.node_order.data(),d.node_order.size(),compare_key,&order))return false;
 for(size_t k=1;k<d.node_order.size();++k){int comparison{};if(!compare_key(&order,d.node_order[k-1],d.node_order[k],comparison))return false;
  if(!comparison)return w.unsupported(d.node_order[k],"native grammar Source has ambiguous canonical keys");}
 return true;
}
bool find_key(const graph& g,const shape& d,uint64_t genome,leaf_set_handle a,leaf_set_handle b,uint64_t& found,meter& w) noexcept {
 found=none;const auto lo=a.id<b.id?a.id:b.id,hi=a.id<b.id?b.id:a.id;
 for(uint64_t id=0;id<g.nodes.size();++id){if(!w.take())return false;if(g.nodes[id].kind!=node_kind::inner)continue;
  const auto first=d.offsets[size_t(id)],last=d.offsets[size_t(id+1)];if(last-first!=2)continue;
  if(d.groups[size_t(d.group_order[size_t(first)])].id!=lo||d.groups[size_t(d.group_order[size_t(first+1)])].id!=hi)continue;
  if(d.genome_hash[size_t(id)]!=d.genome_hash[size_t(genome)])continue;int order{};if(!genome_compare(g,id,g,genome,order,w))return false;
  if(!order){if(found!=none)return w.unsupported(id,"native grammar proposed key is ambiguous");found=id;}
 }
 return true;
}
struct family {bool singleton{};uint64_t value{};leaf_set_handle leaves{};};
uint64_t family_size(const family& f,const shape& d) noexcept {return f.singleton?1:d.last[size_t(f.value)]-d.first[size_t(f.value)];}
uint64_t family_edge(const family& f,const graph& g,const shape& d,uint64_t at) noexcept {return f.singleton?none:g.outgoing[d.first[size_t(f.value)]+at];}
uint64_t family_child(const family& f,const graph& g,const shape& d,uint64_t at) noexcept {return f.singleton?f.value:g.edges[family_edge(f,g,d,at)].child;}
bool sufficient(const graph& g,const shape& d,uint64_t candidate,const family& f,meter& w) noexcept {
 uint64_t group=none;
 for(auto k=d.offsets[size_t(candidate)];k<d.offsets[size_t(candidate+1)];++k){if(!w.take())return false;if(d.groups[size_t(k)].id==f.leaves.id){group=k;break;}}
 if(group==none)return w.unsupported(candidate,"native grammar canonical collision has no required family");
 for(uint64_t k=0;k<family_size(f,d);++k){if(!w.take())return false;const auto child=family_child(f,g,d,k);bool present{};
  for(auto at=d.first[size_t(group)];at<d.last[size_t(group)];++at){if(!w.take())return false;if(g.edges[g.outgoing[at]].child==child){present=true;break;}}
  if(!present)return w.unsupported(candidate,"native grammar canonical collision lacks a whole-family alternative");
 }
 return true;
}
struct added_edge {uint64_t parent{},child{},clade{},parent_state{},child_state{},provenance{},mutation_begin{},mutation_count{};};
struct transition {int32_t position{},parent{},reference{},child{};};
bool append_family(const graph& g,const shape& d,const family& f,uint64_t parent,uint64_t parent_state,uint64_t clade,
 uint64_t singleton_state,uint64_t provenance,buffer<added_edge>& edges,uint64_t edge_capacity,meter& w) noexcept {
 for(uint64_t k=0;k<family_size(f,d);++k){if(!w.take())return false;if(edges.size()>=edge_capacity)return w.output_limit(g.edges.size()+edges.size()+1);
  const auto child=family_child(f,g,d,k),old=family_edge(f,g,d,k);
  if(!edges.push({parent,child,clade,parent_state,f.singleton?singleton_state:child,old==none?provenance:old,0,0},w.problem))return false;
 }
 return true;
}
bool reaches(const graph& g,uint64_t root,uint64_t target,memory_budget& query,bool& found,meter& w) noexcept {
 buffer<uint8_t> marked{query,true};buffer<uint64_t> queue{query,true};if(!w.take(g.nodes.size())||!marked.resize(size_t(g.nodes.size()),w.problem)||!queue.push(root,w.problem))return false;
 marked[size_t(root)]=1;found=false;
 for(size_t head=0;head<queue.size();++head){if(!w.take())return false;const auto id=queue[head];if(id==target){found=true;return true;}const auto& node=g.nodes[id];
  for(uint64_t k=0;k<node.outgoing_count;++k){if(!w.take())return false;const auto child=g.edges[g.outgoing[node.outgoing_begin+k]].child;
   if(!marked[size_t(child)]){marked[size_t(child)]=1;if(!queue.push(child,w.problem))return false;}}
 }
 return true;
}
bool stage_transitions(const graph& g,buffer<added_edge>& edges,buffer<transition>& values,meter& w) noexcept {
 for(auto& edge:edges){if(!w.take())return false;edge.mutation_begin=values.size();genome_difference_cursor cursor{};
  if(!g.genome_storage.begin_difference(g.nodes[edge.parent_state].genome,g.nodes[edge.child_state].genome,cursor,w.problem))return false;
  for(;;){if(!w.take())return false;genome_difference difference{};if(!g.genome_storage.next_difference(cursor,difference))break;
   if(difference.position<=0||uint64_t(difference.position)>g.reference_sequence.size)return w.invalid(edge.child_state,"native grammar genome coordinate invalid");
   const auto ref=base(g.strings[g.reference_sequence.offset+uint64_t(difference.position-1)]);
   const auto left=difference.left_present?difference.left_base:ref,right=difference.right_present?difference.right_base:ref;
   if(ref<0||left<0||left>3||right<0||right>3)return w.unsupported(edge.child_state,"native grammar transition is not concrete");
   if(left!=right&&!values.push({difference.position,left,ref,right},w.problem))return false;
  }
  edge.mutation_count=values.size()-edge.mutation_begin;
 }
 return true;
}
struct copier {
 meter& w;memory_budget& memory;uint64_t& bytes;
 bool copied(uint64_t amount) noexcept {if(!w.add(bytes,amount))return false;memory.note_copy(amount);return true;}
 template<class T> bool prefix(const table<T>& source,table<T>& output) noexcept {
  if(source.size()>output.size())return w.invalid(0,"native grammar copy shape differs");
  for(uint64_t i=0;i<source.size();++i){if(!w.take())return false;output[i]=source[i];if(!copied(sizeof(T)))return false;}
  return true;
 }
 bool payload(const graph& source,graph& output) noexcept {
  if(!prefix(source.mutations,output.mutations)||!prefix(source.alleles,output.alleles)||!prefix(source.strings,output.strings)||
    !prefix(source.samples,output.samples)||!prefix(source.annotations,output.annotations))return false;
  output.reference_id=source.reference_id;output.reference_sequence=source.reference_sequence;output.newick=source.newick;output.format=source.format;return true;
 }
};
bool verify_genome(const graph& source,uint64_t old,const graph& output,uint64_t fresh,meter& w) noexcept {
 int order{};return genome_compare(source,old,output,fresh,order,w)&&(order==0||w.invalid(old,"native grammar emission changed an absolute genome"));
}
template<class Table> bool fresh_ids(const Table& records,uint64_t count,int64_t& first,meter& w) noexcept {
 int64_t maximum=-1;
 for(uint64_t id=0;id<records.size();++id){if(!w.take())return false;if(records[id].source_id>maximum)maximum=records[id].source_id;}
 const uint64_t available=maximum<0?(uint64_t{1}<<63):uint64_t(INT64_MAX-maximum);
 if(count>available)return w.unsupported(count,"native grammar physical source IDs exhausted");
 first=count?maximum+1:0;return true;
}
template<class Report> void finish_report(Report& report,memory_budget& query,const load_options& options,
 uint64_t began,uint64_t old_query_copies,uint64_t old_output_copies,bool okay,error& problem) noexcept {
 report.query_exit_bytes=query.current();report.query_peak_bytes=query.peak();report.output_current_bytes=options.memory->current();report.output_peak_bytes=options.memory->peak();report.total_ns=clock_ns()-began;
 const auto qc=query.tracked_copy_bytes(),oc=options.memory->tracked_copy_bytes();uint64_t copies{};
 report.copy_bytes=qc==none||oc==none||qc<old_query_copies||oc<old_output_copies||
  !checked_add(qc-old_query_copies,oc-old_output_copies,copies)?none:copies;
 if(!okay&&report.stop==native_grammar_patch_stop::none)report.stop=problem.code==errc::resource_limit?native_grammar_patch_stop::memory_limit:
  problem.code==errc::unsupported?native_grammar_patch_stop::unsupported:native_grammar_patch_stop::invalid;
 if(!okay)report.completed=false;
}
} // namespace

bool patch_native_grammar(const graph& source,native_grammar_patch_request request,graph& output,const load_options& options,
 memory_budget& query,native_grammar_patch_limits limits,native_grammar_patch_report& report,error& problem,ogi::stop_token stop) noexcept {
 if(!configuration(source,output,options,query,limits.max_source_nodes,limits.max_source_edges,limits.max_output_nodes,limits.max_output_edges,limits.max_work)||
   (request.reassociation!=native_grammar_reassociation::a_with_c&&request.reassociation!=native_grammar_reassociation::b_with_c))
  return fail(problem,errc::invalid_graph,0,"native grammar patch needs finite caps, valid reassociation and fresh distinct ownership");
 report={};problem={};report.attempted=true;report.old_nodes=source.nodes.size();report.old_edges=source.edges.size();report.parent=request.parent;report.clade=request.clade;report.old_root=request.root;
 report.query_entry_bytes=query.current();const auto began=clock_ns(),qc=query.tracked_copy_bytes(),oc=options.memory->tracked_copy_bytes();meter w{report.work,limits.max_work,report.stop,report.cancelled,problem,stop};
 const bool okay=[&]() noexcept {
  if(!source_ready(source,query,limits.max_source_nodes,limits.max_source_edges,report.source_validation_ns,w))return false;
  if(request.parent>=source.nodes.size()||request.root>=source.nodes.size()||request.nested_edge>=source.edges.size()||
    request.parent==source.root||source.nodes[request.parent].kind!=node_kind::inner||source.nodes[request.root].kind!=node_kind::inner)
   return w.unsupported(request.parent,"native grammar patch needs a proper actual parent/inner-root port");
  uint64_t attachment=none;const auto& parent=source.nodes[request.parent];
  for(uint64_t k=0;k<parent.outgoing_count;++k){if(!w.take())return false;const auto id=source.outgoing[parent.outgoing_begin+k];const auto& edge=source.edges[id];
   if(edge.clade==request.clade&&edge.child==request.root)attachment=id;}
  const auto& nested=source.edges[request.nested_edge];
  if(attachment==none||nested.parent!=request.root||source.nodes[nested.child].kind!=node_kind::inner)
   return w.unsupported(request.nested_edge,"native grammar patch coordinates are not actual productions");
  const auto old_inner=nested.child;report.old_inner=old_inner;
  storage_pool pool;leaf_set_store sets;shape d{query};set_usage usage{report.set_node_visits,report.set_ns};
  if(!pool.initialize(query,storage_backend::chain,problem)||!sets.initialize(query,pool,problem)||!prepare_shape(source,d,sets,usage,query,w)||!unique_keys(source,d,w))return false;
  if(d.nodes[size_t(request.root)].count>=d.nodes[size_t(source.root)].count)
   return w.unsupported(request.root,"native grammar patch requires a strict proper region excluding some Source taxa");
  const auto rb=d.offsets[size_t(request.root)],re=d.offsets[size_t(request.root+1)],ub=d.offsets[size_t(old_inner)],ue=d.offsets[size_t(old_inner+1)];
  if(re-rb!=2||ue-ub!=2)return w.unsupported(request.root,"native grammar patch requires two groups at root and nested inner");
  const auto nested_group=source.edges[source.outgoing[d.first[size_t(rb)]]].clade==nested.clade?rb:rb+1;
  if(source.edges[source.outgoing[d.first[size_t(nested_group)]]].clade!=nested.clade)return w.invalid(request.nested_edge,"native grammar nested group is absent");
  const auto cg=nested_group==rb?rb+1:rb,joined_group=request.reassociation==native_grammar_reassociation::a_with_c?ub:ub+1;
  const auto remaining_group=joined_group==ub?ub+1:ub;
  const family a{false,joined_group,d.groups[size_t(joined_group)]},c{false,cg,d.groups[size_t(cg)]},b{false,remaining_group,d.groups[size_t(remaining_group)]};
  leaf_set_handle joined{};bool overlap{};if(!w.take(2)||!usage.invoke(sets,[&]() noexcept {return sets.unite(a.leaves,c.leaves,joined,overlap,problem);},w))return false;
  if(overlap||!a.leaves.count||!b.leaves.count||!c.leaves.count)return w.invalid(request.root,"native grammar three blocks are not disjoint nonempty families");
  uint64_t inner{},root{};
  if(!find_key(source,d,old_inner,a.leaves,c.leaves,inner,w))return false;report.reused_inner=inner!=none;
  if(inner!=none&&(!sufficient(source,d,inner,a,w)||!sufficient(source,d,inner,c,w)))return false;
  const auto old_nodes=source.nodes.size(),old_edges=source.edges.size();uint64_t output_nodes=old_nodes;
  if(inner==none){inner=output_nodes;if(!w.add(output_nodes,1))return false;}
  const family joined_family{true,inner,joined};
  if(!find_key(source,d,request.root,joined,b.leaves,root,w))return false;report.reused_root=root!=none;
  if(root!=none&&(!sufficient(source,d,root,joined_family,w)||!sufficient(source,d,root,b,w)))return false;
  if(root==none){root=output_nodes;if(!w.add(output_nodes,1))return false;}
  report.inner=inner;report.root=root;
  if(output_nodes>limits.max_output_nodes||output_nodes>options.max_nodes||old_edges>limits.max_output_edges||old_edges>options.max_edges)return w.output_limit(output_nodes);
  const auto edge_bound=limits.max_output_edges<options.max_edges?limits.max_output_edges:options.max_edges;
  buffer<added_edge> added{query,true};buffer<transition> transitions{query,true};
  if(!report.reused_inner&&(!append_family(source,d,a,inner,old_inner,0,0,request.nested_edge,added,edge_bound-old_edges,w)||
     !append_family(source,d,c,inner,old_inner,1,0,request.nested_edge,added,edge_bound-old_edges,w)))return false;
  if(!report.reused_root&&(!append_family(source,d,joined_family,root,request.root,0,old_inner,request.nested_edge,added,edge_bound-old_edges,w)||
     !append_family(source,d,b,root,request.root,1,0,request.nested_edge,added,edge_bound-old_edges,w)))return false;
  uint64_t existing_attachment=none;
  for(uint64_t k=0;k<parent.outgoing_count;++k){if(!w.take())return false;const auto id=source.outgoing[parent.outgoing_begin+k];const auto& edge=source.edges[id];
   if(edge.clade==request.clade&&edge.child==root)existing_attachment=id;}
  if(existing_attachment==none){
   if(report.reused_root){bool cycle{};if(!reaches(source,root,request.parent,query,cycle,w))return false;if(cycle)return w.unsupported(root,"native grammar reused root would create a cycle");}
   if(added.size()>=edge_bound-old_edges)return w.output_limit(old_edges+added.size()+1);
   report.attachment_edge=old_edges+added.size();
   if(!added.push({request.parent,root,request.clade,request.parent,request.root,attachment,0,0},problem))return false;
  }else report.attachment_edge=existing_attachment;
  if(!stage_transitions(source,added,transitions,w))return false;
  graph_plan plan{.nodes=output_nodes,.edges=old_edges,.mutations=source.mutations.size(),.alleles=source.alleles.size(),
    .strings=source.strings.size(),.samples=source.samples.size(),.annotations=source.annotations.size()};
  if(!w.add(plan.edges,added.size())||!w.add(plan.mutations,transitions.size())||!w.add(plan.alleles,transitions.size()))return false;
  int64_t node_id{},edge_id{};if(!fresh_ids(source.nodes,plan.nodes-old_nodes,node_id,w)||!fresh_ids(source.edges,added.size(),edge_id,w))return false;
  if(!w.take(0)||!output.initialize(plan,options,problem))return false;copier copy{w,*options.memory,report.copy_bytes};
  if(!copy.prefix(source.nodes,output.nodes)||!copy.prefix(source.edges,output.edges)||!copy.payload(source,output))return false;
  for(uint64_t id=0;id<old_nodes;++id){if(!w.take())return false;output.nodes[id].genome={};}
  if(!report.reused_inner){if(!w.take())return false;output.nodes[inner]=source.nodes[old_inner];output.nodes[inner].source_id=node_id+int64_t(inner-old_nodes);output.nodes[inner].genome={};if(!copy.copied(sizeof(node)))return false;}
  if(!report.reused_root){if(!w.take())return false;output.nodes[root]=source.nodes[request.root];output.nodes[root].source_id=node_id+int64_t(root-old_nodes);output.nodes[root].genome={};if(!copy.copied(sizeof(node)))return false;}
  for(size_t k=0;k<transitions.size();++k){if(!w.take())return false;const auto& v=transitions[k];const auto mi=source.mutations.size()+k,ai=source.alleles.size()+k;
   output.mutations[mi]={.position=v.position,.parent=v.parent,.reference=v.reference,.has_reference=true,.alleles_begin=ai,.allele_count=1,.chromosome=source.reference_id};
   output.alleles[ai]=v.child;if(!copy.copied(sizeof(mutation)+sizeof(int32_t)))return false;
  }
  for(size_t k=0;k<added.size();++k){if(!w.take())return false;const auto& e=added[k];auto value=source.edges[e.provenance];
   value.source_id=edge_id+int64_t(k);value.parent=e.parent;value.child=e.child;value.clade=e.clade;value.mutation_begin=source.mutations.size()+e.mutation_begin;value.mutation_count=e.mutation_count;
   if(e.parent<old_nodes&&e.parent!=request.parent)return w.invalid(e.parent,"native grammar patch escaped registered port");
   output.edges[old_edges+k]=value;if(!copy.copied(sizeof(edge)))return false;
  }
  auto phase=clock_ns();const bool finalized=finalize_graph(output,options,problem);report.finalization_ns=clock_ns()-phase;if(!finalized||!w.take(0))return false;
  phase=clock_ns();const load_options validation{.memory=&query,.max_nodes=limits.max_output_nodes,.max_edges=limits.max_output_edges};
  const bool valid=validate_semantics(output,validation,problem);report.output_validation_ns=clock_ns()-phase;if(!valid||!w.take(0))return false;
  if(output.root!=source.root)return w.invalid(output.root,"native grammar patch changed reference-UA runtime root");
  for(uint64_t id=0;id<old_nodes;++id)if(!verify_genome(source,id,output,id,w))return false;
  if(!verify_genome(source,old_inner,output,inner,w)||!verify_genome(source,request.root,output,root,w))return false;
  report.output_nodes=plan.nodes;report.output_edges=plan.edges;report.added_nodes=plan.nodes-old_nodes;report.added_edges=added.size();report.added_mutations=transitions.size();
  report.changed=report.added_edges!=0;report.prefix_preserved=true;report.observations_preserved=true;report.single_port=true;report.canonical_keys_unique=true;report.completed=true;return true;
 }();
 finish_report(report,query,options,began,qc,oc,okay,problem);return okay;
}

bool emit_native_grammar_tree(const graph& source,const uint64_t* selected_edges,size_t edge_count,graph& output,const load_options& options,
 memory_budget& query,native_grammar_tree_limits limits,native_grammar_tree_report& report,error& problem,
 buffer<uint64_t>* node_map,buffer<uint64_t>* edge_map,ogi::stop_token stop) noexcept {
 if(!configuration(source,output,options,query,limits.max_source_nodes,limits.max_source_edges,limits.max_output_nodes,limits.max_output_edges,limits.max_work)||
   (edge_count&&!selected_edges)||(node_map&&node_map==edge_map))
  return fail(problem,errc::invalid_graph,0,"native grammar TREE emission needs finite caps, complete edges and fresh distinct ownership/maps");
 report={};problem={};report.attempted=true;report.source_nodes=source.nodes.size();report.source_edges=source.edges.size();report.selected_edges=edge_count;report.query_entry_bytes=query.current();
 if(node_map)node_map->clear();if(edge_map)edge_map->clear();const auto began=clock_ns(),qc=query.tracked_copy_bytes(),oc=options.memory->tracked_copy_bytes();meter w{report.work,limits.max_work,report.stop,report.cancelled,problem,stop};
 const bool okay=[&]() noexcept {
  if(!source_ready(source,query,limits.max_source_nodes,limits.max_source_edges,report.source_validation_ns,w))return false;
  buffer<uint64_t> leaves{query,true},map{query,true},order{query,true};buffer<uint8_t> selected{query,true},reached{query,true};
  if(!named_leaves(source,leaves,w))return false;
  if(edge_count>source.edges.size())return w.invalid(edge_count,"native grammar TREE selection has too many edges");
  if(!w.take(source.edges.size())||!selected.resize(size_t(source.edges.size()),problem)||!w.take(source.nodes.size())||
    !reached.resize(size_t(source.nodes.size()),problem)||!map.resize(size_t(source.nodes.size()),problem))return false;
  for(size_t k=0;k<edge_count;++k){if(!w.take())return false;const auto id=selected_edges[k];if(id>=source.edges.size())return w.invalid(id,"native grammar selected edge is outside Source");
   if(selected[size_t(id)])return w.invalid(id,"native grammar selected edge is duplicated");selected[size_t(id)]=1;}
  for(size_t k=0;k<map.size();++k){if(!w.take())return false;map[k]=none;}
  reached[size_t(source.root)]=1;uint64_t used{};
  for(uint64_t at=0;at<source.nodes.size();++at){if(!w.take())return false;const auto id=source.topological[at];if(!reached[size_t(id)])continue;
   map[size_t(id)]=order.size();if(!order.push(id,problem))return false;const auto& n=source.nodes[id];
   for(uint64_t k=0;k<n.outgoing_count;){const auto clade=source.edges[source.outgoing[n.outgoing_begin+k]].clade;uint64_t choice=none;
    do{if(!w.take())return false;const auto edge=source.outgoing[n.outgoing_begin+k];if(selected[size_t(edge)]){
      if(choice!=none)return w.invalid(id,"native grammar TREE selects multiple alternatives in one group");choice=edge;}
     ++k;
    }while(k<n.outgoing_count&&source.edges[source.outgoing[n.outgoing_begin+k]].clade==clade);
    if(choice==none)return w.invalid(id,"native grammar TREE omits a reached child group");
    const auto child=source.edges[choice].child;if(reached[size_t(child)])return w.invalid(child,"native grammar TREE repeats a physical child");
    reached[size_t(child)]=1;++used;
   }
  }
  if(used!=edge_count)return w.invalid(used,"native grammar TREE contains unreachable selected edges");
  for(const auto leaf:leaves){if(!w.take())return false;if(!reached[size_t(leaf)])return w.invalid(leaf,"native grammar TREE omits a named leaf");}
  if(order.empty()||order[0]!=source.root||used+1!=order.size())return w.invalid(used,"native grammar selected edges are not one rooted TREE");
  if(order.size()>limits.max_output_nodes||order.size()>options.max_nodes||edge_count>limits.max_output_edges||edge_count>options.max_edges)return w.output_limit(order.size());
  const graph_plan plan{.nodes=order.size(),.edges=edge_count,.mutations=source.mutations.size(),.alleles=source.alleles.size(),
    .strings=source.strings.size(),.samples=source.samples.size(),.annotations=source.annotations.size()};
  if(!w.take(0)||!output.initialize(plan,options,problem))return false;copier copy{w,*options.memory,report.copy_bytes};if(!copy.payload(source,output))return false;
  for(size_t k=0;k<order.size();++k){if(!w.take())return false;output.nodes[k]=source.nodes[order[k]];output.nodes[k].genome={};if(!copy.copied(sizeof(node)))return false;}
  uint64_t out_edge{};
  for(uint64_t id=0;id<source.edges.size();++id){if(!w.take())return false;if(!selected[size_t(id)])continue;auto value=source.edges[id];
   value.parent=map[size_t(value.parent)];value.child=map[size_t(value.child)];if(value.parent==none||value.child==none)return w.invalid(id,"native grammar TREE mapping is incomplete");
   output.edges[out_edge++]=value;if(!copy.copied(sizeof(edge)))return false;
  }
  auto phase=clock_ns();const bool finalized=finalize_graph(output,options,problem);report.finalization_ns=clock_ns()-phase;if(!finalized||!w.take(0))return false;
  phase=clock_ns();const load_options validation{.memory=&query,.max_nodes=limits.max_output_nodes,.max_edges=limits.max_output_edges};
  const bool valid=validate_semantics(output,validation,problem);report.output_validation_ns=clock_ns()-phase;if(!valid||!w.take(0))return false;
  for(size_t k=0;k<order.size();++k)if(!verify_genome(source,order[k],output,k,w))return false;
  buffer<uint64_t> fresh_nodes{*options.memory},fresh_edges{*options.memory};
  if(node_map){if(!w.take(order.size())||!fresh_nodes.resize(order.size(),problem))return false;
   for(size_t k=0;k<order.size();++k){if(!w.take())return false;fresh_nodes[k]=order[k];if(!copy.copied(sizeof(uint64_t)))return false;}}
  if(edge_map){if(!w.take(edge_count)||!fresh_edges.resize(edge_count,problem))return false;size_t k{};
   for(uint64_t id=0;id<source.edges.size();++id){if(!w.take())return false;if(selected[size_t(id)]){fresh_edges[k++]=id;if(!copy.copied(sizeof(uint64_t)))return false;}}}
  if(!w.take(0))return false;if(node_map)*node_map=static_cast<buffer<uint64_t>&&>(fresh_nodes);if(edge_map)*edge_map=static_cast<buffer<uint64_t>&&>(fresh_edges);
  report.output_nodes=plan.nodes;report.output_edges=plan.edges;report.observations_preserved=true;report.maps_ready=true;report.completed=true;return true;
 }();
 finish_report(report,query,options,began,qc,oc,okay,problem);return okay;
}
} // namespace ogi_phylo
