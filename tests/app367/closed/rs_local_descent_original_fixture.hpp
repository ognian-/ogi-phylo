#pragma once
#include "rs_local_spr_original_fixture.hpp"

// This test-only extension reuses the held App357 literal topology and legal
// suppression/graft oracle. No new producer topology, state row, key, trajectory
// or score packet supplies scientific expectations.
namespace descent358 {
namespace old=local357;
using namespace ogi_phylo;
using tree=old::tree;
constexpr uint64_t none=old::none,mib=old::mib;
constexpr unsigned patterns=8,local_leaves=6;
inline const char* phase="setup";
[[noreturn]] inline void failed(const char* text,int line){fprintf(stderr,"descent358:%d %s phase=%s\n",line,text,phase);abort();}
#define CHECK358(x) do{if(!(x))::descent358::failed(#x,__LINE__);}while(false)
struct data {
  uint64_t weights[patterns]{3,11,5,7,2,1,5,17};bool flat{};
  uint64_t sites() const {uint64_t n{};for(auto w:weights){CHECK358(w&&w<=none-n);n+=w;}return n;}
  unsigned pattern(uint64_t site) const {CHECK358(site<sites());for(unsigned p=0;p<patterns;++p){if(site<weights[p])return p;site-=weights[p];}failed("site",__LINE__);}
  uint8_t reference(unsigned p) const {constexpr uint8_t r[]{0,1,3,0,0,0,0,3};CHECK358(p<patterns);return r[p];}
  uint8_t mask(unsigned leaf,unsigned p) const {
    const bool local=leaf<local_leaves;
    if(p==0)return local&&flat?1:uint8_t(leaf%2?2:1);
    if(p==1)return local&&flat?1:uint8_t(leaf%2?1:2);
    if(p==2){constexpr uint8_t outside[]{3,5,10,15};return local?3:outside[(leaf-local_leaves)%4];}
    if(p==3)return 1;if(p==4)return local?1:2;
    if(p==5)return local?1:uint8_t(leaf%2?2:1);
    if(p==6)return local?2:8;CHECK358(p==7);return 8;
  }
  const char* identity() const {return flat?"descent358-flat-allpatterns-v1":"descent358-strict-allpatterns-v1";}
};
inline tree literal(){
  tree t{};t.leaves=t.count=32;for(unsigned i=0;i<t.leaves;++i)t.nodes[i].leaf=int(i);
  const int a=old::join(t,0,1),b=old::join(t,2,3),c=old::join(t,4,5),left=old::join(t,a,b);
  t.part=old::join(t,left,c);t.anchor=old::join(t,t.part,6);
  int roots[16]{};roots[0]=7;for(unsigned i=0;i<12;++i)roots[i+1]=old::join(t,int(8+2*i),int(9+2*i));
  unsigned count=13;while(count>1){unsigned n{};for(unsigned i=0;i<count;i+=2)roots[n++]=i+1<count?old::join(t,roots[i],roots[i+1]):roots[i];count=n;}
  t.root=old::join(t,t.anchor,roots[0]);CHECK358(t.count==63&&old::members(t,t.part)==63&&old::members(t,t.anchor)==127);return t;
}
inline tree outside_donor(){auto t=literal();const int a=t.nodes[13].parent,b=t.nodes[14].parent;
  CHECK358(a>=0&&b>=0&&a!=b&&t.nodes[unsigned(a)].right==13&&t.nodes[unsigned(b)].left==14);
  t.nodes[unsigned(a)].right=14;t.nodes[unsigned(b)].left=13;t.nodes[13].parent=b;t.nodes[14].parent=a;return t;}
// App358 ordered law: retain the residual target on LEFT and attach the cut
// on RIGHT. The held App357 helper supplies tested suppression/edge geometry;
// its fresh cut-first pair is adjusted only at that newly inserted graft.
inline tree ordered_graft(const tree& source,const tree& residual,unsigned cut,unsigned target){
  auto out=old::graft(source,residual,cut,target);const int inserted=source.nodes[cut].parent;
  CHECK358(inserted>=0&&out.nodes[unsigned(inserted)].left==int(cut)&&out.nodes[unsigned(inserted)].right==int(target));
  out.nodes[unsigned(inserted)].left=int(target);out.nodes[unsigned(inserted)].right=int(cut);return out;
}
inline bool same_ordered(const tree& a,int ai,const tree& b,int bi){const auto& x=a.nodes[unsigned(ai)];const auto& y=b.nodes[unsigned(bi)];
  if(x.leaf>=0||y.leaf>=0)return x.leaf==y.leaf;
  return same_ordered(a,x.left,b,y.left)&&same_ordered(a,x.right,b,y.right);}
struct key {char bytes[256]{};unsigned size{};};
inline void key_byte(key& out,char value){CHECK358(out.size+1<sizeof out.bytes);out.bytes[out.size++]=value;out.bytes[out.size]=0;}
inline void key_node(key& out,const tree& t,int id){const auto& n=t.nodes[unsigned(id)];
  if(n.leaf>=0){key_byte(out,'L');key_byte(out,char('0'+n.leaf/10));key_byte(out,char('0'+n.leaf%10));return;}
  key_byte(out,'(');key_node(out,t,n.left);key_byte(out,',');key_node(out,t,n.right);key_byte(out,')');}
inline key topology_key(const tree& t){key out{};key_node(out,t,t.part);return out;}
inline bool equal(const key& a,const key& b){return a.size==b.size&&!memcmp(a.bytes,b.bytes,a.size);}
inline tree renumber(const tree& input){tree out{};out.leaves=out.count=input.leaves;for(unsigned i=0;i<out.leaves;++i)out.nodes[i].leaf=int(i);
  const auto visit=[&](auto&& self,int id)->int{const auto& n=input.nodes[unsigned(id)];if(n.leaf>=0)return n.leaf;
    const int a=self(self,n.left),b=self(self,n.right),made=old::join(out,a,b);
    if(id==input.part)out.part=made;if(id==input.anchor)out.anchor=made;return made;};
  out.root=visit(visit,input.root);CHECK358(out.count==input.count);return out;}
struct costs {uint64_t state[4]{};};
inline costs states(const tree& t,const data& d,unsigned pattern,int id,int boundary=-1,int fixed=-1){
  costs out{};constexpr uint64_t inf=uint64_t{1}<<48;
  if(id==boundary){for(unsigned s=0;s<4;++s)out.state[s]=int(s)==fixed?0:inf;return out;}
  const auto& n=t.nodes[unsigned(id)];if(n.leaf>=0){for(unsigned s=0;s<4;++s)out.state[s]=d.mask(unsigned(n.leaf),pattern)&(1u<<s)?0:inf;return out;}
  const auto a=states(t,d,pattern,n.left,boundary,fixed),b=states(t,d,pattern,n.right,boundary,fixed);
  for(unsigned s=0;s<4;++s){uint64_t x=inf,y=inf;for(unsigned z=0;z<4;++z){const auto p=a.state[z]+uint64_t(z!=s),q=b.state[z]+uint64_t(z!=s);if(p<x)x=p;if(q<y)y=q;}out.state[s]=x+y;}return out;
}
inline uint64_t min(const costs& row){uint64_t n=row.state[0];for(unsigned s=1;s<4;++s)if(row.state[s]<n)n=row.state[s];return n;}
inline uint64_t closed(const costs& row,unsigned reference){uint64_t n=none;for(unsigned s=0;s<4;++s){const auto p=row.state[s]+uint64_t(s!=reference);if(p<n)n=p;}return n;}
struct objective {uint64_t total{},ua{},per_pattern[patterns]{},per_ua[patterns]{};};
inline objective score(const tree& t,const data& d){objective out{};
  for(unsigned p=0;p<patterns;++p){const auto row=states(t,d,p,t.root);const auto total=closed(row,d.reference(p)),ua=uint64_t(row.state[d.reference(p)]!=min(row));
    CHECK358(total==min(row)+ua&&total<=none/d.weights[p]&&ua<=none/d.weights[p]);
    out.per_pattern[p]=total;out.per_ua[p]=ua;const auto w=total*d.weights[p],u=ua*d.weights[p];
    CHECK358(w<=none-out.total&&u<=none-out.ua);out.total+=w;out.ua+=u;}return out;}
inline costs outside(const tree& t,const data& d,unsigned p){costs out{};for(unsigned s=0;s<4;++s)out.state[s]=closed(states(t,d,p,t.root,t.part,int(s)),d.reference(p));return out;}
struct neighbor {tree topology{};objective value{};old::move pair{};};
inline neighbor best_neighbor(const tree& t,const data& d){neighbor best{t,score(t,d),{}};const auto legal=old::enumerate(t);
  for(unsigned i=0;i<legal.count;++i){const auto pair=legal.rows[i];int bridge{};const auto candidate=old::graft(t,old::residual(t,pair.cut,bridge),pair.cut,pair.target);const auto value=score(candidate,d);
    if(value.total<best.value.total)best={candidate,value,pair};}return best;}
inline void literal_controls(){const auto t=literal();const data d{};const auto first=best_neighbor(t,d);CHECK358(old::enumerate(t).count==68);
  CHECK358(min(outside(t,d,0))>=12&&12>11);CHECK358(first.value.total+d.weights[0]+d.weights[1]==score(t,d).total);
  const auto second=best_neighbor(first.topology,d);CHECK358(second.value.total+d.weights[0]+d.weights[1]==first.value.total);
  CHECK358(best_neighbor(second.topology,d).value.total==second.value.total);
  CHECK358(equal(topology_key(t),topology_key(renumber(t)))&&equal(topology_key(first.topology),topology_key(renumber(first.topology))));
  auto swapped=t;const auto id=swapped.part;const auto x=swapped.nodes[unsigned(id)].left;swapped.nodes[unsigned(id)].left=swapped.nodes[unsigned(id)].right;swapped.nodes[unsigned(id)].right=x;
  CHECK358(!equal(topology_key(t),topology_key(swapped))&&score(t,d).total==score(swapped,d).total);
  auto flat=d;flat.flat=true;const auto baseline=score(t,flat);const auto moves=old::enumerate(t);unsigned distinct{};
  for(unsigned i=0;i<moves.count;++i){const auto p=moves.rows[i];int bridge{};const auto candidate=old::graft(t,old::residual(t,p.cut,bridge),p.cut,p.target);
    const auto value=score(candidate,flat);CHECK358(value.total==baseline.total&&value.ua==baseline.ua);distinct+=!equal(topology_key(t),topology_key(candidate));}
  CHECK358(distinct>8);const auto donor=outside_donor();CHECK358(!same_ordered(t,t.root,donor,donor.root)&&same_ordered(t,t.part,donor,donor.part));}
inline void name(unsigned leaf,char (&out)[40]){CHECK358(snprintf(out,sizeof out,"descent358-leaf-%03u",leaf)>0);}
inline bool graph_for(graph& g,memory_budget& memory,const tree& t,const data& d,error& e,storage_backend backend=storage_backend::chain){
  const auto sites=d.sites();CHECK358(sites<=100000&&t.leaves<=old::max_leaves);uint64_t strings=sites+strlen(d.identity()),alleles{};char names[old::max_leaves][40]{};
  for(unsigned leaf=0;leaf<t.leaves;++leaf){name(leaf,names[leaf]);strings+=strlen(names[leaf]);for(unsigned p=0;p<patterns;++p)alleles+=old::population(d.mask(leaf,p))*d.weights[p];}
  const load_options options{.memory=&memory,.storage=backend};
  if(!g.initialize({.nodes=t.count+1,.edges=t.count,.mutations=t.leaves*sites,.alleles=alleles,.strings=strings,.samples=t.leaves},options,e))return false;
  for(uint64_t site=0;site<sites;++site)g.strings[site]=uint8_t("ACGT"[d.reference(d.pattern(site))]);g.reference_sequence={0,sites};uint64_t text=sites;
  g.reference_id={text,strlen(d.identity())};for(size_t i=0;i<strlen(d.identity());++i)g.strings[text++]=uint8_t(d.identity()[i]);
  for(unsigned leaf=0;leaf<t.leaves;++leaf){g.samples[leaf]={text,strlen(names[leaf])};for(size_t i=0;i<strlen(names[leaf]);++i)g.strings[text++]=uint8_t(names[leaf][i]);
    auto& node=g.nodes[leaf+1];node.samples_begin=leaf;node.sample_count=1;node.compat_sample_present=true;node.compat_sample=g.samples[leaf];}
  uint64_t edge{},mutation{},allele{};
  const auto add=[&](uint64_t parent,int child,unsigned side){auto& row=g.edges[edge];row={.source_id=int64_t(800003+41*edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=7};++edge;
    const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;
    for(uint64_t site=0;site<sites;++site){const auto p=d.pattern(site);const auto mask=d.mask(unsigned(leaf),p),ref=d.reference(p);
      g.mutations[mutation++]={.position=int32_t(site+1),.parent=int32_t(ref),.reference=int32_t(ref),.has_reference=true,.alleles_begin=allele,.allele_count=old::population(mask)};
      for(unsigned state=0;state<4;++state)if(mask&(1u<<state))g.alleles[allele++]=int32_t(state);++row.mutation_count;}};
  add(0,t.root,0);for(unsigned id=t.leaves;id<t.count;++id){add(id+1,t.nodes[id].left,0);add(id+1,t.nodes[id].right,1);}
  return text==strings&&edge==t.count&&mutation==t.leaves*sites&&allele==alleles&&finalize_graph(g,options,e);
}
inline void write(const char* path,const tree& t,const data& d){memory_budget memory{512*mib};{graph g{};error e{};CHECK358(graph_for(g,memory,t,d,e)&&save_native(g,path,memory,e));}CHECK358(!memory.current());}
inline void observations(const rs_fold& fold,const tree& t,const data& d){CHECK358(fold.observations().leaf_count()==t.leaves&&fold.observations().site_count()==d.sites());
  const auto id=fold.observations().reference_identity();CHECK358(id.size==strlen(d.identity())&&!memcmp(id.data,d.identity(),id.size));error e{};
  for(unsigned leaf=0;leaf<t.leaves;++leaf){char expected[40]{};name(leaf,expected);const auto actual=fold.name(leaf);CHECK358(actual.size==strlen(expected)&&!memcmp(actual.data,expected,actual.size));
    for(uint64_t site=0;site<d.sites();++site){uint8_t mask{};CHECK358(fold.mask(leaf,site+1,mask,e)&&mask==d.mask(leaf,d.pattern(site)));}}
  unsigned representatives[patterns]{},classes{},which[patterns]{};uint64_t weights[patterns]{},positions[patterns]{},site{};
  for(unsigned p=0;p<patterns;++p){positions[p]=site;site+=d.weights[p];unsigned c{};for(;c<classes;++c){const auto r=representatives[c];bool same=d.reference(p)==d.reference(r);
    for(unsigned leaf=0;leaf<t.leaves;++leaf)same=same&&d.mask(leaf,p)==d.mask(leaf,r);if(same)break;}
    if(c==classes)representatives[classes++]=p;which[p]=c;weights[c]+=d.weights[p];}
  CHECK358(fold.observations().class_count()==classes);uint64_t ids[patterns]{};
  for(unsigned c=0;c<classes;++c){const auto p=representatives[c];ids[c]=fold.observations().site_class(positions[p]+1);const auto* info=fold.observations().class_info(ids[c]);
    CHECK358(info&&info->weight==weights[c]&&info->reference==d.reference(p));for(unsigned old=0;old<c;++old)CHECK358(ids[c]!=ids[old]);}
  for(unsigned p=0;p<patterns;++p)for(uint64_t n=0;n<d.weights[p];++n)CHECK358(fold.observations().site_class(positions[p]+n+1)==ids[which[p]]);
}
inline void initialize(rs_fold& fold,memory_budget& owner,const tree& t,const data& d,storage_backend backend=storage_backend::chain){memory_budget raw{512*mib};
  {graph g{};error e{};rs_fold_metrics r{};rs_limits limits{};limits.max_work=1000000000;
   CHECK358(graph_for(g,raw,t,d,e,backend)&&fold.initialize(g,{.memory=&owner,.storage=backend},rs_normalization::input_order_left_comb,limits,r,e));}
  CHECK358(!raw.current()&&fold.node_count()==t.count);uint64_t ids[old::max_nodes]{};old::coordinates(fold,fold.root(),t,t.root,ids);observations(fold,t,d);}
inline tree read(const rs_fold& fold){auto out=old::read_tree(fold);out.part=out.anchor=-1;
  for(unsigned id=0;id<out.count;++id){const auto set=old::members(out,int(id));if(set==63)out.part=int(id);if(set==127)out.anchor=int(id);}
  CHECK358(out.part>=0&&out.anchor>=0);return out;}
// Diagnostic only: retain the normative ordered key/oracle above. Sorting by
// exact logical member masks distinguishes physical slot order from a changed
// rooted labeled topology without changing any acceptance condition.
inline void diagnostic_canonical_node(key& out,const tree& t,int id){const auto& n=t.nodes[unsigned(id)];
  if(n.leaf>=0){key_node(out,t,id);return;}int a=n.left,b=n.right;
  if(old::members(t,a)>old::members(t,b)){const int swap=a;a=b;b=swap;}
  key_byte(out,'(');diagnostic_canonical_node(out,t,a);key_byte(out,',');diagnostic_canonical_node(out,t,b);key_byte(out,')');}
inline objective verify(const rs_fold& actual,const tree& expected,const data& d,bool ordered=true){const auto observed=read(actual);
  if(!(ordered?same_ordered(observed,observed.root,expected,expected.root):old::same_unordered(observed,observed.root,expected,expected.root))){
    key expected_whole{},actual_whole{},expected_canonical{},actual_canonical{};
    key_node(expected_whole,expected,expected.root);key_node(actual_whole,observed,observed.root);
    diagnostic_canonical_node(expected_canonical,expected,expected.root);diagnostic_canonical_node(actual_canonical,observed,observed.root);
    const auto want=score(expected,d),got=score(observed,d);const auto expected_local=topology_key(expected),actual_local=topology_key(observed);
    fprintf(stderr,"descent358 publication-topology phase=%s ordered_required=%u unordered_equal=%u expected_nodes=%u actual_nodes=%u\n"
      "expected_whole=%s\nactual_whole=%s\nexpected_local=%s\nactual_local=%s\nexpected_member_canonical=%s\nactual_member_canonical=%s\n"
      "expected_topology_oracle_total=%llu expected_topology_oracle_ua=%llu actual_topology_oracle_total=%llu actual_topology_oracle_ua=%llu\n",
      phase,unsigned(ordered),unsigned(old::same_unordered(observed,observed.root,expected,expected.root)),expected.count,observed.count,
      expected_whole.bytes,actual_whole.bytes,expected_local.bytes,actual_local.bytes,expected_canonical.bytes,actual_canonical.bytes,
      (unsigned long long)want.total,(unsigned long long)want.ua,(unsigned long long)got.total,(unsigned long long)got.ua);fflush(stderr);}
  CHECK358(ordered?same_ordered(observed,observed.root,expected,expected.root):old::same_unordered(observed,observed.root,expected,expected.root));observations(actual,expected,d);
  const auto truth=score(expected,d);memory_budget query{64*mib};rs_score_metrics r{};error e{};
  CHECK358(actual.score({},r,e,&query)&&r.completed&&r.score==truth.total&&r.ua_score==truth.ua&&!query.current()&&!query.scratch_current());return truth;}
} // namespace descent358
