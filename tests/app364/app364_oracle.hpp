#pragma once
// Authored after C332 source-first. Only completed predecessor topology/input
// scaffolding is used; no producer response/kernel generates expected values.
#include "rs_local_spr_original_fixture.hpp"
#include <ogi_phylo/rs_local_spr_search.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace app364 {
using namespace ogi_phylo;
namespace old=local357;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__,inf=uint64_t{1}<<48;
constexpr unsigned patterns=67;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* x,int line){fprintf(stderr,"app364:%d %s phase=%s\n",line,x,phase);abort();}
#define REQUIRE364(x) do{if(!(x))::app364::fail(#x,__LINE__);}while(false)
enum class regime {mixed,all_active,all_factored};
struct data {
  regime mode{regime::mixed};uint64_t weights[patterns]{};
  explicit data(regime m=regime::mixed):mode{m}{for(unsigned p=0;p<patterns;++p)weights[p]=1+(p*7)%11;weights[0]=257;}
  uint64_t sites()const{uint64_t n{};for(auto w:weights){REQUIRE364(w&&w<=none-n);n+=w;}return n;}
  unsigned pattern(uint64_t site)const{for(unsigned p=0;p<patterns;++p){if(site<weights[p])return p;site-=weights[p];}fail("site outside authored observations",__LINE__);}
  uint8_t reference(unsigned p)const{return uint8_t(p%4);}
  bool factored(unsigned p)const{return mode==regime::all_factored||(mode==regime::mixed&&!(p&1));}
  uint8_t mask(unsigned leaf,unsigned p)const{
    if(leaf>=4){const auto q=p/4;return uint8_t(leaf==4?1+q%15:1+q/15);}
    if(!factored(p)){
      const auto s=p%4,other=(s+1+p/20)%4;
      const auto x=uint8_t(1u<<s),y=uint8_t(1u<<(other==s?(s+1)%4:other));
      // Contradicting exact first two masks guarantee I=empty; paired leaves
      // make legal topology costs differ. Some other masks remain ambiguous.
      const uint8_t choices[]{x,y,p/4%2?x:uint8_t(x|y),p/4%3?y:x};return choices[leaf];
    }
    const auto s=p%4;const auto a=uint8_t((1u<<s)|((p/4)%2?(1u<<((s+2)%4)):0)),b=uint8_t(1u<<((s+1)%4));
    // Complete inherited masks, with ambiguity that is not a singleton proxy.
    constexpr uint8_t extras[]{0,1,0,1};return uint8_t(a|(extras[leaf]?b:0));
  }
};
struct row{uint64_t v[4]{};};
struct objective{uint64_t total{},ua{},per_class[patterns]{};};
inline uint64_t minimum(const row& r){uint64_t n=inf;for(auto x:r.v)if(x<n)n=x;return n;}
inline uint64_t checked_add(uint64_t a,uint64_t b){REQUIRE364(b<=none-a);return a+b;}
inline uint64_t checked_multiply(uint64_t a,uint64_t b){REQUIRE364(!a||b<=none/a);return a*b;}
inline uint8_t intersection(const old::tree& t,const data& d,unsigned p){uint8_t out=15;const auto leaves=old::members(t,t.part);for(unsigned l=0;l<t.leaves;++l)if(leaves&(uint64_t{1}<<l))out&=d.mask(l,p);return out;}

// Exhaustively enumerate EVERY internal label (4^internal_nodes). Leaves are
// independent terminals: min over each complete allowed mask is exact for its
// single incident edge. This is intentionally not a tree-DP/Sankoff kernel.
// cut<0 means a whole/subtree raw response; outside=true omits the local part
// and its edge and fixes the actual parent label. add_reference closes the
// separate reference-UA unit edge for the whole carrier.
inline row exhaustive(const old::tree& t,const data& d,unsigned p,int root,
                      bool outside=false,bool add_reference=false){
  int internal[old::max_nodes]{},index[old::max_nodes]{};unsigned count{};
  for(auto& v:index)v=-1;
  const auto local=old::members(t,t.part),domain=old::members(t,root);
  for(unsigned id=0;id<t.count;++id){const auto& n=t.nodes[id];if(!n.live||n.leaf>=0)continue;const auto members=old::members(t,int(id));if((members&domain)!=members)continue;if(outside&&(members&local)==members)continue;internal[count]=int(id);index[id]=int(count++);}
  REQUIRE364(count&&count<=5);uint64_t combinations=1;for(unsigned i=0;i<count;++i)combinations*=4;
  row out{};for(auto& v:out.v)v=inf;
  const int fixed=outside?t.nodes[unsigned(t.part)].parent:root;REQUIRE364(fixed>=0&&index[unsigned(fixed)]>=0);
  for(uint64_t assignment=0;assignment<combinations;++assignment){unsigned state[old::max_nodes]{};auto bits=assignment;for(unsigned i=0;i<count;++i){state[unsigned(internal[i])]=unsigned(bits&3);bits>>=2;}
    uint64_t cost{};
    for(unsigned k=0;k<count;++k){const auto id=unsigned(internal[k]);const auto& n=t.nodes[id];const int children[]{n.left,n.right};for(int child:children){if(outside&&child==t.part)continue;const auto& c=t.nodes[unsigned(child)];if(c.leaf>=0)cost+=!(d.mask(unsigned(c.leaf),p)&(1u<<state[id]));else{REQUIRE364(index[unsigned(child)]>=0);cost+=state[id]!=state[unsigned(child)];}}}
    if(add_reference)cost+=state[unsigned(root)]!=d.reference(p);const auto s=state[unsigned(fixed)];if(cost<out.v[s])out.v[s]=cost;
  }return out;
}
inline row raw(const old::tree& t,const data& d,unsigned p){return exhaustive(t,d,p,t.part);}
inline row attached(const old::tree& t,const data& d,unsigned p){const auto a=raw(t,d,p);row r{};for(unsigned s=0;s<4;++s){r.v[s]=inf;for(unsigned k=0;k<4;++k){const auto c=a.v[k]+uint64_t(k!=s);if(c<r.v[s])r.v[s]=c;}}return r;}
inline row outside(const old::tree& t,const data& d,unsigned p){REQUIRE364(t.part!=t.root);return exhaustive(t,d,p,t.root,true,true);}
inline objective score(const old::tree& t,const data& d){objective out{};for(unsigned p=0;p<patterns;++p){const auto r=exhaustive(t,d,p,t.root);uint64_t total=inf;for(unsigned s=0;s<4;++s){const auto v=r.v[s]+uint64_t(s!=d.reference(p));if(v<total)total=v;}const auto ua=uint64_t(r.v[d.reference(p)]!=minimum(r));out.per_class[p]=total;out.total=checked_add(out.total,checked_multiply(total,d.weights[p]));out.ua=checked_add(out.ua,checked_multiply(ua,d.weights[p]));}return out;}

// Canonical unordered splits enumerate all (2n-3)!! rooted labelled binary
// topologies, n=4: 15, rather than two illustrative seed shapes.
struct shapes{old::tree rows[15]{};unsigned count{};};
inline unsigned fill_shape(uint8_t set,const old::tree& input,int (&roots)[15],old::tree (&trees)[15]){
  if(!(set&(set-1))){unsigned leaf{};while(!(set&(1u<<leaf)))++leaf;roots[0]=int(leaf);trees[0]=input;return 1;}
  const auto first=uint8_t(set&uint8_t(-set));unsigned n{};
  for(uint8_t a=uint8_t((set-1)&set);a;a=uint8_t((a-1)&set)){if(!(a&first)||a==set)continue;const auto b=uint8_t(set^a);int ar[15]{},br[15]{};old::tree at[15]{},bt[15]{};const auto an=fill_shape(a,input,ar,at);
    for(unsigned i=0;i<an;++i){const auto bn=fill_shape(b,at[i],br,bt);for(unsigned j=0;j<bn;++j){REQUIRE364(n<15);trees[n]=bt[j];roots[n]=old::join(trees[n],ar[i],br[j]);++n;}}}
  return n;
}
inline shapes all_topologies(){old::tree start{};start.count=start.leaves=6;for(unsigned l=0;l<6;++l)start.nodes[l].leaf=int(l);int roots[15]{};old::tree trees[15]{};const auto n=fill_shape(15,start,roots,trees);REQUIRE364(n==15);shapes out{};for(unsigned i=0;i<n;++i){auto t=trees[i];t.part=roots[i];const auto side=old::join(t,4,5);t.root=old::join(t,t.part,side);REQUIRE364(t.count==11);out.rows[out.count++]=t;}return out;}

inline bool graph_for(graph& g,memory_budget& memory,const old::tree& t,const data& d,error& e,storage_backend backend){
  const auto sites=d.sites();constexpr char identity[]="app364-exhaustive4-labels-original67";uint64_t strings=sites+sizeof(identity)-1,alleles{};char names[old::max_leaves][40]{};
  for(unsigned leaf=0;leaf<t.leaves;++leaf){old::name(leaf,names[leaf]);strings+=strlen(names[leaf]);for(unsigned p=0;p<patterns;++p)alleles+=old::population(d.mask(leaf,p))*d.weights[p];}
  const load_options o{.memory=&memory,.storage=backend};if(!g.initialize({.nodes=t.count+1,.edges=t.count,.mutations=t.leaves*sites,.alleles=alleles,.strings=strings,.samples=t.leaves},o,e))return false;
  for(uint64_t s=0;s<sites;++s)g.strings[s]=uint8_t("ACGT"[d.reference(d.pattern(s))]);g.reference_sequence={0,sites};uint64_t text=sites;g.reference_id={text,sizeof(identity)-1};for(unsigned i=0;i<sizeof(identity)-1;++i)g.strings[text++]=uint8_t(identity[i]);
  for(unsigned leaf=0;leaf<t.leaves;++leaf){g.samples[leaf]={text,strlen(names[leaf])};for(size_t i=0;i<strlen(names[leaf]);++i)g.strings[text++]=uint8_t(names[leaf][i]);auto& n=g.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[leaf];}
  uint64_t edge{},mutation{},allele{};const auto add=[&](uint64_t parent,int child,unsigned side){auto& out=g.edges[edge];out={.source_id=int64_t(364000+17*edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=9};++edge;const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;
    for(uint64_t s=0;s<sites;++s){const auto p=d.pattern(s);const auto mask=d.mask(unsigned(leaf),p),ref=d.reference(p);g.mutations[mutation++]={.position=int32_t(s+1),.parent=int32_t(ref),.reference=int32_t(ref),.has_reference=true,.alleles_begin=allele,.allele_count=old::population(mask)};for(unsigned k=0;k<4;++k)if(mask&(1u<<k))g.alleles[allele++]=int32_t(k);++out.mutation_count;}};
  add(0,t.root,0);for(unsigned id=t.leaves;id<t.count;++id){add(id+1,t.nodes[id].left,0);add(id+1,t.nodes[id].right,1);}REQUIRE364(edge==t.count&&mutation==t.leaves*sites&&allele==alleles&&text==strings);return finalize_graph(g,o,e);
}
inline void initialize(rs_fold& out,memory_budget& memory,const old::tree& t,const data& d,storage_backend backend=storage_backend::chain){memory_budget raw_memory{64*mib};{graph g{};error e{};rs_fold_metrics r{};rs_limits l{};l.max_work=1000000000;REQUIRE364(graph_for(g,raw_memory,t,d,e,backend)&&out.initialize(g,{.memory=&memory,.storage=backend},rs_normalization::input_order_left_comb,l,r,e));}REQUIRE364(!raw_memory.current()&&out.observations().class_count()==patterns&&out.observations().site_count()==d.sites());}
inline void observations(const rs_fold& f,const old::tree& t,const data& d){REQUIRE364(f.observations().class_count()==patterns&&f.observations().site_count()==d.sites()&&f.observations().leaf_count()==t.leaves);error e{};uint64_t site{};for(unsigned p=0;p<patterns;++p){const auto id=f.observations().site_class(site+1);const auto* c=f.observations().class_info(id);REQUIRE364(c&&c->weight==d.weights[p]&&c->reference==d.reference(p));for(uint64_t s=0;s<d.weights[p];++s)REQUIRE364(f.observations().site_class(site+s+1)==id);site+=d.weights[p];}for(unsigned l=0;l<t.leaves;++l)for(uint64_t s=0;s<d.sites();++s){uint8_t mask{};REQUIRE364(f.mask(l,s+1,mask,e)&&mask==d.mask(l,d.pattern(s)));}}
inline void verify(const rs_fold& f,const old::tree& t,const data& d){const auto got=old::read_tree(f);REQUIRE364(old::same_unordered(got,got.root,t,t.root));observations(f,t,d);const auto wanted=score(t,d);memory_budget scratch{64*mib};error e{};rs_score_metrics r{};REQUIRE364(f.score({},r,e,&scratch)&&r.completed&&r.score==wanted.total&&r.ua_score==wanted.ua&&!scratch.current());}
}
