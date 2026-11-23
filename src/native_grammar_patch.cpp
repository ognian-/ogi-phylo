#include <ogi_phylo/native_grammar_patch.hpp>
#include <ogi_phylo/leaf_set.hpp>
#include <ogi/fallible_sort_u64.hpp>

namespace ogi_phylo {
bool native_grammar_four_block_topology(uint64_t ordinal,native_grammar_four_block_form& out,error& problem) noexcept {
 static constexpr native_grammar_four_block_form forms[15]{
  {{{2,3},{1,4},{0,5}}},{{{1,2},{4,3},{0,5}}},{{{1,3},{4,2},{0,5}}},
  {{{0,1},{2,3},{4,5}}},{{{0,2},{1,3},{4,5}}},{{{1,2},{0,4},{5,3}}},
  {{{0,1},{4,2},{5,3}}},{{{0,2},{4,1},{5,3}}},{{{0,3},{1,2},{4,5}}},
  {{{1,3},{0,4},{5,2}}},{{{0,1},{4,3},{5,2}}},{{{0,3},{4,1},{5,2}}},
  {{{2,3},{0,4},{5,1}}},{{{0,2},{4,3},{5,1}}},{{{0,3},{4,2},{5,1}}}};
 if(ordinal>=15)return fail(problem,errc::invalid_graph,ordinal,"four-block topology must be0..14");
 out=forms[ordinal];problem={};return true;
}
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t value) noexcept {return value&&value!=none;}
bool request_shape_valid(native_grammar_patch_request request) noexcept {
 return request.kind==native_grammar_patch_kind::three_block?
  (request.reassociation==native_grammar_reassociation::a_with_c||request.reassociation==native_grammar_reassociation::b_with_c):
  (request.kind==native_grammar_patch_kind::four_block&&request.topology<15)||request.kind==native_grammar_patch_kind::donor_join||
  (request.kind==native_grammar_patch_kind::donor_fragment&&request.topology<3);
}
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
   !request_shape_valid(request))
  return fail(problem,errc::invalid_graph,0,"native grammar patch needs finite caps, valid reassociation and fresh distinct ownership");
 if(request.kind!=native_grammar_patch_kind::three_block)return native_grammar_patch_preparation::cold_macro(source,request,output,options,query,limits,report,problem,stop);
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
  report.root_action=report.reused_root?native_grammar_patch_root_action::represented:native_grammar_patch_root_action::created;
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
namespace {
struct prepared_node {node_kind kind{};uint64_t origin{},group_begin{},group_count{},genome_hash{};leaf_set_handle leaves{};};
struct prepared_group {uint64_t parent{},clade{},relative_begin{},count{};leaf_set_handle leaves{};};
}
struct native_grammar_patch_preparation::state {
 const graph* base{};const graph* current{};memory_budget* current_memory{};uint64_t parent{},clade{},port_group{},base_nodes{},active_nodes{},active_groups{},active_edges{},port_added{};
 native_grammar_patch_preparation_limits limits{};native_grammar_patch_preparation_report metrics{};
 storage_pool pool;leaf_set_store sets;
 buffer<prepared_node> nodes;buffer<prepared_group> groups;buffer<uint64_t> partitions,ordered_base;buffer<uint8_t> forbidden;
 native_grammar_patch_pending_view pending{};
 native_grammar_patch_trial_view trial{};
 prepared_group pending_groups[2]{};uint64_t pending_group_ids[2]{},pending_group_count{};
 int64_t max_node_id{-1},max_edge_id{-1},pending_node_id{-1},pending_edge_id{-1};uint64_t pending_port_added{},pending_edges{};memory_budget* pending_memory{};
 explicit state(memory_budget& owner) noexcept:nodes{owner},groups{owner},partitions{owner},ordered_base{owner},forbidden{owner}{}
 bool frame(const graph& g,meter& w) const noexcept {
  if(!w.take())return false;
  return (g.finalized&&g.memory==current_memory&&g.nodes.size()==active_nodes&&g.edges.size()==active_edges&&g.root==base->root)||
   w.invalid(0,"prepared grammar current Source frame changed");
 }
 bool attached_binary(const graph& g,uint64_t id,uint64_t& attachment,meter& w) const noexcept {
  if(!w.take())return false;attachment=none;
  if(id>=active_nodes||nodes[size_t(id)].kind!=node_kind::inner||nodes[size_t(id)].group_count!=2||
    nodes[size_t(id)].leaves.id!=groups[size_t(port_group)].leaves.id||nodes[size_t(id)].leaves.count>=nodes[size_t(base->root)].leaves.count)
   return w.unsupported(id,"grammar donor anchor must be an attached proper binary region root");
  const auto port=range(g,port_group);
  for(uint64_t k=0;k<port.outgoing_count;++k){if(!w.take())return false;const auto edge=g.outgoing[port.outgoing_begin+k];if(g.edges[edge].child==id)attachment=edge;}
  return attachment!=none||w.unsupported(id,"grammar donor anchor is not attached at the captured port");
 }
 bool group_id(native_grammar_patch_block block,uint64_t& id,meter& w) const noexcept {
  if(!w.take())return false;id=none;if(block.parent>=active_nodes)return w.unsupported(block.parent,"grammar donor parent is outside Current");
  const auto& n=nodes[size_t(block.parent)];for(uint64_t k=0;k<n.group_count;++k){if(!w.take())return false;const auto at=n.group_begin+k;
   if(groups[size_t(at)].clade==block.clade){id=at;return true;}}
  return w.unsupported(block.parent,"grammar donor group is absent from Current");
 }
 native_grammar_patch_group_plan range(const graph& g,uint64_t group) const noexcept {
  const auto& d=groups[size_t(group)];auto begin=d.relative_begin,count=d.count;
  if(d.parent==parent){if(d.clade>clade)begin+=port_added;else if(d.clade==clade)count+=port_added;}
  return {d.clade,g.nodes[d.parent].outgoing_begin+begin,count};
 }
 bool compare_candidate(uint64_t id,uint64_t origin,uint64_t lo,uint64_t hi,int& answer,meter& w) const noexcept {
  if(!w.take())return false;const auto& n=nodes[size_t(id)];
  if(n.kind!=node_kind::inner){answer=unsigned(node_kind::inner)<unsigned(n.kind)?-1:1;return true;}
  if(n.group_count!=2){answer=2<n.group_count?-1:1;return true;}
  const auto a=partitions[size_t(n.group_begin)],b=partitions[size_t(n.group_begin+1)];
  if(lo!=a||hi!=b){answer=lo!=a?(lo<a?-1:1):(hi<b?-1:1);return true;}
  const auto hash=nodes[size_t(origin)].genome_hash;if(hash!=n.genome_hash){answer=hash<n.genome_hash?-1:1;return true;}
  return genome_compare(*base,origin,*base,n.origin,answer,w);
 }
 bool find(uint64_t origin,leaf_set_handle a,leaf_set_handle b,uint64_t& found,meter& w) const noexcept {
  const auto low=a.id<b.id?a.id:b.id,high=a.id<b.id?b.id:a.id;size_t first{},last=ordered_base.size();found=none;
  while(first<last){const auto middle=first+(last-first)/2;int order{};if(!compare_candidate(ordered_base[middle],origin,low,high,order,w))return false;
   if(order>0)first=middle+1;else last=middle;}
  if(first<ordered_base.size()){int order{};if(!compare_candidate(ordered_base[first],origin,low,high,order,w))return false;if(!order)found=ordered_base[first];}
  for(uint64_t id=base_nodes;id<active_nodes;++id){int order{};if(!compare_candidate(id,origin,low,high,order,w))return false;
   if(!order){if(found!=none)return w.unsupported(id,"prepared grammar key is ambiguous");found=id;}}
  return true;
 }
 uint64_t size(const family& f) const noexcept {return f.singleton?1:groups[size_t(f.value)].count;}
 uint64_t edge_id(const graph& g,const family& f,uint64_t at) const noexcept {return f.singleton?none:g.outgoing[range(g,f.value).outgoing_begin+at];}
 uint64_t child(const graph& g,const family& f,uint64_t at) const noexcept {return f.singleton?f.value:g.edges[edge_id(g,f,at)].child;}
 bool sufficient(const graph& g,uint64_t candidate,const family& f,meter& w) const noexcept {
  uint64_t match=none;const auto& n=nodes[size_t(candidate)];
  for(uint64_t k=0;k<n.group_count;++k){if(!w.take())return false;const auto id=n.group_begin+k;if(groups[size_t(id)].leaves.id==f.leaves.id){match=id;break;}}
  if(match==none)return w.unsupported(candidate,"prepared canonical collision lacks required family");const auto actual=range(g,match);
  for(uint64_t k=0;k<size(f);++k){if(!w.take())return false;const auto required=child(g,f,k);bool present{};
   for(uint64_t j=0;j<actual.outgoing_count;++j){if(!w.take())return false;if(g.edges[g.outgoing[actual.outgoing_begin+j]].child==required){present=true;break;}}
   if(!present)return w.unsupported(candidate,"prepared canonical collision lacks a whole-family alternative");}
  return true;
 }
 bool missing(const graph& g,uint64_t candidate,const family& f,uint64_t& match,bool& absent,meter& w) const noexcept {
  match=none;absent=false;const auto& n=nodes[size_t(candidate)];
  for(uint64_t k=0;k<n.group_count;++k){if(!w.take())return false;const auto id=n.group_begin+k;
   if(groups[size_t(id)].leaves.id==f.leaves.id){match=id;break;}}
  if(match==none)return w.unsupported(candidate,"prepared canonical collision lacks required family");const auto actual=range(g,match);
  for(uint64_t k=0;k<size(f);++k){if(!w.take())return false;const auto required=child(g,f,k);bool present{};
   for(uint64_t j=0;j<actual.outgoing_count;++j){if(!w.take())return false;
    if(g.edges[g.outgoing[actual.outgoing_begin+j]].child==required){present=true;break;}}
   absent|=!present;
  }
  return true;
 }
 bool exclusive_root(const graph& g,uint64_t candidate,meter& w) const noexcept {
  const auto& n=g.nodes[candidate];bool attached{};
  for(uint64_t k=0;k<n.incoming_count;++k){if(!w.take())return false;const auto& e=g.edges[g.incoming[n.incoming_begin+k]];
   if(e.parent!=parent||e.clade!=clade)return w.unsupported(candidate,"canonical family union root has exterior or shared uses");attached=true;}
  return attached||w.unsupported(candidate,"canonical family union root is not attached at captured port");
 }
 bool append_missing(const graph& g,const family& f,uint64_t candidate,uint64_t group,
  buffer<added_edge>& out,uint64_t capacity,meter& w) const noexcept {
  const auto actual=range(g,group);
  for(uint64_t k=0;k<size(f);++k){if(!w.take())return false;const auto required=child(g,f,k);bool present{};
   for(uint64_t j=0;j<actual.outgoing_count;++j){if(!w.take())return false;
    if(g.edges[g.outgoing[actual.outgoing_begin+j]].child==required){present=true;break;}}
   if(present)continue;if(out.size()>=capacity)return w.output_limit(g.edges.size()+out.size()+1);
   if(!out.push({candidate,required,groups[size_t(group)].clade,candidate,required,edge_id(g,f,k),0,0},w.problem))return false;
  }
  return true;
 }
 bool append(const graph& g,const family& f,uint64_t p,uint64_t ps,uint64_t group,uint64_t singleton_state,uint64_t provenance,
  buffer<added_edge>& out,uint64_t capacity,meter& w) const noexcept {
  for(uint64_t k=0;k<size(f);++k){if(!w.take())return false;if(out.size()>=capacity)return w.output_limit(g.edges.size()+out.size()+1);
   const auto c=child(g,f,k),old=edge_id(g,f,k);if(!out.push({p,c,group,ps,f.singleton?singleton_state:c,old==none?provenance:old,0,0},w.problem))return false;}
  return true;
 }
 struct structural_plan {
  struct connector {uint64_t node{},anchor{},origin{};leaf_set_handle leaves{};family children[2]{};bool reused{},enlarged{};};
  connector connectors[3]{};uint64_t connector_count{},block_count{};native_grammar_patch_block blocks[4]{};
  prepared_node rn{},un{};family a{},b{},c{};leaf_set_handle joined{};
  uint64_t old_inner{},inner{},root{},output_nodes{},port_added{};int64_t node_id{},edge_id{};
  buffer<added_edge> added;
  explicit structural_plan(memory_budget& query) noexcept:added{query,true}{}
 };
 bool make_four_plan(const graph&,native_grammar_patch_request,uint64_t,uint64_t,structural_plan&,native_grammar_patch_report&,meter&) noexcept;
 bool make_donor_plan(const graph&,native_grammar_patch_request,uint64_t,uint64_t,structural_plan&,native_grammar_patch_report&,meter&) noexcept;
 bool make_fragment_plan(const graph&,native_grammar_patch_request,uint64_t,uint64_t,structural_plan&,native_grammar_patch_report&,meter&) noexcept;
 bool make_plan(const graph& source,native_grammar_patch_request request,uint64_t max_nodes,uint64_t max_edges,
  structural_plan& plan,native_grammar_patch_report& report,meter& w) noexcept {
  if(request.kind==native_grammar_patch_kind::four_block)return make_four_plan(source,request,max_nodes,max_edges,plan,report,w);
  if(request.kind==native_grammar_patch_kind::donor_join)return make_donor_plan(source,request,max_nodes,max_edges,plan,report,w);
  if(request.kind==native_grammar_patch_kind::donor_fragment)return make_fragment_plan(source,request,max_nodes,max_edges,plan,report,w);
  if(!w.take())return false;
  if(request.parent!=parent||request.clade!=clade)return w.unsupported(request.parent,"prepared grammar request changes captured port");
  if(!source.finalized||!source.memory||source.memory!=current_memory||source.nodes.size()!=active_nodes||source.edges.size()!=active_edges||source.root!=base->root)
   return w.invalid(0,"prepared grammar current Source shape changed");
  if(request.root>=active_nodes||request.nested_edge>=active_edges||nodes[size_t(request.root)].kind!=node_kind::inner)
   return w.unsupported(request.root,"prepared grammar requires actual inner-root coordinates");
  uint64_t attachment=none;const auto port=range(source,port_group);
  for(uint64_t k=0;k<port.outgoing_count;++k){if(!w.take())return false;const auto edge=source.outgoing[port.outgoing_begin+k];if(source.edges[edge].child==request.root)attachment=edge;}
  const auto& nested=source.edges[request.nested_edge];
  if(nested.child>=active_nodes)return w.invalid(request.nested_edge,"prepared grammar child is outside current Source");
  if(attachment==none||nested.parent!=request.root||nodes[size_t(nested.child)].kind!=node_kind::inner)
   return w.unsupported(request.nested_edge,"prepared grammar coordinates are not actual productions");
  plan.old_inner=nested.child;report.old_inner=plan.old_inner;plan.rn=nodes[size_t(request.root)];plan.un=nodes[size_t(plan.old_inner)];
  const auto rn=plan.rn,un=plan.un;
  if(rn.group_count!=2||un.group_count!=2||rn.leaves.count>=nodes[size_t(base->root)].leaves.count)
   return w.unsupported(request.root,"prepared grammar requires a strict proper binary three-block region");
  const auto nested_group=groups[size_t(rn.group_begin)].clade==nested.clade?rn.group_begin:rn.group_begin+1;
  if(groups[size_t(nested_group)].clade!=nested.clade)return w.invalid(request.nested_edge,"prepared nested group is absent");
  const auto cg=nested_group==rn.group_begin?rn.group_begin+1:rn.group_begin;
  const auto ag=request.reassociation==native_grammar_reassociation::a_with_c?un.group_begin:un.group_begin+1,bg=ag==un.group_begin?un.group_begin+1:un.group_begin;
  plan.a={false,ag,groups[size_t(ag)].leaves};plan.b={false,bg,groups[size_t(bg)].leaves};plan.c={false,cg,groups[size_t(cg)].leaves};
  const auto a=plan.a,b=plan.b,c=plan.c;bool overlap{};set_usage usage{report.set_node_visits,report.set_ns};
  if(!w.take(2)||!usage.invoke(sets,[&]() noexcept {return sets.unite(a.leaves,c.leaves,plan.joined,overlap,w.problem);},w))return false;
  if(overlap||!a.leaves.count||!b.leaves.count||!c.leaves.count)return w.invalid(request.root,"prepared three-block families overlap or are empty");
  if(!find(un.origin,a.leaves,c.leaves,plan.inner,w))return false;report.reused_inner=plan.inner!=none;
  if(plan.inner!=none&&(!sufficient(source,plan.inner,a,w)||!sufficient(source,plan.inner,c,w)))return false;
  plan.output_nodes=active_nodes;if(plan.inner==none){plan.inner=plan.output_nodes;if(!w.add(plan.output_nodes,1))return false;}
  const family middle{true,plan.inner,plan.joined};
  if(!find(rn.origin,plan.joined,b.leaves,plan.root,w))return false;report.reused_root=plan.root!=none;
  if(plan.root!=none&&(!sufficient(source,plan.root,middle,w)||!sufficient(source,plan.root,b,w)))return false;
  if(plan.root==none){plan.root=plan.output_nodes;if(!w.add(plan.output_nodes,1))return false;}report.inner=plan.inner;report.root=plan.root;
  if(plan.output_nodes>limits.max_nodes||plan.output_nodes>max_nodes||active_edges>limits.max_edges||active_edges>max_edges)return w.output_limit(plan.output_nodes);
  const auto edge_bound=limits.max_edges<max_edges?limits.max_edges:max_edges;
  if(!report.reused_inner&&(!append(source,a,plan.inner,plan.old_inner,0,0,request.nested_edge,plan.added,edge_bound-active_edges,w)||
    !append(source,c,plan.inner,plan.old_inner,1,0,request.nested_edge,plan.added,edge_bound-active_edges,w)))return false;
  if(!report.reused_root&&(!append(source,middle,plan.root,request.root,0,plan.old_inner,request.nested_edge,plan.added,edge_bound-active_edges,w)||
    !append(source,b,plan.root,request.root,1,0,request.nested_edge,plan.added,edge_bound-active_edges,w)))return false;
  uint64_t existing=none;
  for(uint64_t k=0;k<port.outgoing_count;++k){if(!w.take())return false;const auto edge=source.outgoing[port.outgoing_begin+k];if(source.edges[edge].child==plan.root)existing=edge;}
  plan.port_added=port_added;
  if(existing==none){
   if(report.reused_root&&plan.root<base_nodes&&forbidden[size_t(plan.root)])return w.unsupported(plan.root,"prepared reused root would create a port cycle");
   if(plan.added.size()>=edge_bound-active_edges)return w.output_limit(active_edges+plan.added.size()+1);
   report.attachment_edge=active_edges+plan.added.size();if(!plan.added.push({parent,plan.root,clade,parent,request.root,attachment,0,0},w.problem))return false;++plan.port_added;
  }else report.attachment_edge=existing;
  const auto id_start=[&](int64_t maximum,uint64_t count,int64_t& first) noexcept {
   const uint64_t available=maximum<0?(uint64_t{1}<<63):uint64_t(INT64_MAX-maximum);
   if(count>available)return w.unsupported(count,"prepared grammar physical IDs exhausted");first=count?maximum+1:0;return true;};
  if(!id_start(max_node_id,plan.output_nodes-active_nodes,plan.node_id)||!id_start(max_edge_id,plan.added.size(),plan.edge_id))return false;
  plan.connector_count=2;plan.block_count=3;
  plan.connectors[0]={plan.inner,plan.old_inner,un.origin,plan.joined,{a,c},report.reused_inner};
  plan.connectors[1]={plan.root,request.root,rn.origin,rn.leaves,{middle,b},report.reused_root};
  plan.blocks[0]={plan.old_inner,groups[size_t(un.group_begin)].clade};plan.blocks[1]={plan.old_inner,groups[size_t(un.group_begin+1)].clade};
  plan.blocks[2]={request.root,groups[size_t(c.value)].clade};publish_plan(plan,report);return true;
 }
 static void publish_plan(const structural_plan& plan,native_grammar_patch_report& report) noexcept {
  report.connector_count=plan.connector_count;report.block_count=plan.block_count;
  for(uint64_t k=0;k<plan.connector_count;++k){report.connector_nodes[k]=plan.connectors[k].node;report.connector_anchors[k]=plan.connectors[k].anchor;
   report.connector_origins[k]=plan.connectors[k].origin;report.connector_reused[k]=plan.connectors[k].reused;report.connector_enlarged[k]=plan.connectors[k].enlarged;}
  const auto& root=plan.connectors[plan.connector_count-1];report.root_action=root.enlarged?native_grammar_patch_root_action::family_union:
   root.reused?native_grammar_patch_root_action::represented:native_grammar_patch_root_action::created;
  for(uint64_t k=0;k<plan.block_count;++k)report.blocks[k]=plan.blocks[k];
 }
 bool describe(const graph& source,native_grammar_patch_request request,const structural_plan& plan,
  const native_grammar_patch_preparation* preparation,uint64_t revision,native_grammar_patch_report& report,meter& w) noexcept {
  if(!plan.connector_count||plan.connector_count>3)return w.invalid(plan.connector_count,"grammar trial has invalid connector count");
  // Reserve the bounded descriptor fill and retained copy before doing either.
  // Refused prefixes keep this conservative charge. No Source IDs are stored
  // for fresh joins, and no Source node/edge allocation is performed here.
  constexpr uint64_t descriptor_bytes=2*sizeof(native_grammar_patch_trial_view);
  if(!w.take(descriptor_bytes))return false;
  report.copy_bytes+=descriptor_bytes;native_grammar_patch_trial_view view{};
  view.preparation=preparation;view.base=base;view.current=&source;view.current_memory=current_memory;
  view.current_nodes=active_nodes;view.current_edges=active_edges;view.parent=parent;view.clade=clade;
  view.generation=metrics.generation;view.revision=revision;view.request=request;view.join_count=plan.connector_count;
  view.attachment_edge=report.attachment_edge<active_edges?report.attachment_edge:none;
  view.attachment_required=view.attachment_edge==none;view.changed=!plan.added.empty();view.root_action=report.root_action;
  for(uint64_t i=0;i<plan.connector_count;++i){if(!w.take())return false;const auto& connector=plan.connectors[i];auto& join=view.joins[i];
   join.anchor=connector.anchor;join.genome_origin=connector.origin;join.reused=connector.reused;join.enlarged=connector.enlarged;
   if(connector.reused){if(connector.node>=active_nodes)return w.invalid(connector.node,"grammar trial reused node is not actual Current");
    const auto& n=nodes[size_t(connector.node)];if(n.group_count!=2)return w.invalid(connector.node,"grammar trial reused node is not binary");
    join.node=connector.node;join.groups[0]=range(source,n.group_begin);join.groups[1]=range(source,n.group_begin+1);}
   for(uint64_t k=0;k<2;++k){if(!w.take())return false;const auto& child=connector.children[k];auto& ref=join.children[k];
    if(!child.singleton){if(child.value>=active_groups)return w.invalid(child.value,"grammar trial family is not actual Current");
     if(connector.enlarged){ref.kind=native_grammar_patch_trial_ref_kind::whole_family_union;ref.node=connector.node;ref.group=join.groups[k];
      ref.union_node=groups[size_t(child.value)].parent;ref.union_group=range(source,child.value);
     }else{ref.kind=native_grammar_patch_trial_ref_kind::whole_family;ref.node=groups[size_t(child.value)].parent;ref.group=range(source,child.value);}
    }else if(child.value<active_nodes){ref.kind=native_grammar_patch_trial_ref_kind::existing_node;ref.node=child.value;
    }else{uint64_t prior=none;for(uint64_t j=0;j<i;++j){if(!w.take())return false;if(plan.connectors[j].node==child.value)prior=j;}
     if(prior==none)return w.invalid(i,"grammar trial child is not a prior join");ref.kind=native_grammar_patch_trial_ref_kind::prior_join;ref.join=prior;}
   }
  }
  if(!w.take(0))return false;view.complete=true;trial=view;return true;
 }
 template<class Report> void record_call(const Report& report,bool preflight,bool describe_trial=false,bool catalogue=false) noexcept {
  const auto record=[](uint64_t& total,uint64_t value) noexcept {if(total==none||value==none||!checked_add(total,value,total))total=none;};
  metrics.work+=report.work;if(catalogue)metrics.catalogue_work+=report.work;else if(describe_trial)metrics.trial_work+=report.work;else if(preflight)metrics.preflight_work+=report.work;else metrics.build_work+=report.work;
  record(metrics.copy_bytes,report.copy_bytes);record(metrics.set_node_visits,report.set_node_visits);record(metrics.set_ns,report.set_ns);record(metrics.total_ns,report.total_ns);
  metrics.stop=report.stop;metrics.cancelled|=report.cancelled;
 }
 void truncate() noexcept {error ignored{};nodes.resize(size_t(active_nodes),ignored);groups.resize(size_t(active_groups),ignored);partitions.resize(size_t(active_groups),ignored);pending_group_count=0;pending={};trial={};}
};
bool native_grammar_patch_preparation::state::make_donor_plan(const graph& source,native_grammar_patch_request request,
 uint64_t max_nodes,uint64_t max_edges,structural_plan& plan,native_grammar_patch_report& report,meter& w) noexcept {
 if(!frame(source,w))return false;
 if(request.parent!=parent||request.clade!=clade)return w.unsupported(request.parent,"donor join changes the captured port");
 uint64_t attachment{},left{},right{};
 if(!attached_binary(source,request.root,attachment,w)||!group_id(request.donors[0],left,w)||!group_id(request.donors[1],right,w))return false;
 const family a{false,left,groups[size_t(left)].leaves},b{false,right,groups[size_t(right)].leaves};
 bool overlap{};leaf_set_handle joined{};set_usage usage{report.set_node_visits,report.set_ns};
 if(!w.take(2)||!usage.invoke(sets,[&]() noexcept {return sets.unite(a.leaves,b.leaves,joined,overlap,w.problem);},w))return false;
 if(!a.leaves.count||!b.leaves.count||overlap||joined.id!=nodes[size_t(request.root)].leaves.id)
  return w.unsupported(request.root,"donor families must be nonempty disjoint exact covers of the region");
 const auto anchor=nodes[size_t(request.root)];plan.rn=plan.un=anchor;plan.old_inner=request.root;report.old_inner=request.root;
 plan.connector_count=1;plan.block_count=2;plan.blocks[0]=request.donors[0];plan.blocks[1]=request.donors[1];
 auto& connector=plan.connectors[0];connector.anchor=request.root;connector.origin=anchor.origin;connector.leaves=joined;connector.children[0]=a;connector.children[1]=b;
 if(!find(anchor.origin,a.leaves,b.leaves,connector.node,w))return false;connector.reused=connector.node!=none;
 uint64_t required_groups[2]{};bool missing_left{},missing_right{};
 if(connector.reused){
  if(connector.node<base_nodes&&forbidden[size_t(connector.node)])return w.unsupported(connector.node,"donor reused root would create a port cycle");
  if(!limits.allow_region_local_union){if(!sufficient(source,connector.node,a,w)||!sufficient(source,connector.node,b,w))return false;}
  else if(!missing(source,connector.node,a,required_groups[0],missing_left,w)||!missing(source,connector.node,b,required_groups[1],missing_right,w))return false;
  if(missing_left||missing_right){
   if(!exclusive_root(source,connector.node,w))return false;connector.enlarged=true;
   // Enlarged trial children follow the actual root's stored group order.
   if(required_groups[0]!=nodes[size_t(connector.node)].group_begin){connector.children[0]=b;connector.children[1]=a;
    const auto first=required_groups[0];required_groups[0]=required_groups[1];required_groups[1]=first;}
  }
 }
 plan.output_nodes=active_nodes;if(!connector.reused){connector.node=plan.output_nodes;if(!w.add(plan.output_nodes,1))return false;}
 if(plan.output_nodes>limits.max_nodes||plan.output_nodes>max_nodes||active_edges>limits.max_edges||active_edges>max_edges)return w.output_limit(plan.output_nodes);
 const auto edge_bound=limits.max_edges<max_edges?limits.max_edges:max_edges;
 if(!connector.reused&&(!append(source,a,connector.node,request.root,0,0,attachment,plan.added,edge_bound-active_edges,w)||
   !append(source,b,connector.node,request.root,1,0,attachment,plan.added,edge_bound-active_edges,w)))return false;
 if(connector.enlarged&&(!append_missing(source,connector.children[0],connector.node,required_groups[0],plan.added,edge_bound-active_edges,w)||
   !append_missing(source,connector.children[1],connector.node,required_groups[1],plan.added,edge_bound-active_edges,w)))return false;
 plan.inner=plan.root=connector.node;report.inner=report.root=connector.node;report.reused_inner=report.reused_root=connector.reused;
 plan.port_added=port_added;uint64_t existing=none;const auto port=range(source,port_group);
 for(uint64_t k=0;k<port.outgoing_count;++k){if(!w.take())return false;const auto edge=source.outgoing[port.outgoing_begin+k];if(source.edges[edge].child==plan.root)existing=edge;}
 if(existing==none){if(plan.added.size()>=edge_bound-active_edges)return w.output_limit(active_edges+plan.added.size()+1);
  report.attachment_edge=active_edges+plan.added.size();if(!plan.added.push({parent,plan.root,clade,parent,request.root,attachment,0,0},w.problem))return false;++plan.port_added;
 }else report.attachment_edge=existing;
 const auto id_start=[&](int64_t maximum,uint64_t count,int64_t& first) noexcept {
  const uint64_t available=maximum<0?(uint64_t{1}<<63):uint64_t(INT64_MAX-maximum);
  if(count>available)return w.unsupported(count,"donor physical IDs exhausted");first=count?maximum+1:0;return true;};
 if(!id_start(max_node_id,plan.output_nodes-active_nodes,plan.node_id)||!id_start(max_edge_id,plan.added.size(),plan.edge_id))return false;
 publish_plan(plan,report);return true;
}
bool native_grammar_patch_preparation::state::make_fragment_plan(const graph& source,native_grammar_patch_request request,
 uint64_t max_nodes,uint64_t max_edges,structural_plan& plan,native_grammar_patch_report& report,meter& w) noexcept {
 if(!frame(source,w))return false;
 if(request.parent!=parent||request.clade!=clade)return w.unsupported(request.parent,"donor fragment changes the captured port");
 uint64_t attachment{},ids[3]{};if(!attached_binary(source,request.root,attachment,w))return false;
 family blocks[3]{};plan.connector_count=2;plan.block_count=3;plan.output_nodes=active_nodes;plan.port_added=port_added;
 plan.rn=plan.un=nodes[size_t(request.root)];plan.old_inner=request.root;report.old_inner=request.root;
 for(uint64_t k=0;k<3;++k){if(!group_id(request.donors[k],ids[k],w))return false;blocks[k]={false,ids[k],groups[size_t(ids[k])].leaves};
  if(!blocks[k].leaves.count)return w.unsupported(request.root,"donor fragment has an empty family");plan.blocks[k]=request.donors[k];}
 set_usage usage{report.set_node_visits,report.set_ns};auto whole=blocks[0].leaves;
 for(uint64_t k=1;k<3;++k){leaf_set_handle next{};bool overlap{};
  if(!w.take(2)||!usage.invoke(sets,[&]() noexcept {return sets.unite(whole,blocks[k].leaves,next,overlap,w.problem);},w))return false;
  if(overlap)return w.unsupported(request.root,"donor fragment families overlap");whole=next;}
 if(whole.id!=nodes[size_t(request.root)].leaves.id)return w.unsupported(request.root,"donor fragment families do not exactly cover the region");
 if(active_nodes>limits.max_nodes||active_nodes>max_nodes||active_edges>limits.max_edges||active_edges>max_edges)return w.output_limit(active_nodes);
 const auto edge_bound=limits.max_edges<max_edges?limits.max_edges:max_edges;
 static constexpr uint8_t forms[3][3]{{0,1,2},{0,2,1},{1,2,0}};
 if(request.topology>=3)return w.invalid(request.topology,"donor fragment topology must be0..2");const auto& form=forms[request.topology];
 for(uint64_t i=0;i<2;++i){if(!w.take())return false;auto& connector=plan.connectors[i];connector.anchor=request.root;connector.origin=nodes[size_t(request.root)].origin;
  if(!i){connector.children[0]=blocks[form[0]];connector.children[1]=blocks[form[1]];}
  else{const auto& inner=plan.connectors[0];connector.children[0]={true,inner.node,inner.leaves};connector.children[1]=blocks[form[2]];}
  bool overlap{};if(!w.take(2)||!usage.invoke(sets,[&]() noexcept {return sets.unite(connector.children[0].leaves,connector.children[1].leaves,connector.leaves,overlap,w.problem);},w))return false;
  if(overlap)return w.invalid(request.root,"donor fragment topology repeats a family");
  if(!find(connector.origin,connector.children[0].leaves,connector.children[1].leaves,connector.node,w))return false;connector.reused=connector.node!=none;
  if(connector.reused){
   if(connector.node<base_nodes&&forbidden[size_t(connector.node)])return w.unsupported(connector.node,"donor fragment reused connector would create an exterior cycle");
   if(!sufficient(source,connector.node,connector.children[0],w)||!sufficient(source,connector.node,connector.children[1],w))return false;
  }else{
   connector.node=plan.output_nodes;if(!w.add(plan.output_nodes,1))return false;
   if(plan.output_nodes>limits.max_nodes||plan.output_nodes>max_nodes)return w.output_limit(plan.output_nodes);
   for(uint64_t k=0;k<2;++k)if(!append(source,connector.children[k],connector.node,request.root,k,request.root,attachment,plan.added,edge_bound-active_edges,w))return false;
  }
 }
 plan.inner=plan.connectors[0].node;plan.root=plan.connectors[1].node;plan.joined=plan.connectors[0].leaves;
 report.inner=plan.inner;report.root=plan.root;report.reused_inner=plan.connectors[0].reused;report.reused_root=plan.connectors[1].reused;
 if(plan.connectors[1].leaves.id!=whole.id)return w.invalid(request.root,"donor fragment proposed root changes coverage");
 uint64_t existing=none;const auto port=range(source,port_group);
 for(uint64_t k=0;k<port.outgoing_count;++k){if(!w.take())return false;const auto edge=source.outgoing[port.outgoing_begin+k];if(source.edges[edge].child==plan.root)existing=edge;}
 if(existing==none){if(plan.added.size()>=edge_bound-active_edges)return w.output_limit(active_edges+plan.added.size()+1);
  report.attachment_edge=active_edges+plan.added.size();if(!plan.added.push({parent,plan.root,clade,parent,request.root,attachment,0,0},w.problem))return false;++plan.port_added;
 }else report.attachment_edge=existing;
 const auto id_start=[&](int64_t maximum,uint64_t count,int64_t& first) noexcept {
  const uint64_t available=maximum<0?(uint64_t{1}<<63):uint64_t(INT64_MAX-maximum);
  if(count>available)return w.unsupported(count,"donor fragment physical IDs exhausted");first=count?maximum+1:0;return true;};
 if(!id_start(max_node_id,plan.output_nodes-active_nodes,plan.node_id)||!id_start(max_edge_id,plan.added.size(),plan.edge_id))return false;
 publish_plan(plan,report);return true;
}
bool native_grammar_patch_preparation::state::make_four_plan(const graph& source,native_grammar_patch_request request,
 uint64_t max_nodes,uint64_t max_edges,structural_plan& plan,native_grammar_patch_report& report,meter& w) noexcept {
 if(!w.take())return false;
 if(request.parent!=parent||request.clade!=clade)return w.unsupported(request.parent,"four-block request changes captured port");
 if(!source.finalized||source.memory!=current_memory||source.nodes.size()!=active_nodes||source.edges.size()!=active_edges||source.root!=base->root)
  return w.invalid(0,"four-block current Source frame changed");
 if(request.root>=active_nodes||request.nested_edge>=active_edges||request.second_nested_edge>=active_edges||request.nested_edge==request.second_nested_edge)
  return w.unsupported(request.root,"four-block skeleton needs two distinct actual edges");
 if(nodes[size_t(request.root)].kind!=node_kind::inner||nodes[size_t(request.root)].group_count!=2||
   nodes[size_t(request.root)].leaves.count>=nodes[size_t(base->root)].leaves.count)
  return w.unsupported(request.root,"four-block root must be strict proper binary inner");
 uint64_t attachment=none;const auto port=range(source,port_group);
 for(uint64_t k=0;k<port.outgoing_count;++k){if(!w.take())return false;const auto id=source.outgoing[port.outgoing_begin+k];if(source.edges[id].child==request.root)attachment=id;}
 if(attachment==none)return w.unsupported(request.root,"four-block root is not an actual captured-port alternative");
 const uint64_t selected[2]{request.nested_edge,request.second_nested_edge};
 const auto e0=source.edges[selected[0]],e1=source.edges[selected[1]];
 if(e0.child>=active_nodes||e1.child>=active_nodes||e0.child==e1.child||e0.child==request.root||e1.child==request.root||
   (e0.parent==e1.parent&&e0.clade==e1.clade))return w.unsupported(request.root,"four-block skeleton repeats a connector or group");
 const uint64_t source_nodes[3]{request.root,e0.child,e1.child};uint64_t indegree[3]{};
 for(unsigned k=0;k<3;++k){if(!w.take())return false;const auto& n=nodes[size_t(source_nodes[k])];
  if(n.kind!=node_kind::inner||n.group_count!=2)return w.unsupported(source_nodes[k],"four-block skeleton connectors must be binary inner");}
 for(const auto edge:selected){if(!w.take())return false;const auto& e=source.edges[edge];unsigned pi=3,ci=3;
  for(unsigned k=0;k<3;++k){if(source_nodes[k]==e.parent)pi=k;if(source_nodes[k]==e.child)ci=k;}
  if(pi==3||ci==3||pi==ci)return w.unsupported(edge,"four-block skeleton is disconnected");++indegree[ci];}
 if(indegree[0]||indegree[1]!=1||indegree[2]!=1)return w.unsupported(request.root,"four-block selected edges do not form a rooted skeleton");
 family blocks[4]{};uint64_t anchors[3]{},block_count{},anchor_count{};unsigned visited{},used_edges{};
 const auto visit=[&](auto&& self,uint64_t id) noexcept -> bool {
  if(!w.take())return false;unsigned index=3;for(unsigned k=0;k<3;++k)if(source_nodes[k]==id)index=k;
  if(index==3||(visited&(1u<<index)))return w.unsupported(id,"four-block skeleton repeats a reached connector");visited|=1u<<index;
  const auto& n=nodes[size_t(id)];
  for(uint64_t k=0;k<2;++k){if(!w.take())return false;const auto group=n.group_begin+k;unsigned expansion=2;
   for(unsigned j=0;j<2;++j){const auto& e=source.edges[selected[j]];if(e.parent==id&&e.clade==groups[size_t(group)].clade)expansion=j;}
   if(expansion<2){used_edges|=1u<<expansion;if(!self(self,source.edges[selected[expansion]].child))return false;}
   else{if(block_count==4||!groups[size_t(group)].leaves.count)return w.unsupported(id,"four-block skeleton has invalid terminal families");
    blocks[block_count]={false,group,groups[size_t(group)].leaves};plan.blocks[block_count++]={id,groups[size_t(group)].clade};}
  }
  if(anchor_count==3)return w.unsupported(id,"four-block skeleton has extra connectors");anchors[anchor_count++]=id;return true;
 };
 if(!visit(visit,request.root))return false;
 if(visited!=7||used_edges!=3||block_count!=4||anchor_count!=3||anchors[2]!=request.root)
  return w.unsupported(request.root,"four-block skeleton does not close exactly four families");
 set_usage usage{report.set_node_visits,report.set_ns};leaf_set_handle whole=blocks[0].leaves;
 for(unsigned k=1;k<4;++k){bool overlap{};leaf_set_handle next{};
  if(!w.take(2)||!usage.invoke(sets,[&]() noexcept {return sets.unite(whole,blocks[k].leaves,next,overlap,w.problem);},w))return false;
  if(overlap)return w.unsupported(request.root,"four-block terminal families overlap");whole=next;}
 if(whole.id!=nodes[size_t(request.root)].leaves.id)return w.unsupported(request.root,"four-block families do not cover the exact old root clade");
 native_grammar_four_block_form form{};if(!native_grammar_four_block_topology(request.topology,form,w.problem))return false;
 plan.connector_count=3;plan.block_count=4;plan.output_nodes=active_nodes;plan.port_added=port_added;plan.rn=nodes[size_t(request.root)];plan.un=nodes[size_t(anchors[0])];plan.old_inner=anchors[0];report.old_inner=anchors[0];
 if(active_nodes>limits.max_nodes||active_nodes>max_nodes||active_edges>limits.max_edges||active_edges>max_edges)return w.output_limit(active_nodes);
 const auto edge_bound=limits.max_edges<max_edges?limits.max_edges:max_edges;
 for(unsigned i=0;i<3;++i){if(!w.take())return false;auto& connector=plan.connectors[i];connector.anchor=anchors[i];connector.origin=nodes[size_t(anchors[i])].origin;
  uint64_t child_states[2]{};
  for(unsigned k=0;k<2;++k){const auto token=form.children[i][k];if(token>=4+i)return w.invalid(token,"four-block topology child order invalid");
   if(token<4)connector.children[k]=blocks[token];else{const auto& child=plan.connectors[token-4];connector.children[k]={true,child.node,child.leaves};child_states[k]=child.anchor;}}
  bool overlap{};if(!w.take(2)||!usage.invoke(sets,[&]() noexcept {return sets.unite(connector.children[0].leaves,connector.children[1].leaves,connector.leaves,overlap,w.problem);},w))return false;
  if(overlap)return w.invalid(i,"four-block topology reuses a terminal family");
  if(!find(connector.origin,connector.children[0].leaves,connector.children[1].leaves,connector.node,w))return false;connector.reused=connector.node!=none;
  if(i==0)report.reused_inner=connector.reused;if(i==2)report.reused_root=connector.reused;
  if(connector.reused){
   if(connector.node<base_nodes&&forbidden[size_t(connector.node)])return w.unsupported(connector.node,"four-block reused connector would create an exterior cycle");
   if(!sufficient(source,connector.node,connector.children[0],w)||!sufficient(source,connector.node,connector.children[1],w))return false;
  }else{
   connector.node=plan.output_nodes;if(!w.add(plan.output_nodes,1))return false;
   if(plan.output_nodes>limits.max_nodes||plan.output_nodes>max_nodes)return w.output_limit(plan.output_nodes);
   for(unsigned k=0;k<2;++k){if(!w.take())return false;const auto group=nodes[size_t(anchors[i])].group_begin+k;const auto provenance=source.outgoing[range(source,group).outgoing_begin];
    if(!append(source,connector.children[k],connector.node,anchors[i],k,child_states[k],provenance,plan.added,edge_bound-active_edges,w))return false;}
  }
 }
 plan.inner=plan.connectors[0].node;plan.root=plan.connectors[2].node;plan.joined=plan.connectors[0].leaves;report.inner=plan.inner;report.root=plan.root;
 report.reused_inner=plan.connectors[0].reused;report.reused_root=plan.connectors[2].reused;
 if(plan.connectors[2].leaves.id!=whole.id)return w.invalid(request.root,"four-block proposed root changes leaf coverage");
 uint64_t existing=none;for(uint64_t k=0;k<port.outgoing_count;++k){if(!w.take())return false;const auto edge=source.outgoing[port.outgoing_begin+k];if(source.edges[edge].child==plan.root)existing=edge;}
 if(existing==none){if(plan.added.size()>=edge_bound-active_edges)return w.output_limit(active_edges+plan.added.size()+1);
  report.attachment_edge=active_edges+plan.added.size();if(!plan.added.push({parent,plan.root,clade,parent,request.root,attachment,0,0},w.problem))return false;++plan.port_added;
 }else report.attachment_edge=existing;
 const auto id_start=[&](int64_t maximum,uint64_t count,int64_t& first) noexcept {
  const uint64_t available=maximum<0?(uint64_t{1}<<63):uint64_t(INT64_MAX-maximum);
  if(count>available)return w.unsupported(count,"four-block physical IDs exhausted");first=count?maximum+1:0;return true;};
 if(!id_start(max_node_id,plan.output_nodes-active_nodes,plan.node_id)||!id_start(max_edge_id,plan.added.size(),plan.edge_id))return false;
 publish_plan(plan,report);return true;
}
native_grammar_patch_preparation::~native_grammar_patch_preparation(){reset();}
void native_grammar_patch_preparation::reset() noexcept {
 if(revision_!=none)++revision_;if(state_){state_->~state();memory_->deallocate(state_);}state_=nullptr;memory_=nullptr;
}
bool native_grammar_patch_preparation::usable() const noexcept {return state_&&state_->metrics.prepared;}
bool native_grammar_patch_preparation::is_for(const graph& source) const noexcept {return usable()&&state_->current==&source;}
bool native_grammar_patch_preparation::is_pending_for(const graph& previous,const graph& candidate,uint64_t revision) const noexcept {
 return usable()&&revision==revision_&&state_->pending.complete&&state_->pending.previous==&previous&&state_->pending.candidate==&candidate;
}
native_grammar_patch_pending_view native_grammar_patch_preparation::pending_view() const noexcept {return usable()?state_->pending:native_grammar_patch_pending_view{};}
bool native_grammar_patch_preparation::is_trial_for(const graph& source,uint64_t revision) const noexcept {
 if(!is_for(source)||revision!=revision_||!state_->trial.complete)return false;const auto& s=*state_;const auto& view=s.trial;
 return view.preparation==this&&view.current==&source&&view.base==s.base&&view.current_memory==s.current_memory&&
  view.generation==s.metrics.generation&&view.revision==revision&&view.current_nodes==s.active_nodes&&view.current_edges==s.active_edges&&
  source.finalized&&source.memory==s.current_memory&&source.nodes.size()==s.active_nodes&&source.edges.size()==s.active_edges&&source.root==s.base->root;
}
native_grammar_patch_trial_view native_grammar_patch_preparation::trial_view() const noexcept {
 return usable()&&is_trial_for(*state_->current,revision_)?state_->trial:native_grammar_patch_trial_view{};
}
void native_grammar_patch_preparation::discard() noexcept {if(revision_!=none)++revision_;if(usable())state_->truncate();}
bool native_grammar_patch_preparation::inspect(native_grammar_patch_preparation_report& out,error& problem) const noexcept {
 if(!state_)return fail(problem,errc::invalid_graph,0,"prepared grammar owner is unavailable");out=state_->metrics;out.pending=state_->pending.complete;out.trial=state_->trial.complete;
 out.owner_current_bytes=memory_->current();out.owner_peak_bytes=memory_->peak();return true;
}
bool native_grammar_patch_preparation::adopt(const graph& candidate,error& problem) noexcept {
 if(!usable()||!state_->pending.complete||state_->pending.candidate!=&candidate||!candidate.finalized||
   candidate.memory!=state_->pending_memory||candidate.nodes.size()!=state_->nodes.size()||candidate.edges.size()!=state_->pending_edges||candidate.root!=state_->base->root)
  return fail(problem,errc::invalid_graph,0,"prepared grammar adoption needs the exact pending output");
 auto& s=*state_;s.current=&candidate;s.current_memory=candidate.memory;s.active_nodes=s.nodes.size();s.active_groups=s.groups.size();s.active_edges=candidate.edges.size();
 for(uint64_t k=0;k<s.pending_group_count;++k)s.groups[size_t(s.pending_group_ids[k])]=s.pending_groups[k];
 const auto group_copies=s.pending_group_count*sizeof(prepared_group);memory_->note_copy(group_copies);
 if(s.metrics.copy_bytes!=none&&!checked_add(s.metrics.copy_bytes,group_copies,s.metrics.copy_bytes))s.metrics.copy_bytes=none;s.pending_group_count=0;
 s.port_added=s.pending_port_added;s.max_node_id=s.pending_node_id;s.max_edge_id=s.pending_edge_id;
 ++s.metrics.generation;++s.metrics.adoptions;s.metrics.nodes=s.active_nodes;s.metrics.edges=s.active_edges;s.pending={};s.trial={};return true;
}
bool native_grammar_patch_preparation::initialize(const graph& base_source,uint64_t parent,uint64_t clade,memory_budget& owner,
 memory_budget& query,native_grammar_patch_preparation_limits limits,native_grammar_patch_preparation_report& report,error& problem,ogi::stop_token stop) noexcept {
 return initialize_impl(base_source,parent,clade,owner,query,limits,report,problem,stop,false);
}
bool native_grammar_patch_preparation::rebind_port(const graph& source,uint64_t parent,uint64_t clade,memory_budget& query,
 native_grammar_patch_preparation_report& report,error& problem,ogi::stop_token stop,uint64_t max_call_work) noexcept {
 if(!usable()||state_->base!=&source||state_->current!=&source||state_->metrics.adoptions||state_->pending.complete||state_->trial.complete||
   revision_==none||!finite(query.limit())||&query==memory_||&query==source.memory)
  return fail(problem,errc::invalid_graph,0,"grammar rebind needs exact unadopted Base, distinct query and no leases");
 auto& s=*state_;problem={};const auto began=clock_ns(),oc=memory_->tracked_copy_bytes(),qc=query.tracked_copy_bytes();
 uint64_t work{};native_grammar_patch_stop reason{};bool cancelled{};const auto remaining=s.limits.max_work-s.metrics.work;
 meter w{work,max_call_work<remaining?max_call_work:remaining,reason,cancelled,problem,stop};
 const bool okay=[&]() noexcept {
  if(s.metrics.attempts==s.limits.max_attempts){reason=native_grammar_patch_stop::work_limit;
   return fail(problem,errc::resource_limit,s.metrics.attempts,"prepared grammar attempt cap exhausted");}
  ++s.metrics.attempts;++s.metrics.rebind_attempts;if(!s.frame(source,w))return false;
  if(parent>=s.active_nodes||parent==source.root||s.nodes[size_t(parent)].kind!=node_kind::inner)
   return w.unsupported(parent,"grammar rebind requires a proper inner port parent");
  uint64_t port=none;const auto& n=s.nodes[size_t(parent)];
  for(uint64_t k=0;k<n.group_count;++k){if(!w.take())return false;const auto group=n.group_begin+k;if(s.groups[size_t(group)].clade==clade)port=group;}
  if(port==none||s.groups[size_t(port)].leaves.count>=s.nodes[size_t(source.root)].leaves.count)
   return w.unsupported(parent,"grammar rebind port must be actual and exclude some Source taxa");
  buffer<uint8_t> forbidden{query,true};buffer<uint64_t> ancestors{query,true};
  if(!w.take(s.active_nodes)||!forbidden.resize(size_t(s.active_nodes),problem)||!ancestors.push(parent,problem))return false;
  forbidden[size_t(parent)]=1;
  for(size_t head=0;head<ancestors.size();++head){if(!w.take())return false;const auto& node=source.nodes[ancestors[head]];
   for(uint64_t k=0;k<node.incoming_count;++k){if(!w.take())return false;const auto ancestor=source.edges[source.incoming[node.incoming_begin+k]].parent;
    if(!forbidden[size_t(ancestor)]){forbidden[size_t(ancestor)]=1;if(!ancestors.push(ancestor,problem))return false;}}}
  // Charge and finish all fallible work before replacing the old port binding.
  if(!w.take(s.active_nodes))return false;
  for(uint64_t id=0;id<s.active_nodes;++id)s.forbidden[size_t(id)]=forbidden[size_t(id)];memory_->note_copy(s.active_nodes);
  s.parent=parent;s.clade=clade;s.port_group=port;++revision_;++s.metrics.rebind_successes;return true;
 }();
 if(!okay&&reason==native_grammar_patch_stop::none)reason=problem.code==errc::resource_limit?native_grammar_patch_stop::memory_limit:native_grammar_patch_stop::invalid;
 s.metrics.work+=work;s.metrics.rebind_work+=work;s.metrics.stop=reason;s.metrics.cancelled|=cancelled;
 const auto record=[](uint64_t& total,uint64_t value) noexcept {if(total==none||value==none||!checked_add(total,value,total))total=none;};
 const auto owner_copies=memory_->tracked_copy_bytes(),query_copies=query.tracked_copy_bytes();uint64_t copied{};
 if(owner_copies==none||query_copies==none||owner_copies<oc||query_copies<qc||!checked_add(owner_copies-oc,query_copies-qc,copied))copied=none;
 record(s.metrics.copy_bytes,copied);record(s.metrics.total_ns,clock_ns()-began);
 s.metrics.owner_current_bytes=memory_->current();s.metrics.owner_peak_bytes=memory_->peak();report=s.metrics;return okay;
}
bool native_grammar_patch_preparation::initialize_impl(const graph& base_source,uint64_t parent,uint64_t clade,memory_budget& owner,
 memory_budget& query,native_grammar_patch_preparation_limits limits,native_grammar_patch_preparation_report& report,error& problem,ogi::stop_token stop,bool shared_query) noexcept {
 if(state_||revision_==none||!finite(limits.max_nodes)||!finite(limits.max_edges)||!finite(limits.max_work)||!finite(limits.max_attempts)||
   !finite(owner.limit())||!finite(query.limit())||(&owner==&query&&!shared_query)||&owner==base_source.memory||&query==base_source.memory)
  return fail(problem,errc::invalid_graph,0,"prepared grammar initialization needs a fresh owner and finite distinct providers");
 ++revision_;report={};report.attempted=true;problem={};const auto began=clock_ns(),oc=owner.tracked_copy_bytes(),qc=query.tracked_copy_bytes();
 void* allocation=owner.allocate(sizeof(state),problem);if(!allocation){report.stop=native_grammar_patch_stop::memory_limit;
  report.total_ns=clock_ns()-began;report.owner_current_bytes=owner.current();report.owner_peak_bytes=owner.peak();return false;}
 memory_=&owner;state_=::new(allocation)state{owner};auto& s=*state_;s.base=s.current=&base_source;s.current_memory=base_source.memory;s.parent=parent;s.clade=clade;s.limits=limits;s.metrics.attempted=true;
 auto& m=s.metrics;meter w{m.work,limits.max_work,m.stop,m.cancelled,problem,stop};
 const bool okay=[&]() noexcept {
  if(!source_ready(base_source,query,limits.max_nodes,limits.max_edges,m.validation_ns,w))return false;
  if(parent>=base_source.nodes.size()||parent==base_source.root||base_source.nodes[parent].kind!=node_kind::inner)
   return w.unsupported(parent,"prepared grammar requires a proper inner port parent");
  shape d{query};set_usage usage{m.set_node_visits,m.set_ns};
  if(!s.pool.initialize(owner,storage_backend::chain,problem)||!s.sets.initialize(owner,s.pool,problem)||!prepare_shape(base_source,d,s.sets,usage,query,w)||!unique_keys(base_source,d,w))return false;
  uint64_t port_group=none;
  for(auto g=d.offsets[size_t(parent)];g<d.offsets[size_t(parent+1)];++g){if(!w.take())return false;
   if(base_source.edges[base_source.outgoing[d.first[size_t(g)]]].clade==clade)port_group=g;}
  if(port_group==none||d.groups[size_t(port_group)].count>=d.nodes[size_t(base_source.root)].count)
   return w.unsupported(parent,"prepared grammar port must be actual and exclude some Source taxa");
  s.port_group=port_group;s.base_nodes=s.active_nodes=base_source.nodes.size();s.active_edges=base_source.edges.size();s.active_groups=d.groups.size();
  if(!w.take(s.active_nodes)||!s.nodes.resize(size_t(s.active_nodes),problem)||!s.forbidden.resize(size_t(s.active_nodes),problem)||
    !s.groups.resize(size_t(s.active_groups),problem)||!s.partitions.resize(size_t(s.active_groups),problem)||!s.ordered_base.resize(size_t(s.active_nodes),problem))return false;
  for(uint64_t id=0;id<s.active_nodes;++id){if(!w.take())return false;const auto first=d.offsets[size_t(id)],last=d.offsets[size_t(id+1)];
   s.nodes[size_t(id)]={base_source.nodes[id].kind,id,first,last-first,d.genome_hash[size_t(id)],d.nodes[size_t(id)]};s.ordered_base[size_t(id)]=d.node_order[size_t(id)];
   if(base_source.nodes[id].source_id>s.max_node_id)s.max_node_id=base_source.nodes[id].source_id;
   for(auto group=first;group<last;++group){if(!w.take())return false;const auto begin=d.first[size_t(group)];
    s.groups[size_t(group)]={id,base_source.edges[base_source.outgoing[begin]].clade,begin-base_source.nodes[id].outgoing_begin,d.last[size_t(group)]-begin,d.groups[size_t(group)]};
    s.partitions[size_t(group)]=d.groups[size_t(d.group_order[size_t(group)])].id;}
  }
  for(uint64_t id=0;id<base_source.edges.size();++id){if(!w.take())return false;if(base_source.edges[id].source_id>s.max_edge_id)s.max_edge_id=base_source.edges[id].source_id;}
  buffer<uint64_t> ancestors{query,true};if(!ancestors.push(parent,problem))return false;s.forbidden[size_t(parent)]=1;
  for(size_t head=0;head<ancestors.size();++head){if(!w.take())return false;const auto& n=base_source.nodes[ancestors[head]];
   for(uint64_t k=0;k<n.incoming_count;++k){if(!w.take())return false;const auto ancestor=base_source.edges[base_source.incoming[n.incoming_begin+k]].parent;
    if(!s.forbidden[size_t(ancestor)]){s.forbidden[size_t(ancestor)]=1;if(!ancestors.push(ancestor,problem))return false;}}}
  m.prepared=true;m.generation=1;m.nodes=s.active_nodes;m.edges=s.active_edges;return true;
 }();
 m.initialization_work=m.work;m.total_ns=clock_ns()-began;m.owner_current_bytes=owner.current();m.owner_peak_bytes=owner.peak();
 const auto owner_copies=owner.tracked_copy_bytes(),query_copies=query.tracked_copy_bytes();uint64_t copied{};
 m.copy_bytes=owner_copies==none||query_copies==none||owner_copies<oc||query_copies<qc||
  !checked_add(owner_copies-oc,&owner==&query?0:query_copies-qc,copied)?none:copied;
 if(!okay&&m.stop==native_grammar_patch_stop::none)m.stop=problem.code==errc::resource_limit?native_grammar_patch_stop::memory_limit:native_grammar_patch_stop::invalid;
 report=m;return okay;
}
bool native_grammar_patch_preparation::preflight(const graph& source,native_grammar_patch_request request,memory_budget& query,
 native_grammar_patch_preflight_report& report,error& problem,ogi::stop_token stop,uint64_t max_call_work) noexcept {
 return classify(source,request,query,report,problem,stop,max_call_work,false);
}
bool native_grammar_patch_preparation::describe_trial(const graph& source,native_grammar_patch_request request,memory_budget& query,
 native_grammar_patch_preflight_report& report,error& problem,ogi::stop_token stop,uint64_t max_call_work) noexcept {
 return classify(source,request,query,report,problem,stop,max_call_work,true);
}
bool native_grammar_patch_preparation::catalogue_roots(const graph& source,memory_budget& owner,memory_budget& query,
 native_grammar_patch_catalogue_limits limits,buffer<native_grammar_patch_request>& output,native_grammar_patch_catalogue_report& report,
 error& problem,ogi::stop_token stop,uint64_t max_call_work) noexcept {
 return catalogue(source,nullptr,0,true,false,owner,query,limits,output,report,problem,stop,max_call_work);
}
bool native_grammar_patch_preparation::catalogue_donors(const graph& source,const uint64_t* seeds,size_t count,memory_budget& owner,memory_budget& query,
 native_grammar_patch_catalogue_limits limits,buffer<native_grammar_patch_request>& output,native_grammar_patch_catalogue_report& report,
 error& problem,ogi::stop_token stop,uint64_t max_call_work) noexcept {
 return catalogue(source,seeds,count,false,false,owner,query,limits,output,report,problem,stop,max_call_work);
}
bool native_grammar_patch_preparation::catalogue_fragments(const graph& source,const uint64_t* seeds,size_t count,memory_budget& owner,memory_budget& query,
 native_grammar_patch_catalogue_limits limits,buffer<native_grammar_patch_request>& output,native_grammar_patch_catalogue_report& report,
 error& problem,ogi::stop_token stop,uint64_t max_call_work) noexcept {
 return catalogue(source,seeds,count,false,true,owner,query,limits,output,report,problem,stop,max_call_work);
}
bool native_grammar_patch_preparation::catalogue(const graph& source,const uint64_t* seeds,size_t count,bool roots,bool fragments,
 memory_budget& owner,memory_budget& query,native_grammar_patch_catalogue_limits limits,buffer<native_grammar_patch_request>& output,
 native_grammar_patch_catalogue_report& report,error& problem,ogi::stop_token stop,uint64_t max_call_work) noexcept {
 if(!usable()||!is_for(source)||state_->pending.complete||revision_==none||!finite(owner.limit())||!finite(query.limit())||
   &owner==&query||&owner==memory_||&query==memory_||&owner==source.memory||&query==source.memory||&owner==state_->base->memory||&query==state_->base->memory||
   !limits.max_families||limits.max_families>256||!limits.max_requests||limits.max_requests>256||(!roots&&(!seeds||!count||count>4))||
   (limits.family_order!=native_grammar_patch_family_order::balanced&&limits.family_order!=native_grammar_patch_family_order::diverse)||
   (fragments&&(limits.max_requests<3||!limits.max_fragment_pairs||limits.max_fragment_pairs>32640)))
  return fail(problem,errc::invalid_graph,0,"grammar catalogue needs an exact current frame, bounded inputs and distinct finite providers");
 ++revision_;auto& s=*state_;s.trial={};report={};problem={};report.attempted=true;report.generation=s.metrics.generation;report.revision=revision_;report.seeds=count;report.query_entry_bytes=query.current();
 const auto began=clock_ns(),pc=memory_->tracked_copy_bytes(),qc=query.tracked_copy_bytes(),oc=owner.tracked_copy_bytes();
 const auto remaining=s.limits.max_work-s.metrics.work,allowance=max_call_work<remaining?max_call_work:remaining;
 meter w{report.work,allowance,report.stop,report.cancelled,problem,stop};
 const bool okay=[&]() noexcept {
  if(s.metrics.attempts==s.limits.max_attempts){report.stop=native_grammar_patch_stop::work_limit;return fail(problem,errc::resource_limit,s.metrics.attempts,"prepared grammar attempt cap exhausted");}
  ++s.metrics.attempts;++s.metrics.catalogue_attempts;if(!s.frame(source,w))return false;
  buffer<native_grammar_patch_request> result{owner};if(!w.take(limits.max_requests)||!result.reserve(size_t(limits.max_requests),problem))return false;
  const auto emit=[&](native_grammar_patch_request request) noexcept {
   if(!w.take(sizeof(request)))return false;report.copy_bytes+=sizeof(request);if(!result.push(request,problem))return false;report.requests=result.size();return true;};
  const auto request_for=[&](uint64_t root,uint64_t a,uint64_t b) noexcept {
   native_grammar_patch_request request{};request.parent=s.parent;request.clade=s.clade;request.root=root;request.kind=native_grammar_patch_kind::donor_join;
   request.donors[0]={s.groups[size_t(a)].parent,s.groups[size_t(a)].clade};request.donors[1]={s.groups[size_t(b)].parent,s.groups[size_t(b)].clade};return request;};
  if(roots){
   for(uint64_t id=0;id<s.active_nodes;++id){if(!w.take())return false;const auto& n=s.nodes[size_t(id)];
    if(n.kind!=node_kind::inner||n.group_count!=2||n.leaves.id!=s.groups[size_t(s.port_group)].leaves.id)continue;
    uint64_t attachment=none;const auto port=s.range(source,s.port_group);
    for(uint64_t k=0;k<port.outgoing_count;++k){if(!w.take())return false;const auto edge=source.outgoing[port.outgoing_begin+k];if(source.edges[edge].child==id)attachment=edge;}
    if(attachment==none)continue;++report.roots;
    if(result.size()==limits.max_requests){report.request_truncated=true;continue;}
    if(!emit(request_for(id,n.group_begin,n.group_begin+1)))return false;
   }
  }else{
   for(size_t k=0;k<count;++k){uint64_t attachment{};if(!s.attached_binary(source,seeds[k],attachment,w))return false;
    for(size_t j=0;j<k;++j){if(!w.take())return false;if(seeds[j]==seeds[k])return w.invalid(seeds[k],"grammar donor seeds are duplicated");}}
   report.roots=count;const auto region=s.groups[size_t(s.port_group)].leaves;
   struct donor {uint64_t group{},balance{};};buffer<donor> families{query,true};buffer<uint8_t> reached{query,true};buffer<uint64_t> queue{query,true};
   if(!w.take(s.active_nodes)||!w.take(limits.max_families)||!families.reserve(size_t(limits.max_families),problem)||!reached.resize(size_t(s.active_nodes),problem))return false;
   for(size_t k=0;k<count;++k){if(!w.take(sizeof(uint64_t))||!queue.push(seeds[k],problem))return false;report.copy_bytes+=sizeof(uint64_t);reached[size_t(seeds[k])]=1;}
   const auto before=[&](donor a,donor b) noexcept {
    if(a.balance!=b.balance)return a.balance>b.balance;const auto& x=s.groups[size_t(a.group)];const auto& y=s.groups[size_t(b.group)];
    return x.parent!=y.parent?x.parent<y.parent:x.clade<y.clade;};
   const auto same=[&](uint64_t a,uint64_t b,bool& equal) noexcept {
    equal=false;if(!w.take())return false;if(s.groups[size_t(a)].leaves.id!=s.groups[size_t(b)].leaves.id)return true;
    const auto x=s.range(source,a),y=s.range(source,b);if(x.outgoing_count!=y.outgoing_count)return true;
    for(uint64_t i=0;i<x.outgoing_count;++i){if(!w.take())return false;const auto child=source.edges[source.outgoing[x.outgoing_begin+i]].child;bool found{};
     for(uint64_t j=0;j<y.outgoing_count;++j){if(!w.take())return false;if(source.edges[source.outgoing[y.outgoing_begin+j]].child==child){found=true;break;}}
     if(!found)return true;
    }equal=true;return true;};
   const auto retain=[&](uint64_t group) noexcept {
    const auto leaves=s.groups[size_t(group)].leaves;if(!leaves.count||leaves.count>=region.count)return true;
    const auto other=region.count-leaves.count;const donor candidate{group,leaves.count<other?leaves.count:other};size_t replace=families.size();
    for(size_t k=0;k<families.size();++k){bool equal{};if(!same(group,families[k].group,equal))return false;
     if(equal){++report.duplicate_hits;if(!w.take())return false;
      if(limits.family_order==native_grammar_patch_family_order::diverse||!before(candidate,families[k]))return true;replace=k;break;}}
    if(limits.family_order==native_grammar_patch_family_order::diverse){
     if(families.size()==limits.max_families){report.family_truncated=true;return true;}
     if(!w.take(sizeof(donor))||!families.push(candidate,problem))return false;report.copy_bytes+=sizeof(donor);report.families=families.size();return true;
    }
    if(replace==families.size()&&families.size()==limits.max_families){report.family_truncated=true;if(!w.take())return false;
     if(!before(candidate,families[families.size()-1]))return true;replace=families.size()-1;}
    if(replace<families.size()){
     for(size_t k=replace+1;k<families.size();++k){if(!w.take(sizeof(donor)))return false;families[k-1]=families[k];report.copy_bytes+=sizeof(donor);}families.pop();
    }
    if(!w.take(sizeof(donor))||!families.push(candidate,problem))return false;report.copy_bytes+=sizeof(donor);
    for(size_t k=families.size()-1;k;--k){if(!w.take())return false;if(!before(families[k],families[k-1]))break;
     if(!w.take(3*sizeof(donor)))return false;const auto previous=families[k-1];families[k-1]=families[k];families[k]=previous;report.copy_bytes+=3*sizeof(donor);}
    report.families=families.size();return true;
   };
   for(size_t head=0;head<queue.size();++head){if(!w.take())return false;const auto id=queue[head];++report.visited_nodes;const auto& n=s.nodes[size_t(id)];
    for(uint64_t k=0;k<n.group_count;++k){if(!w.take())return false;const auto group=n.group_begin+k;++report.visited_groups;
     if(!retain(group))return false;const auto range=s.range(source,group);
     for(uint64_t j=0;j<range.outgoing_count;++j){if(!w.take())return false;const auto child=source.edges[source.outgoing[range.outgoing_begin+j]].child;
      if(!reached[size_t(child)]){if(!w.take(sizeof(uint64_t))||!queue.push(child,problem))return false;report.copy_bytes+=sizeof(uint64_t);reached[size_t(child)]=1;}}
    }
   }
   if(!fragments){
    set_usage usage{report.set_node_visits,report.set_ns};
    for(size_t i=0;i<families.size();++i)for(size_t j=i+1;j<families.size();++j){if(!w.take())return false;++report.pairs;
     const auto a=families[i].group,b=families[j].group;const auto left=s.groups[size_t(a)].leaves,right=s.groups[size_t(b)].leaves;
     if(left.count>region.count||right.count!=region.count-left.count)continue;
     leaf_set_handle joined{};bool overlap{};if(!w.take(2)||!usage.invoke(s.sets,[&]() noexcept {return s.sets.unite(left,right,joined,overlap,problem);},w))return false;
     if(overlap||joined.id!=region.id)continue;++report.compatible_pairs;
     if(result.size()==limits.max_requests){report.request_truncated=true;continue;}if(!emit(request_for(seeds[0],a,b)))return false;
    }
   }else{
    // A bounded count/fingerprint index proposes complements without interning
    // speculative sets. Every hash match is verified by exact sorted cursors.
    buffer<uint64_t> fingerprints{query,true},index{query,true};const auto n=families.size();
    if(!w.take(n*2)||!fingerprints.resize(n,problem)||!index.resize(n,problem))return false;
    const auto fingerprint=[&](leaf_set_handle set,uint64_t& value) noexcept {
     value=0;auto cursor=s.sets.begin(set);uint64_t rank{},members{};
     for(;;){if(!w.take())return false;if(!s.sets.next(cursor,rank))break;value^=hash_step(1469598103934665603ULL,rank);++members;}
     return members==set.count||w.invalid(members,"fragment catalogue set count changed");
    };
    uint64_t region_fingerprint{};if(!fingerprint(region,region_fingerprint))return false;
    for(size_t i=0;i<n;++i){if(!fingerprint(s.groups[size_t(families[i].group)].leaves,fingerprints[i])||!w.take(2*sizeof(uint64_t)))return false;
     index[i]=i;report.copy_bytes+=2*sizeof(uint64_t);}
    const auto key_before=[&](uint64_t a,uint64_t b) noexcept {
     const auto ac=s.groups[size_t(families[size_t(a)].group)].leaves.count,bc=s.groups[size_t(families[size_t(b)].group)].leaves.count;
     return ac!=bc?ac<bc:fingerprints[size_t(a)]!=fingerprints[size_t(b)]?fingerprints[size_t(a)]<fingerprints[size_t(b)]:a<b;
    };
    for(size_t i=1;i<n;++i){if(!w.take())return false;const auto value=index[i];size_t j=i;
     for(;j;--j){if(!w.take())return false;if(!key_before(value,index[j-1]))break;
      if(!w.take(sizeof(uint64_t)))return false;index[j]=index[j-1];report.copy_bytes+=sizeof(uint64_t);}
     if(!w.take(sizeof(uint64_t)))return false;index[j]=value;report.copy_bytes+=sizeof(uint64_t);
    }
    const auto exact_cover=[&](leaf_set_handle a,leaf_set_handle b,leaf_set_handle c,bool& equal) noexcept {
     equal=false;leaf_set_cursor cursors[3]{s.sets.begin(a),s.sets.begin(b),s.sets.begin(c)};auto whole=s.sets.begin(region);
     uint64_t values[3]{};bool live[3]{};
     for(uint64_t k=0;k<3;++k){if(!w.take())return false;live[k]=s.sets.next(cursors[k],values[k]);}
     for(;;){uint64_t expected{};if(!w.take())return false;const bool remaining=s.sets.next(whole,expected);
      if(!remaining){equal=!live[0]&&!live[1]&&!live[2];return true;}
      uint64_t chosen=3;
      for(uint64_t k=0;k<3;++k){if(!w.take())return false;if(live[k]&&(chosen==3||values[k]<values[chosen]))chosen=k;}
      if(chosen==3||values[chosen]!=expected)return true;
      for(uint64_t k=0;k<3;++k){if(!w.take())return false;if(k!=chosen&&live[k]&&values[k]==expected)return true;}
      if(!w.take())return false;live[chosen]=s.sets.next(cursors[chosen],values[chosen]);
     }
    };
    const auto request_cap=limits.max_requests/3*3;
    for(size_t i=0;i<n&&!report.pair_truncated;++i)for(size_t j=i+1;j<n;++j){
     if(report.pairs==limits.max_fragment_pairs){report.pair_truncated=true;break;}
     if(!w.take())return false;++report.pairs;const auto a=families[i].group,b=families[j].group;
     const auto left=s.groups[size_t(a)].leaves,right=s.groups[size_t(b)].leaves;
     if(left.count>=region.count||right.count>=region.count-left.count)continue;
     const auto wanted_count=region.count-left.count-right.count,wanted_hash=region_fingerprint^fingerprints[i]^fingerprints[j];size_t first{},last=n;
     while(first<last){if(!w.take())return false;const auto middle=first+(last-first)/2,ordinal=size_t(index[middle]);
      const auto count=s.groups[size_t(families[ordinal].group)].leaves.count,hash=fingerprints[ordinal];
      if(count<wanted_count||(count==wanted_count&&hash<wanted_hash))first=middle+1;else last=middle;}
     bool compatible_pair{};
     for(size_t k=first;k<n;++k){if(!w.take())return false;const auto ordinal=size_t(index[k]);const auto group=families[ordinal].group;
      const auto leaves=s.groups[size_t(group)].leaves;if(leaves.count!=wanted_count||fingerprints[ordinal]!=wanted_hash)break;if(ordinal<=j)continue;
      ++report.fingerprint_matches;++report.exact_cover_checks;bool equal{};if(!exact_cover(left,right,leaves,equal))return false;if(!equal)continue;
      ++report.fragment_triples;if(!compatible_pair){++report.compatible_pairs;compatible_pair=true;}
      if(result.size()==request_cap){report.request_truncated=true;continue;}
      for(uint64_t form=0;form<3;++form){auto request=request_for(seeds[0],a,b);request.kind=native_grammar_patch_kind::donor_fragment;
       request.donors[2]={s.groups[size_t(group)].parent,s.groups[size_t(group)].clade};request.topology=form;if(!emit(request))return false;}
     }
    }
   }
  }
  if(!w.take(0))return false;output=static_cast<buffer<native_grammar_patch_request>&&>(result);report.completed=true;return true;
 }();
 if(!okay&&report.stop==native_grammar_patch_stop::none)report.stop=problem.code==errc::resource_limit?native_grammar_patch_stop::memory_limit:native_grammar_patch_stop::invalid;
 const auto prep_copies=memory_->tracked_copy_bytes(),query_copies=query.tracked_copy_bytes(),output_copies=owner.tracked_copy_bytes();uint64_t copied{};
 report.copy_bytes=prep_copies==none||query_copies==none||output_copies==none||prep_copies<pc||query_copies<qc||output_copies<oc||
  !checked_add(report.copy_bytes,prep_copies-pc,copied)||!checked_add(copied,query_copies-qc,copied)||!checked_add(copied,output_copies-oc,copied)?none:copied;
 report.total_ns=clock_ns()-began;report.owner_current_bytes=memory_->current();report.owner_peak_bytes=memory_->peak();
 report.query_exit_bytes=query.current();report.query_peak_bytes=query.peak();report.output_current_bytes=owner.current();report.output_peak_bytes=owner.peak();s.record_call(report,false,false,true);return okay;
}
bool native_grammar_patch_preparation::classify(const graph& source,native_grammar_patch_request request,memory_budget& query,
 native_grammar_patch_preflight_report& report,error& problem,ogi::stop_token stop,uint64_t max_call_work,bool describe_trial) noexcept {
 if(!usable()||!is_for(source)||state_->pending.complete||revision_==none||!finite(query.limit())||
   &query==memory_||&query==source.memory||&query==state_->base->memory||
   !request_shape_valid(request))
  return fail(problem,errc::invalid_graph,0,"grammar preflight needs its exact current frame, distinct query and no pending lease");
 ++revision_;auto& s=*state_;s.trial={};report={};problem={};report.attempted=true;report.generation=s.metrics.generation;report.revision=revision_;
 report.nodes=s.active_nodes;report.edges=s.active_edges;report.query_entry_bytes=query.current();
 const auto began=clock_ns(),qc=query.tracked_copy_bytes(),oc=memory_->tracked_copy_bytes();
 native_grammar_patch_report structural{};structural.parent=request.parent;structural.clade=request.clade;structural.old_root=request.root;
 const auto remaining=s.limits.max_work-s.metrics.work,allowance=max_call_work<remaining?max_call_work:remaining;
 meter w{structural.work,allowance,structural.stop,structural.cancelled,problem,stop};
 const bool okay=[&]() noexcept {
  if(s.metrics.attempts==s.limits.max_attempts){structural.stop=native_grammar_patch_stop::work_limit;return fail(problem,errc::resource_limit,s.metrics.attempts,"prepared grammar attempt cap exhausted");}
  ++s.metrics.attempts;if(describe_trial)++s.metrics.trial_attempts;else ++s.metrics.preflight_attempts;state::structural_plan proposed{query};
  const bool planned=s.make_plan(source,request,s.limits.max_nodes,s.limits.max_edges,proposed,structural,w);
  report.reused_root=structural.reused_root;report.reused_inner=structural.reused_inner;report.root_action=structural.root_action;
  if(!planned){
   if(structural.stop!=native_grammar_patch_stop::unsupported||problem.code!=errc::unsupported)return false;
   report.decision=native_grammar_patch_decision::unsupported;report.rejection=problem;problem={};report.completed=true;
   if(describe_trial)++s.metrics.trial_unsupported;else ++s.metrics.preflight_unsupported;return true;
  }
  report.added_nodes=proposed.output_nodes-s.active_nodes;report.added_edges=proposed.added.size();
  report.connector_count=structural.connector_count;report.block_count=structural.block_count;
  for(uint64_t i=0;i<structural.connector_count;++i){report.connector_nodes[i]=structural.connector_nodes[i]<s.active_nodes?structural.connector_nodes[i]:none;
   report.connector_anchors[i]=structural.connector_anchors[i];report.connector_origins[i]=structural.connector_origins[i];report.connector_reused[i]=structural.connector_reused[i];report.connector_enlarged[i]=structural.connector_enlarged[i];}
  for(uint64_t i=0;i<structural.block_count;++i)report.blocks[i]=structural.blocks[i];
  report.root=proposed.root<s.active_nodes?proposed.root:none;report.inner=proposed.inner<s.active_nodes?proposed.inner:none;
  report.attachment_edge=structural.attachment_edge<s.active_edges?structural.attachment_edge:none;
  if(describe_trial&&!s.describe(source,request,proposed,this,revision_,structural,w))return false;
  if(proposed.added.empty()){report.decision=native_grammar_patch_decision::represented;if(describe_trial)++s.metrics.trial_represented;else ++s.metrics.preflight_represented;}
  else{report.decision=native_grammar_patch_decision::changed;if(describe_trial)++s.metrics.trial_changed;else ++s.metrics.preflight_changed;}
  report.completed=true;return true;
 }();
 report.work=structural.work;report.set_node_visits=structural.set_node_visits;report.set_ns=structural.set_ns;report.stop=structural.stop;report.cancelled=structural.cancelled;
 if(!okay&&report.stop==native_grammar_patch_stop::none)report.stop=problem.code==errc::resource_limit?native_grammar_patch_stop::memory_limit:native_grammar_patch_stop::invalid;
 const auto owner_copies=memory_->tracked_copy_bytes(),query_copies=query.tracked_copy_bytes();uint64_t copied{};
 report.copy_bytes=owner_copies==none||query_copies==none||owner_copies<oc||query_copies<qc||
  !checked_add(owner_copies-oc,query_copies-qc,copied)||!checked_add(copied,structural.copy_bytes,copied)?none:copied;
 report.total_ns=clock_ns()-began;report.owner_current_bytes=memory_->current();report.owner_peak_bytes=memory_->peak();
 report.query_exit_bytes=query.current();report.query_peak_bytes=query.peak();s.record_call(report,true,describe_trial);return okay;
}
bool native_grammar_patch_preparation::build(const graph& source,native_grammar_patch_request request,graph& output,const load_options& options,
 memory_budget& query,native_grammar_patch_report& report,error& problem,ogi::stop_token stop,uint64_t max_call_work) noexcept {
 return build_impl(source,request,output,options,query,report,problem,stop,max_call_work,false);
}
bool native_grammar_patch_preparation::build_impl(const graph& source,native_grammar_patch_request request,graph& output,const load_options& options,
 memory_budget& query,native_grammar_patch_report& report,error& problem,ogi::stop_token stop,uint64_t max_call_work,bool shared_query) noexcept {
 if(!usable()||!is_for(source)||state_->pending.complete||revision_==none||
   !configuration(source,output,options,query,state_->limits.max_nodes,state_->limits.max_edges,state_->limits.max_nodes,state_->limits.max_edges,state_->limits.max_work)||
   (&query==memory_&&!shared_query)||options.memory==memory_||&query==state_->base->memory||options.memory==state_->base->memory||
   !request_shape_valid(request))
  return fail(problem,errc::invalid_graph,0,"prepared grammar build needs its exact current generation, fresh output and no pending lease");
 ++revision_;auto& s=*state_;s.trial={};s.pending_group_count=0;report={};problem={};report.attempted=true;report.old_nodes=s.active_nodes;report.old_edges=s.active_edges;
 report.parent=request.parent;report.clade=request.clade;report.old_root=request.root;report.query_entry_bytes=query.current();
 const auto began=clock_ns(),qc=query.tracked_copy_bytes(),oc=options.memory->tracked_copy_bytes(),pc=memory_->tracked_copy_bytes();
 const auto remaining=s.limits.max_work-s.metrics.work;const auto allowance=max_call_work<remaining?max_call_work:remaining;
 meter w{report.work,allowance,report.stop,report.cancelled,problem,stop};
 const bool okay=[&]() noexcept {
  if(s.metrics.attempts==s.limits.max_attempts){report.stop=native_grammar_patch_stop::work_limit;return fail(problem,errc::resource_limit,s.metrics.attempts,"prepared grammar attempt cap exhausted");}
  ++s.metrics.attempts;++s.metrics.build_attempts;if(!w.take(0))return false;
  state::structural_plan proposed{query};
  if(!s.make_plan(source,request,options.max_nodes,options.max_edges,proposed,report,w))return false;
  const auto inner=proposed.inner,root=proposed.root,output_nodes=proposed.output_nodes;
  auto& added=proposed.added;buffer<transition> transitions{query,true};
  if(!stage_transitions(source,added,transitions,w))return false;
  graph_plan plan{.nodes=output_nodes,.edges=s.active_edges,.mutations=source.mutations.size(),.alleles=source.alleles.size(),
   .strings=source.strings.size(),.samples=source.samples.size(),.annotations=source.annotations.size()};
  if(!w.add(plan.edges,added.size())||!w.add(plan.mutations,transitions.size())||!w.add(plan.alleles,transitions.size()))return false;
  const auto node_id=proposed.node_id,edge_id=proposed.edge_id;s.pending_port_added=proposed.port_added;
  const auto extra_groups=proposed.connector_count*2;
  if(s.active_groups>__SIZE_MAX__-extra_groups||!w.take(proposed.connector_count*3)||!s.nodes.reserve(size_t(output_nodes),problem)||!s.groups.reserve(size_t(s.active_groups+extra_groups),problem)||!s.partitions.reserve(size_t(s.active_groups+extra_groups),problem))return false;
  if(!w.take(0)||!output.initialize(plan,options,problem))return false;copier copy{w,*options.memory,report.copy_bytes};
  if(!copy.prefix(source.nodes,output.nodes)||!copy.prefix(source.edges,output.edges)||!copy.payload(source,output))return false;
  for(uint64_t id=0;id<s.active_nodes;++id){if(!w.take())return false;output.nodes[id].genome={};}
  for(uint64_t i=0;i<proposed.connector_count;++i){const auto& connector=proposed.connectors[i];if(connector.reused)continue;
   if(!w.take())return false;auto& n=output.nodes[connector.node];n=source.nodes[connector.anchor];n.source_id=node_id+int64_t(connector.node-s.active_nodes);n.genome={};
   if(!copy.copied(sizeof(node)))return false;}
  for(size_t k=0;k<transitions.size();++k){if(!w.take())return false;const auto& v=transitions[k];const auto mi=source.mutations.size()+k,ai=source.alleles.size()+k;
   output.mutations[mi]={.position=v.position,.parent=v.parent,.reference=v.reference,.has_reference=true,.alleles_begin=ai,.allele_count=1,.chromosome=source.reference_id};
   output.alleles[ai]=v.child;if(!copy.copied(sizeof(mutation)+sizeof(int32_t)))return false;}
  for(size_t k=0;k<added.size();++k){if(!w.take())return false;const auto& e=added[k];auto value=source.edges[e.provenance];value.source_id=edge_id+int64_t(k);
   value.parent=e.parent;value.child=e.child;value.clade=e.clade;value.mutation_begin=source.mutations.size()+e.mutation_begin;value.mutation_count=e.mutation_count;
   const bool local_union=proposed.connector_count==1&&proposed.connectors[0].enlarged&&e.parent==proposed.connectors[0].node;
   if(e.parent<s.active_nodes&&e.parent!=s.parent&&!local_union)return w.invalid(e.parent,"prepared grammar escaped registered port");output.edges[s.active_edges+k]=value;if(!copy.copied(sizeof(edge)))return false;}
  auto phase=clock_ns();const bool finalized=finalize_graph(output,options,problem);report.finalization_ns=clock_ns()-phase;if(!finalized||!w.take(0))return false;
  phase=clock_ns();const load_options validation{.memory=&query,.max_nodes=s.limits.max_nodes,.max_edges=s.limits.max_edges};
  const bool valid=validate_semantics(output,validation,problem);report.output_validation_ns=clock_ns()-phase;if(!valid||!w.take(0))return false;
  if(output.root!=s.base->root)return w.invalid(output.root,"prepared patch changed reference-UA root");
  for(uint64_t i=0;i<proposed.connector_count;++i)if(!verify_genome(*s.base,proposed.connectors[i].origin,output,proposed.connectors[i].node,w))return false;
  const auto cache_node=[&](uint64_t id,uint64_t origin,leaf_set_handle leaves,leaf_set_handle left,leaf_set_handle right) noexcept {
   if(id!=s.nodes.size())return w.invalid(id,"prepared new-node metadata order differs");const auto& n=output.nodes[id];uint64_t at{},group_count{},begin=s.groups.size();
   for(;at<n.outgoing_count;){if(group_count==2)return w.invalid(id,"prepared new node has extra groups");const auto first=n.outgoing_begin+at,group=output.edges[output.outgoing[first]].clade;
    const auto expected=group_count?right:left;
    do{if(!w.take())return false;const auto child=output.edges[output.outgoing[n.outgoing_begin+at]].child;
     if(child>=s.nodes.size()||s.nodes[size_t(child)].leaves.id!=expected.id)return w.invalid(child,"prepared new group changed exact family type");++at;
    }while(at<n.outgoing_count&&output.edges[output.outgoing[n.outgoing_begin+at]].clade==group);
    if(!s.groups.push({id,group,first-n.outgoing_begin,n.outgoing_begin+at-first,expected},problem))return false;++group_count;
   }
   if(group_count!=2)return w.invalid(id,"prepared new node lacks binary groups");
   const auto lo=left.id<right.id?left.id:right.id,hi=left.id<right.id?right.id:left.id;
   return s.partitions.push(lo,problem)&&s.partitions.push(hi,problem)&&s.nodes.push({node_kind::inner,origin,begin,2,s.nodes[size_t(origin)].genome_hash,leaves},problem);
  };
  for(uint64_t i=0;i<proposed.connector_count;++i){const auto& connector=proposed.connectors[i];
   if(!connector.reused&&!cache_node(connector.node,connector.origin,connector.leaves,connector.children[0].leaves,connector.children[1].leaves))return false;}
  for(uint64_t i=0;i<proposed.connector_count;++i){const auto& connector=proposed.connectors[i];if(!connector.enlarged)continue;
   if(proposed.connector_count!=1||s.pending_group_count)return w.invalid(connector.node,"prepared family union is not a single root");
   const auto& n=output.nodes[connector.node];const auto& metadata=s.nodes[size_t(connector.node)];uint64_t at{};
   for(uint64_t k=0;k<2;++k){if(!w.take(2))return false;const auto group=metadata.group_begin+k;const auto& old=s.groups[size_t(group)];
    if(at==n.outgoing_count)return w.invalid(connector.node,"prepared family union lost a typed group");const auto first=at;
    if(output.edges[output.outgoing[n.outgoing_begin+at]].clade!=old.clade)return w.invalid(connector.node,"prepared family union changed group order");
    do{if(!w.take())return false;const auto child=output.edges[output.outgoing[n.outgoing_begin+at]].child;
     if(child>=s.active_nodes||s.nodes[size_t(child)].leaves.id!=old.leaves.id)return w.invalid(child,"prepared family union changed exact family type");++at;
    }while(at<n.outgoing_count&&output.edges[output.outgoing[n.outgoing_begin+at]].clade==old.clade);
    s.pending_group_ids[k]=group;s.pending_groups[k]={connector.node,old.clade,first,at-first,old.leaves};++s.pending_group_count;
    memory_->note_copy(sizeof(prepared_group)+sizeof(uint64_t));
   }
   if(at!=n.outgoing_count)return w.invalid(connector.node,"prepared family union added an extra group");
  }
  if(!w.take(1))return false;s.pending_node_id=plan.nodes>s.active_nodes?node_id+int64_t(plan.nodes-s.active_nodes-1):s.max_node_id;
  s.pending_edge_id=added.size()?edge_id+int64_t(added.size()-1):s.max_edge_id;s.pending_edges=plan.edges;s.pending_memory=options.memory;
  auto& view=s.pending;view={};view.base=s.base;view.previous=&source;view.candidate=&output;view.generation=s.metrics.generation;view.revision=revision_;
  view.previous_nodes=s.active_nodes;view.previous_edges=s.active_edges;view.parent=s.parent;view.clade=s.clade;view.root=root;view.inner=inner;view.attachment_edge=report.attachment_edge;view.node_count=proposed.connector_count;
  for(uint64_t i=0;i<proposed.connector_count;++i){const auto id=proposed.connectors[i].node;const auto& n=s.nodes[size_t(id)];auto& out=view.nodes[i];out.node=id;out.genome_origin=n.origin;out.appended=id>=s.active_nodes;out.enlarged=proposed.connectors[i].enlarged;
   for(uint64_t k=0;k<2;++k){if(out.enlarged){const auto& d=s.pending_groups[k];out.groups[k]={d.clade,output.nodes[id].outgoing_begin+d.relative_begin,d.count};}
    else out.groups[k]=s.range(output,n.group_begin+k);}}
  view.changed=!added.empty();view.reused_root=report.reused_root;view.reused_inner=report.reused_inner;view.complete=true;
  view.root_action=report.root_action;
  report.output_nodes=plan.nodes;report.output_edges=plan.edges;report.added_nodes=plan.nodes-s.active_nodes;report.added_edges=added.size();report.added_mutations=transitions.size();
  report.changed=view.changed;report.prefix_preserved=true;report.observations_preserved=true;report.single_port=true;report.canonical_keys_unique=true;report.completed=true;return true;
 }();
 if(!okay)s.truncate();finish_report(report,query,options,began,qc,oc,okay,problem);
 if(memory_!=&query){const auto copies=memory_->tracked_copy_bytes();uint64_t combined{};
  report.copy_bytes=copies==none||copies<pc||report.copy_bytes==none||!checked_add(report.copy_bytes,copies-pc,combined)?none:combined;}
 s.record_call(report,false);return okay;
}
bool native_grammar_patch_preparation::cold_macro(const graph& source,native_grammar_patch_request request,graph& output,const load_options& options,
 memory_budget& query,native_grammar_patch_limits limits,native_grammar_patch_report& report,error& problem,ogi::stop_token stop) noexcept {
 report={};problem={};report.attempted=true;report.old_nodes=source.nodes.size();report.old_edges=source.edges.size();
 report.parent=request.parent;report.clade=request.clade;report.old_root=request.root;const auto began=clock_ns(),qc=query.tracked_copy_bytes(),oc=options.memory->tracked_copy_bytes(),entry=query.current();
 native_grammar_patch_preparation_report prepared{};bool okay=false;
 if(source.nodes.size()>limits.max_source_nodes||source.edges.size()>limits.max_source_edges){report.stop=native_grammar_patch_stop::source_limit;
  fail(problem,errc::resource_limit,source.nodes.size(),"macro cold Source cap exhausted");
 }else{
  // Private one-shot metadata and scratch share the already declared QUERY
  // provider. No retained owner, extra provider allowance or graph borrow escapes.
  native_grammar_patch_preparation preparation;native_grammar_patch_preparation_limits captured{};
  captured.max_nodes=limits.max_source_nodes>limits.max_output_nodes?limits.max_source_nodes:limits.max_output_nodes;
  captured.max_edges=limits.max_source_edges>limits.max_output_edges?limits.max_source_edges:limits.max_output_edges;
  captured.max_work=limits.max_work;captured.max_attempts=1;captured.allow_region_local_union=limits.allow_region_local_union;
  const bool initialized=preparation.initialize_impl(source,request.parent,request.clade,query,query,captured,prepared,problem,stop,true);
  if(initialized){auto narrowed=options;narrowed.max_nodes=options.max_nodes<limits.max_output_nodes?options.max_nodes:limits.max_output_nodes;
   narrowed.max_edges=options.max_edges<limits.max_output_edges?options.max_edges:limits.max_output_edges;
   okay=preparation.build_impl(source,request,output,narrowed,query,report,problem,stop,none,true);
  }else report.stop=prepared.stop;
 }
 if(!checked_add(report.work,prepared.work,report.work))return fail(problem,errc::overflow,0,"macro cold WORK counter overflow");
 report.source_validation_ns=prepared.validation_ns;
 report.cancelled|=prepared.cancelled;
 const auto sum=[](uint64_t& total,uint64_t value) noexcept {if(total==none||value==none||!checked_add(total,value,total))total=none;};
 sum(report.set_node_visits,prepared.set_node_visits);sum(report.set_ns,prepared.set_ns);
 // The private owner retired above; observe the complete call once, so shared
 // metadata/query copies cannot be counted twice.
 report.query_entry_bytes=entry;finish_report(report,query,options,began,qc,oc,okay,problem);return okay;
}
} // namespace ogi_phylo
