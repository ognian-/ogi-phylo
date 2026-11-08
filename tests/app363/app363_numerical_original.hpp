#pragma once
#include "app363_runtime_original.hpp"
#include "rs_local_protected_original_model.hpp"
// Completed geometry is reused. New observations and whole-tree state costs
// below are independent of App363 numerical implementation.
namespace app363 {
namespace old=local357;namespace b=descent358;namespace p=protected360;
constexpr unsigned patterns=67;
struct data {
 old::data base{};uint64_t weights[patterns]{};
 data(){for(unsigned p=0;p<patterns;++p)weights[p]=p<8?base.weights[p]:2+(5*p)%7;weights[0]=257;}
 uint64_t sites()const{uint64_t n{};for(auto w:weights){REQUIRE363(w&&w<=none-n);n+=w;}return n;}
 unsigned pattern(uint64_t site)const{for(unsigned p=0;p<patterns;++p){if(site<weights[p])return p;site-=weights[p];}fail("site outside literal data",__LINE__);}
 uint8_t reference(unsigned p)const{return p<8?base.reference(p):uint8_t(p%4);}
 uint8_t mask(unsigned leaf,unsigned p)const{
  if(p<8)return base.mask(leaf,p);const auto code=p-8;
  if(leaf>=8&&leaf<=10)return uint8_t(1u<<((code>>(2*(leaf-8)))&3));
  if(leaf==11)return 7; // Three-state marker absent from the old eight.
  if(leaf<4){constexpr uint8_t amb[]{1,2,3,5,10,15,4,8};return amb[(p+3*leaf)%8];}
  return uint8_t(1u<<((leaf+p)%4));
 }
};
struct costs{uint64_t state[4]{};};
inline costs states(const old::tree& t,const data& d,unsigned p,int id,int boundary=-1,int fixed=-1){
 constexpr uint64_t inf=uint64_t{1}<<48;costs out{};
 if(id==boundary){for(unsigned s=0;s<4;++s)out.state[s]=int(s)==fixed?0:inf;return out;}
 const auto& n=t.nodes[unsigned(id)];REQUIRE363(n.live);
 if(n.leaf>=0){for(unsigned s=0;s<4;++s)out.state[s]=d.mask(unsigned(n.leaf),p)&(1u<<s)?0:inf;return out;}
 const auto a=states(t,d,p,n.left,boundary,fixed),z=states(t,d,p,n.right,boundary,fixed);
 for(unsigned s=0;s<4;++s){uint64_t x=inf,y=inf;for(unsigned k=0;k<4;++k){const auto ax=a.state[k]+uint64_t(k!=s),zy=z.state[k]+uint64_t(k!=s);if(ax<x)x=ax;if(zy<y)y=zy;}out.state[s]=x+y;}return out;
}
inline uint64_t minimum(const costs& a){uint64_t n=none;for(auto x:a.state)if(x<n)n=x;return n;}
inline uint64_t closed(const costs& a,unsigned ref){uint64_t n=none;for(unsigned k=0;k<4;++k){const auto x=a.state[k]+uint64_t(k!=ref);if(x<n)n=x;}return n;}
struct objective{uint64_t total{},ua{};};
inline objective score(const old::tree& t,const data& d){objective out{};for(unsigned p=0;p<patterns;++p){const auto c=states(t,d,p,t.root);const auto v=closed(c,d.reference(p)),u=uint64_t(c.state[d.reference(p)]!=minimum(c));REQUIRE363(v<=none/d.weights[p]&&u<=none/d.weights[p]);out.total+=v*d.weights[p];out.ua+=u*d.weights[p];}return out;}
inline costs incoming(const old::tree& t,const data& d,unsigned p){costs out{};for(unsigned s=0;s<4;++s)out.state[s]=closed(states(t,d,p,t.root,t.part,int(s)),d.reference(p));return out;}
inline costs outside(const old::tree& t,const data& d,unsigned p){
 int path[old::max_nodes]{};unsigned count{};for(int id=t.part;id>=0;id=t.nodes[unsigned(id)].parent)path[count++]=id;
 costs current{};for(unsigned s=0;s<4;++s)current.state[s]=uint64_t(s!=d.reference(p));
 for(unsigned at=count-1;at;--at){const auto& n=t.nodes[unsigned(path[at])];const auto child=path[at-1];const auto sibling=n.left==child?n.right:n.left;const auto side=states(t,d,p,sibling);costs out{},next{};
  for(unsigned s=0;s<4;++s)out.state[s]=current.state[s]+closed(side,s);
  if(child==t.part)return out;for(unsigned s=0;s<4;++s)next.state[s]=closed(out,s);current=next;
 }fail("outside proper part required",__LINE__);
}
inline bool graph_for(graph& g,memory_budget& memory,const old::tree& t,const data& d,error& e,storage_backend backend){
 const auto sites=d.sites();constexpr char identity[]="app363-literal67-weighted-ambiguity-UA";uint64_t strings=sites+sizeof(identity)-1,alleles{};char names[old::max_leaves][40]{};
 for(unsigned leaf=0;leaf<t.leaves;++leaf){old::name(leaf,names[leaf]);strings+=strlen(names[leaf]);for(unsigned p=0;p<patterns;++p)alleles+=old::population(d.mask(leaf,p))*d.weights[p];}
 const load_options o{.memory=&memory,.storage=backend};
 if(!g.initialize({.nodes=t.count+1,.edges=t.count,.mutations=t.leaves*sites,.alleles=alleles,.strings=strings,.samples=t.leaves},o,e))return false;
 for(uint64_t s=0;s<sites;++s)g.strings[s]=uint8_t("ACGT"[d.reference(d.pattern(s))]);g.reference_sequence={0,sites};uint64_t text=sites;g.reference_id={text,sizeof(identity)-1};
 for(unsigned i=0;i<sizeof(identity)-1;++i)g.strings[text++]=uint8_t(identity[i]);
 for(unsigned leaf=0;leaf<t.leaves;++leaf){g.samples[leaf]={text,strlen(names[leaf])};for(size_t i=0;i<strlen(names[leaf]);++i)g.strings[text++]=uint8_t(names[leaf][i]);auto& n=g.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[leaf];}
 uint64_t edge{},mutation{},allele{};
 const auto add=[&](uint64_t parent,int child,unsigned side){auto& out=g.edges[edge];out={.source_id=int64_t(990000+13*edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=9};++edge;const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;
  for(uint64_t s=0;s<sites;++s){const auto p=d.pattern(s);const auto mask=d.mask(unsigned(leaf),p),ref=d.reference(p);g.mutations[mutation++]={.position=int32_t(s+1),.parent=int32_t(ref),.reference=int32_t(ref),.has_reference=true,.alleles_begin=allele,.allele_count=old::population(mask)};for(unsigned k=0;k<4;++k)if(mask&(1u<<k))g.alleles[allele++]=int32_t(k);++out.mutation_count;}};
 add(0,t.root,0);for(unsigned id=t.leaves;id<t.count;++id){add(id+1,t.nodes[id].left,0);add(id+1,t.nodes[id].right,1);}REQUIRE363(edge==t.count&&mutation==t.leaves*sites&&allele==alleles&&text==strings);return finalize_graph(g,o,e);
}
inline void initialize(rs_fold& out,memory_budget& memory,const old::tree& t,const data& d,storage_backend backend=storage_backend::chain){memory_budget raw{256*mib};{graph g{};error e{};rs_fold_metrics r{};rs_limits l{};l.max_work=1000000000;REQUIRE363(graph_for(g,raw,t,d,e,backend)&&out.initialize(g,{.memory=&memory,.storage=backend},rs_normalization::input_order_left_comb,l,r,e));}REQUIRE363(!raw.current()&&out.observations().class_count()==patterns&&out.observations().site_count()==d.sites());}
inline void observations(const rs_fold& fold,const old::tree& t,const data& d){REQUIRE363(fold.observations().class_count()==patterns&&fold.observations().site_count()==d.sites()&&fold.observations().leaf_count()==t.leaves);error e{};uint64_t site{};
 for(unsigned p=0;p<patterns;++p){const auto id=fold.observations().site_class(site+1);const auto* c=fold.observations().class_info(id);REQUIRE363(c&&c->weight==d.weights[p]&&c->reference==d.reference(p));for(uint64_t s=0;s<d.weights[p];++s)REQUIRE363(fold.observations().site_class(site+s+1)==id);site+=d.weights[p];}
 for(unsigned leaf=0;leaf<t.leaves;++leaf){char expected[40]{};old::name(leaf,expected);const auto n=fold.name(leaf);REQUIRE363(n.size==strlen(expected)&&!memcmp(n.data,expected,n.size));for(uint64_t s=0;s<d.sites();++s){uint8_t mask{};REQUIRE363(fold.mask(leaf,s+1,mask,e)&&mask==d.mask(leaf,d.pattern(s)));}}
}
inline void verify(const rs_fold& fold,const old::tree& t,const data& d){const auto got=old::read_tree(fold);REQUIRE363(old::same_unordered(got,got.root,t,t.root));observations(fold,t,d);const auto truth=score(t,d);memory_budget scratch{64*mib};error e{};rs_score_metrics r{};REQUIRE363(fold.score({},r,e,&scratch)&&r.completed&&r.score==truth.total&&r.ua_score==truth.ua&&!scratch.current());}
}
