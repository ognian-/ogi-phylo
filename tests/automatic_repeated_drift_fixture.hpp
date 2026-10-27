#pragma once
// Source-first topology/Sankoff/RNG truth; no production sampler/search/merge
// constructs expectations. Ordinary pc=nc=0 is an explicit baseline-only policy.
#include "automatic_rounds_drift_fixture.hpp"
namespace repeated_drift_test {
using namespace ogi_phylo;
namespace dt=automatic_rounds_drift_test;namespace rf=weighted_refresh_test;
namespace wt=radius_walk_test;namespace cp=checkpoint_test;namespace ac=all_collect_test;
// Random proposals alone admit a binary sibling regraft. The default pure
// SPR model remains a nonnoop oracle for every collector/walk test.
inline bool binary_sibling(const wt::model& m,uint64_t src,uint64_t dst){
  return src<m.slots&&dst<m.slots&&src!=dst&&m.nodes[src].active&&m.nodes[dst].active&&src!=m.root&&dst!=m.root&&
    m.nodes[src].parent==m.nodes[dst].parent&&m.nodes[src].parent!=wt::none&&m.nodes[m.nodes[src].parent].degree==2;
}
inline bool random_valid(const wt::model& m,uint64_t src,uint64_t dst){return m.valid(src,dst)||binary_sibling(m,src,dst);}
inline bool random_apply(wt::model& m,uint64_t src,uint64_t dst){
  if(!binary_sibling(m,src,dst)){if(!m.valid(src,dst))return false;m.apply(src,dst);return true;}
  if(m.slots==wt::capacity||m.edge_slots>4*wt::capacity-3)return false;
  const auto parent=m.nodes[src].parent,grand=m.nodes[parent].parent,graft=m.slots++;
  m.edges[m.nodes[src].incoming].active=m.edges[m.nodes[dst].incoming].active=m.edges[m.nodes[parent].incoming].active=false;
  m.remove(grand,parent);m.nodes[parent].active=false;uint64_t at{};while(at<m.count&&m.active[at]!=parent)++at;if(at==m.count)return false;
  m.active[at]=m.active[--m.count];m.nodes[graft]={};m.nodes[graft].active=true;m.nodes[graft].kind=node_kind::inner;
  for(unsigned site=0;site<3;++site)m.nodes[graft].bases[site]=m.nodes[grand].bases[site];
  m.active[m.count++]=graft;m.add(grand,graft);m.add(graft,dst);m.add(graft,src);return true;
}
inline cp::union_model base(){cp::union_model out{};out.nodes=11;out.edges=12;out.inputs=1;out.source_nodes=11;out.source_edges=12;
  for(uint64_t n=0;n<11;++n){auto& r=out.roles[n];r.kind=!n?node_kind::ua:ac::roles[n].name?node_kind::leaf:node_kind::inner;
    r.name=ac::roles[n].name;r.leaves=ac::mask(n);for(unsigned s=0;s<3;++s)r.bases[s]=ac::roles[n].states[s];
    for(auto p:ac::roles[n].parts)if(p)r.parts[r.degree++]=p;cp::union_model::sort(r);}
  for(uint64_t e=0;e<12;++e)out.arcs[e]={ac::base[e].parent,ac::base[e].child,ac::base[e].weight};return out;}
// The mature model's bool name mapping covers six/tiny inputs. These actual
// five-leaf/current BFS generations instead carry explicit literal names.
inline bool add_named(cp::union_model& out,const rf::named_tree& source){const auto& m=source.tree;
  int32_t assigned[wt::capacity][3]{};uint64_t score{},ua{},order[wt::capacity]{m.root},size=1,masks[wt::capacity]{},map[wt::capacity]{};
  if(!m.score(score,ua,assigned))return false;
  for(uint64_t n=0;n<size;++n)for(uint64_t c=0;c<m.nodes[order[n]].degree;++c)order[size++]=m.nodes[order[n]].children[c];
  if(size!=m.count)return false;
  for(uint64_t at=size;at--;){const auto id=order[at];const auto& n=m.nodes[id];cp::role want{};want.kind=n.kind;want.name=source.names[id];
    if(want.name)masks[id]=uint64_t{1}<<(want.name-'a');
    for(uint64_t c=0;c<n.degree;++c){want.parts[want.degree++]=masks[n.children[c]];masks[id]|=masks[n.children[c]];}
    want.leaves=masks[id];for(unsigned s=0;s<3;++s)want.bases[s]=assigned[id][s];cp::union_model::sort(want);
    uint64_t found{};while(found<out.nodes&&!cp::union_model::equal(out.roles[found],want))++found;
    if(found==out.nodes){if(found==64)return false;out.roles[out.nodes++]=want;}map[id]=found;}
  for(uint64_t e=0;e<m.edge_slots;++e)if(m.edges[e].active){const auto& a=m.edges[e];const auto p=map[a.parent],c=map[a.child];uint64_t found{};
    while(found<out.edges&&(out.arcs[found].parent!=p||out.arcs[found].child!=c))++found;
    if(found==out.edges){if(found==128)return false;out.arcs[out.edges++]={p,c,a.weight};}else if(a.weight<out.arcs[found].weight)out.arcs[found].weight=a.weight;}
  ++out.inputs;out.source_nodes+=m.count;out.source_edges+=m.count-1;return true;}
inline rf::named_tree fresh_retry(){rf::named_tree out{};auto& m=out.tree;m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  constexpr uint64_t parents[]{0,1,1,2,2,3,3,7,7};constexpr float weights[]{1,1,4,1,1,7,6,8,9};
  constexpr uint8_t names[]{0,0,0,0,'a','b','c',0,'d','e'};
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:names[n]?node_kind::leaf:node_kind::inner;out.names[n]=names[n];}
  m.nodes[5].bases[0]=m.nodes[9].bases[0]=1;constexpr unsigned c[]{5,7,8,9};for(auto n:c)m.nodes[n].bases[1]=1;
  for(uint64_t e=0;e<9;++e){const auto n=e+1;m.edges[e]={parents[e],n,weights[e],true};m.nodes[n].parent=parents[e];m.nodes[n].incoming=e;m.nodes[parents[e]].children[m.nodes[parents[e]].degree++]=n;}return out;}
inline bool repeated(cp::union_model& out){out=base();auto a=rf::initial();
  for(unsigned i=0;i<4;++i)if(!add_named(out,a))return false; // Three normal + first drift baselines.
  uint64_t rng=wt::keyed(2718,8),spent{};cp::step step{};
  if(!cp::advance(a.tree,rng,spent,{3,64,1,2718,0,0},step)||step.scan.chosen!=1||step.scan.ordinal||step.score!=4||
      step.scan.pairs[1].src!=2||step.scan.pairs[1].dst!=4||step.scan.initial_rng!=8410054490953920788ULL||
      rng!=1364025236567567657ULL||wt::mix(rng)!=17372864650643518520ULL||!add_named(out,a))return false;
  dt::strict_scan scan{};if(!dt::strict(a.tree,2,scan)||scan.profitable||out.nodes!=16||out.edges!=25||out.mutations()!=18||dt::minimum(out)!=4)return false;
  auto b=fresh_retry();const auto before=out.nodes;if(!add_named(out,b)||out.nodes!=before||out.edges!=25)return false;
  rng=wt::keyed(2718,9);spent=0;
  if(!cp::advance(b.tree,rng,spent,{3,64,1,2718,0,0},step)||step.scan.count!=32||step.scan.scored!=24||step.scan.eligible!=18||
      step.scan.chosen!=25||step.scan.ordinal!=17||step.scan.pairs[25].src!=7||step.scan.pairs[25].dst!=5||step.score!=3||step.ua||
      step.scan.initial_rng!=12379907554015786218ULL||rng!=5333878299629433087ULL||wt::mix(rng)!=5459070302228738177ULL||!add_named(out,b))return false;
  if(!dt::strict(b.tree,2,scan)||scan.best.candidate_index!=7||scan.best.src!=5||scan.best.dst!=9||scan.best.score!=2)return false;
  b.tree.apply(5,9);return add_named(out,b)&&add_named(out,b)&&out.inputs==10&&out.source_nodes==101&&out.source_edges==93&&
    out.nodes==22&&out.edges==39&&out.mutations()==23&&dt::minimum(out)==2;}
inline bool early(cp::union_model& out){out=base();auto m=rf::initial();for(unsigned i=0;i<4;++i)if(!add_named(out,m))return false;
  uint64_t rng=wt::keyed(2718,24),spent{};cp::step step{};dt::strict_scan scan{};
  if(!cp::advance(m.tree,rng,spent,{3,64,1,2718,0,0},step)||step.scan.chosen!=8||!add_named(out,m)||
      !dt::strict(m.tree,8,scan)||scan.best.candidate_index!=9||scan.best.src!=4||scan.best.dst!=9)return false;
  m.tree.apply(4,9);return add_named(out,m)&&add_named(out,m)&&out.inputs==8&&out.source_nodes==81&&out.source_edges==75&&
    out.nodes==19&&out.edges==31&&out.mutations()==20&&dt::minimum(out)==2;}
inline rf::named_tree local_retry(){rf::named_tree out{};auto& m=out.tree;m.slots=m.count=m.source_nodes=11;m.edge_slots=10;
  constexpr uint64_t parents[]{0,1,1,2,2,3,3,3,4,4};constexpr float weights[]{-0.0f,1,4,1,1,1,9,10,5,7};
  constexpr uint8_t names[]{0,0,0,0,0,'b','c','d','f','a','e'};
  for(uint64_t n=0;n<11;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:names[n]?node_kind::leaf:node_kind::inner;
    out.names[n]=names[n];if(n)m.nodes[n].bases[1]=1;}
  constexpr unsigned c[]{3,6,7,8};for(auto n:c)m.nodes[n].bases[0]=1;
  for(uint64_t e=0;e<10;++e){const auto n=e+1;m.edges[e]={parents[e],n,weights[e],true};m.nodes[n].parent=parents[e];m.nodes[n].incoming=e;m.nodes[parents[e]].children[m.nodes[parents[e]].degree++]=n;}return out;}
inline bool local(cp::union_model& out){out={};rf::named_tree m{};if(!dt::literal_tree(dt::six(),m.tree))return false;
  constexpr uint8_t names[]{'a','b','e','c','d','f'};for(unsigned n=0;n<6;++n)m.names[4+n]=names[n];
  for(unsigned i=0;i<4;++i)if(!add_named(out,m))return false; // BASE, two normal baselines, first drift baseline.
  uint64_t rng=wt::keyed(2718,12),spent{};cp::step step{};dt::strict_scan scan{};
  if(!cp::advance(m.tree,rng,spent,{3,64,1,2718,1,1},step)||step.scan.chosen!=17||step.scan.ordinal!=15||step.score!=3||step.ua!=1||
      spent!=1||!add_named(out,m)||!dt::strict(m.tree,3,scan)||scan.best.candidate_index!=17||scan.best.src!=5||scan.best.dst!=2)return false;
  m.tree.apply(5,2);if(!add_named(out,m)||out.nodes!=15||out.edges!=22||out.mutations()!=5||dt::minimum(out)!=2)return false;
  auto next=local_retry();if(!add_named(out,next))return false;rng=wt::keyed(2718,13);spent=0;
  if(!cp::advance(next.tree,rng,spent,{3,64,1,2718,1,1},step)||step.scan.count!=42||step.scan.scored!=36||step.scan.eligible!=36||
      step.scan.chosen!=3||step.scan.ordinal!=2||step.scan.pairs[3].src!=2||step.scan.pairs[3].dst!=8||step.score!=3||step.ua!=2||
      spent!=1||step.scan.initial_rng!=15902635496106742224ULL||rng!=8856606241720389093ULL||!add_named(out,next)||
      !dt::strict(next.tree,3,scan)||scan.profitable)return false;
  return out.inputs==8&&out.source_nodes==84&&out.source_edges==76&&out.nodes==17&&out.edges==28&&out.mutations()==8&&dt::minimum(out)==2;}
} // namespace repeated_drift_test
