#pragma once
// App372 independent original: completed literal SPR geometry is transport;
// all new expected numbers below enumerate free four-state internal labels.
#include "rs_local_spr_original_fixture.hpp"
#include <ogi_phylo/rs_local_spr_search.hpp>
#include <limits.h>
#include <initializer_list>
namespace batch372 {
using namespace ogi_phylo;
namespace old=local357;
using tree=old::tree;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__,infinity=uint64_t{1}<<50;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* expression,int line){fprintf(stderr,"App372 batch:%d %s phase=%s\n",line,expression,phase);abort();}
#define CHECK372(x) do{if(!(x))::batch372::fail(#x,__LINE__);}while(false)
inline uint64_t add(uint64_t a,uint64_t b){CHECK372(b<=none-a);return a+b;}
inline uint64_t multiply(uint64_t a,uint64_t b){CHECK372(!a||b<=none/a);return a*b;}
struct data {
 uint64_t weight[8]{2,5,1,3,7,4,6,9};
 uint8_t reference[8]{0,1,3,0,2,1,2,3},masks[32][8]{};
 explicit data(unsigned leaves=6,unsigned rotation=0,unsigned mode=0){
  CHECK372(leaves<=32&&rotation<4);
  constexpr uint8_t columns[8][6]{{2,1,2,1,1,2},{1,2,1,2,2,1},{3,5,10,15,9,6},{1,1,1,1,2,2},
    {1,1,1,1,2,1},{2,2,2,2,8,8},{1,4,1,4,5,15},{15,15,15,15,2,8}};
  for(unsigned p=0;p<8;++p){reference[p]=uint8_t((reference[p]+rotation)%4);
   for(unsigned l=0;l<leaves;++l){const auto value=mode==1?uint8_t{1}:mode==2?uint8_t{15}:columns[p][l%6];uint8_t mask{};
    for(unsigned s=0;s<4;++s)if(value&(1u<<s))mask|=uint8_t(1u<<((s+rotation)%4));masks[l][p]=mask;}}
 }
 uint64_t sites()const{uint64_t n{};for(auto w:weight)n=add(n,w);return n;}
 unsigned pattern(uint64_t site)const{for(unsigned p=0;p<8;++p){if(site<weight[p])return p;site-=weight[p];}fail("site in range",__LINE__);}
};
struct objective {uint64_t total{},ua{},class_cost[8]{},class_ua[8]{};};
struct states {uint64_t value[4]{infinity,infinity,infinity,infinity};};
// Enumerate 4^(number of free internal labels), rather than applying any
// inside/outside recurrence. Terminal labels are minimized explicitly over
// their allowed original mask at each edge. The real root is free.
inline states literal_states(const tree& t,const data& d,unsigned pattern,int selected_root){
 unsigned internal[old::max_nodes]{},count{};int label[old::max_nodes]{};
 const auto collect=[&](auto&& self,int at)->void{const auto& n=t.nodes[unsigned(at)];CHECK372(n.live);
  if(n.leaf>=0)return;CHECK372(count<old::max_nodes);internal[count++]=unsigned(at);self(self,n.left);self(self,n.right);};collect(collect,selected_root);
 states out{};
 if(!count){const auto mask=d.masks[unsigned(t.nodes[unsigned(selected_root)].leaf)][pattern];for(unsigned s=0;s<4;++s)out.value[s]=(mask&(1u<<s))?0:infinity;return out;}
 CHECK372(count<16);const uint64_t assignments=uint64_t{1}<<(2*count);
 for(uint64_t code=0;code<assignments;++code){auto word=code;for(unsigned i=0;i<count;++i){label[internal[i]]=int(word&3);word>>=2;}
  uint64_t cost{};
  for(unsigned i=0;i<count;++i){const auto& parent=t.nodes[internal[i]];const int children[]{parent.left,parent.right};
   for(int child:children){const auto& n=t.nodes[unsigned(child)];if(n.leaf<0)cost+=label[internal[i]]!=label[unsigned(child)];
    else {uint64_t edge=infinity;for(unsigned s=0;s<4;++s)if(d.masks[unsigned(n.leaf)][pattern]&(1u<<s)){const uint64_t x=unsigned(label[internal[i]])!=s;if(x<edge)edge=x;}cost=add(cost,edge);}}}
  const auto root=unsigned(label[unsigned(selected_root)]);if(cost<out.value[root])out.value[root]=cost;
 }
 return out;
}
inline objective score(const tree& t,const data& d){objective out{};for(unsigned p=0;p<8;++p){const auto row=literal_states(t,d,p,t.root);auto free=row.value[0],closed=infinity;
 for(unsigned s=0;s<4;++s){if(row.value[s]<free)free=row.value[s];const auto value=add(row.value[s],s!=d.reference[p]);if(value<closed)closed=value;}
 out.class_cost[p]=closed;out.class_ua[p]=row.value[d.reference[p]]!=free;
 out.total=add(out.total,multiply(closed,d.weight[p]));out.ua=add(out.ua,multiply(out.class_ua[p],d.weight[p]));}return out;}
inline unsigned population(uint8_t mask){unsigned count{};for(unsigned s=0;s<4;++s)count+=bool(mask&(1u<<s));return count;}
inline bool graph_for(graph& g,memory_budget& owner,const tree& t,const data& d,error& e){
 constexpr char identity[]="App372 independent full-four-state batch original";const auto sites=d.sites();
 uint64_t strings=add(sites,sizeof(identity)-1),alleles{};char names[32][40]{};
 for(unsigned l=0;l<t.leaves;++l){CHECK372(snprintf(names[l],sizeof(names[l]),"batch372-leaf-%03u",l)>0);strings=add(strings,strlen(names[l]));
  for(unsigned p=0;p<8;++p)alleles=add(alleles,multiply(population(d.masks[l][p]),d.weight[p]));}
 load_options o{.memory=&owner};
 if(!g.initialize({.nodes=t.count+1,.edges=t.count,.mutations=multiply(t.leaves,sites),.alleles=alleles,.strings=strings,.samples=t.leaves},o,e))return false;
 for(uint64_t site=0;site<sites;++site)g.strings[site]=uint8_t("ACGT"[d.reference[d.pattern(site)]]);g.reference_sequence={0,sites};uint64_t at=sites;
 g.reference_id={at,sizeof(identity)-1};for(unsigned i=0;i<sizeof(identity)-1;++i)g.strings[at++]=uint8_t(identity[i]);
 for(unsigned l=0;l<t.leaves;++l){g.samples[l]={at,strlen(names[l])};for(size_t i=0;i<strlen(names[l]);++i)g.strings[at++]=uint8_t(names[l][i]);
  auto& n=g.nodes[l+1];n.samples_begin=l;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[l];}
 uint64_t edge{},mutation{},allele{};
 const auto emit=[&](uint64_t parent,int child,unsigned side){auto& out=g.edges[edge];out={.source_id=int64_t(372000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=13};++edge;
  const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;
  for(uint64_t site=0;site<sites;++site){const auto p=d.pattern(site);const auto mask=d.masks[unsigned(leaf)][p];
   g.mutations[mutation++]={.position=int32_t(site+1),.parent=int32_t(d.reference[p]),.reference=int32_t(d.reference[p]),.has_reference=true,.alleles_begin=allele,.allele_count=population(mask)};
   for(unsigned s=0;s<4;++s)if(mask&(1u<<s))g.alleles[allele++]=int32_t(s);++out.mutation_count;}};
 emit(0,t.root,0);for(unsigned i=t.leaves;i<t.count;++i){emit(i+1,t.nodes[i].left,0);emit(i+1,t.nodes[i].right,1);}
 CHECK372(edge==t.count&&mutation==multiply(t.leaves,sites)&&allele==alleles&&at==strings);return finalize_graph(g,o,e);
}
inline void initialize(rs_fold& fold,memory_budget& memory,const tree& t,const data& d){memory_budget raw{256*mib};{graph g{};error e{};rs_fold_metrics m{};CHECK372(graph_for(g,raw,t,d,e));CHECK372(fold.initialize(g,{.memory=&memory},rs_normalization::input_order_left_comb,{1000000000},m,e));}CHECK372(!raw.current());}
inline bool clade_present(const tree& t,uint64_t members){for(unsigned i=0;i<t.count;++i)if(t.nodes[i].live&&old::members(t,int(i))==members)return true;return false;}
struct protection {uint64_t members[16]{};unsigned count{};};
inline bool preserves(const tree& t,const protection& p){for(unsigned i=0;i<p.count;++i)if(!clade_present(t,p.members[i]))return false;return true;}
inline tree apply(const tree& t,old::move move){int bridge{};return old::graft(t,old::residual(t,move.cut,bridge),move.cut,move.target);}
struct oracle {tree best{};objective seed{},value{};old::moves raw{};unsigned order[256]{},eligible{};uint64_t cut{none},target{none};};
inline oracle predict(const tree& t,const data& d,const uint64_t (&ids)[old::max_nodes],const protection& p){oracle out{};out.best=t;out.seed=out.value=score(t,d);out.raw=old::enumerate(t);
 for(unsigned i=0;i<out.raw.count;++i)out.order[i]=i;
 for(unsigned i=0;i<out.raw.count;++i)for(unsigned j=i+1;j<out.raw.count;++j){const auto a=out.raw.rows[out.order[i]],b=out.raw.rows[out.order[j]];
  if(ids[b.cut]<ids[a.cut]||(ids[b.cut]==ids[a.cut]&&ids[b.target]<ids[a.target])){const auto swap=out.order[i];out.order[i]=out.order[j];out.order[j]=swap;}}
 for(unsigned n=0;n<out.raw.count;++n){const auto move=out.raw.rows[out.order[n]];const auto candidate=apply(t,move);if(!preserves(candidate,p))continue;++out.eligible;const auto value=score(candidate,d);
  if(value.total<out.value.total){out.value=value;out.best=candidate;out.cut=ids[move.cut];out.target=ids[move.target];}}
 return out;
}
inline void verify(const rs_fold& actual,const tree& expected,const data& d){const auto observed=old::read_tree(actual);CHECK372(old::same_unordered(observed,observed.root,expected,expected.root));error e{};
 CHECK372(actual.observations().site_count()==d.sites()&&actual.observations().leaf_count()==expected.leaves);
 for(unsigned l=0;l<expected.leaves;++l)for(uint64_t site=0;site<d.sites();++site){uint8_t mask{};CHECK372(actual.mask(l,site+1,mask,e)&&mask==d.masks[l][d.pattern(site)]);}
 const auto truth=score(expected,d);memory_budget query{64*mib};rs_score_metrics m{};CHECK372(actual.score({1000000000},m,e,&query)&&m.completed&&m.score==truth.total&&m.ua_score==truth.ua&&!query.current());}
} // namespace batch372
