#pragma once
// Independent bounded drift truth. The positive graph is the already literal
// CT two-step descent; local six-taxon fanout alone does NOT lower GLOBAL DP.
#include "weighted_refresh_fixture.hpp"
#include "budgeted_command_fixture.hpp"

namespace automatic_rounds_drift_test {
using namespace ogi_phylo;
namespace wt=radius_walk_test;namespace cp=checkpoint_test;
namespace ac=all_collect_test;namespace rf=weighted_refresh_test;
namespace fc=final_context_test;
constexpr uint64_t mib=uint64_t{1}<<20;
inline bool literal_tree(const fc::model& source,wt::model& out){
  out={};out.slots=out.count=out.source_nodes=source.nodes;out.edge_slots=source.edges;
  for(uint64_t n=0;n<source.nodes;++n){out.active[n]=n;auto& v=out.nodes[n];v.active=true;
    v.kind=!n?node_kind::ua:source.name[n]?node_kind::leaf:node_kind::inner;
    for(unsigned p=0;p<3;++p)v.bases[p]=source.state[n][p];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];out.edges[e]={a.parent,a.child,a.weight,true};
    out.nodes[a.parent].children[out.nodes[a.parent].degree++]=a.child;
    out.nodes[a.child].parent=a.parent;out.nodes[a.child].incoming=e;}
  return source.edges+1==source.nodes;
}
inline fc::model six(){fc::model m{};m.nodes=10;
  for(unsigned n=1;n<10;++n)m.state[n][1]=1;
  constexpr unsigned c[]{3,7,8,9};for(auto n:c)m.state[n][0]=1;
  constexpr uint8_t names[]{'a','b','e','c','d','f'};for(unsigned n=0;n<6;++n)m.name[4+n]=names[n];
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,3);fc::add(m,1,3,1,4);
  for(unsigned n=0;n<3;++n)fc::add(m,2,4+n,n,float(5+n));
  for(unsigned n=0;n<3;++n)fc::add(m,3,7+n,n,float(8+n));return m;
}
inline uint64_t minimum_node(const cp::union_model& m,uint64_t n){
  uint64_t total{};const auto& role=m.roles[n];
  for(uint64_t p=0;p<role.degree;++p){uint64_t best=__UINT64_MAX__;
    for(uint64_t e=0;e<m.edges;++e)if(m.arcs[e].parent==n&&m.roles[m.arcs[e].child].leaves==role.parts[p]){
      const auto child=m.arcs[e].child;uint64_t cost=minimum_node(m,child);
      for(unsigned s=0;s<3;++s)cost+=role.bases[s]!=m.roles[child].bases[s];if(cost<best)best=cost;}
    if(best==__UINT64_MAX__)return best;total+=best;}return total;
}
inline uint64_t minimum(const cp::union_model& m){for(uint64_t n=0;n<m.nodes;++n)
  if(m.roles[n].kind==node_kind::ua)return minimum_node(m,n);return __UINT64_MAX__;}
struct strict_scan{uint64_t pairs{},valid{},profitable{};radius_spr_rank best{};bool selected{};};
inline bool strict(const wt::model& source,uint64_t radius,strict_scan& out){
  out={};uint64_t baseline{},ua{};int32_t assigned[wt::capacity][3]{};
  if(!source.score(baseline,ua,assigned))return false;
  wt::pair pairs[wt::pair_capacity]{};size_t count{};if(!source.enumerate(radius,pairs,count))return false;out.pairs=count;
  for(uint64_t i=0;i<count;++i){const auto& p=pairs[i];if(!p.valid)continue;++out.valid;if(p.score>=baseline)continue;++out.profitable;
    if(!out.selected||p.score<out.best.score||(p.score==out.best.score&&(p.src<out.best.src||(p.src==out.best.src&&p.dst<out.best.dst)))){
      out.selected=true;out.best={.candidate_index=i,.src=p.src,.dst=p.dst,.lca=p.lca,.score=p.score,.ua_score=p.ua};}}
  return true;
}
inline bool global_witness(){auto m=weighted_radii_test::fixed();uint64_t rng=wt::keyed(2718,24),spent{};cp::step step{};
  if(!cp::advance(m,rng,spent,{3,64,1,2718,0,0},step)||!step.scan.committed||step.scan.count!=28||step.scan.scored!=20||
    step.scan.eligible!=20||step.scan.ordinal!=5||step.scan.chosen!=8||step.scan.pairs[8].src!=4||step.scan.pairs[8].dst!=7||
    step.scan.initial_rng!=9109387391542208827ULL||step.scan.draws!=1||step.score!=3||step.ua||spent||
    rng!=2063358137155855696ULL||wt::mix(rng)!=13115820375857217085ULL||m.slots!=31||m.edge_slots!=93)return false;
  strict_scan scan{};if(!strict(m,8,scan)||scan.pairs!=32||scan.valid!=24||scan.profitable!=2||
    scan.best.candidate_index!=9||scan.best.src!=4||scan.best.dst!=9||scan.best.lca!=30||scan.best.score!=2||scan.best.ua_score)return false;
  m.apply(scan.best.src,scan.best.dst);uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};
  if(!m.score(score,ua,assigned)||score!=2||ua)return false;
  uint64_t worlds[16]{},count{};const auto p=rf::complete();if(!ac::world_scores(p,0,worlds,count))return false;
  uint64_t best=__UINT64_MAX__;for(uint64_t i=0;i<count;++i)if(worlds[i]<best)best=worlds[i];
  return p.nodes==19&&p.count==31&&p.mutations==20&&best==2;
}
// Initial six source, TWO ordinary baselines, drift baseline, then the actual
// paid endpoint and strict replay. No native sampler/search/merge is called.
inline bool local_only(cp::union_model& all,bool blocked=false){all={};wt::model m{};
  if(!literal_tree(six(),m))return false;
  for(unsigned i=0;i<4;++i)if(!all.add(m,true))return false;
  uint64_t rng=wt::keyed(2718,12),spent{};cp::step step{};
  if(!cp::advance(m,rng,spent,{3,64,1,2718,1,blocked?0u:1u},step))return false;
  if(step.scan.chosen!=17||step.scan.ordinal!=15||step.scan.baseline!=2||step.scan.ua!=1||step.scan.draws!=1||
    step.scan.initial_rng!=12148330096570671141ULL||rng!=5102300842184318010ULL||wt::mix(rng)!=7075304699113898157ULL)return false;
  if(blocked)return step.blocked&&!spent&&!step.scan.committed&&all.inputs==4&&all.source_nodes==40&&all.source_edges==36&&
    all.nodes==10&&all.edges==9&&all.mutations()==2&&minimum(all)==2;
  if(!step.scan.committed||step.score!=3||step.ua!=1||!all.add(m,true))return false;
  strict_scan scan{};if(!strict(m,3,scan)||scan.profitable!=1||scan.best.src!=5||scan.best.dst!=2||scan.best.score!=2)return false;
  m.apply(scan.best.src,scan.best.dst);return all.add(m,true)&&all.inputs==6&&all.source_nodes==62&&all.source_edges==56&&
    all.nodes==15&&all.edges==22&&all.mutations()==5&&minimum(all)==2;
}
} // namespace automatic_rounds_drift_test
