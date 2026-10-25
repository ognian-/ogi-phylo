#pragma once
#include "ua_free_sampling_fixture.hpp"
#include "weighted_refresh_fixture.hpp"
namespace ua_free_optimizer_test {
using namespace ogi_phylo;
namespace uf=ua_free_sampling_test;
namespace fc=final_context_test;
namespace wt=radius_walk_test;
inline fc::model model(bool enriched,bool profitable=false,bool nested=false) {
  const auto input=uf::model(uf::kind::reversal); fc::model out{}; out.nodes=input.nodes;
  for (uint64_t n=0;n<input.nodes;++n) { out.name[n]=input.name[n]; for (unsigned p=0;p<3;++p) out.state[n][p]=input.state[n][p]; }
  for (uint64_t e=0;e<input.edges;++e) { const auto& a=input.arcs[e]; fc::add(out,a.parent,a.child,a.clade,a.weight); }
  if (enriched || profitable) {
    out.nodes=8; out.state[7][0]=1; fc::add(out,0,7,0,-0.0f);
    for (uint64_t n=3;n<7;++n) fc::add(out,7,n,n-3,input.arcs[2+n-3].weight);
  }
  if (profitable) {
    out.nodes=10; out.state[8][0]=1; for (unsigned p=0;p<3;++p) out.state[9][p]=1;
    fc::add(out,0,8,0,-0.0f); fc::add(out,8,9,0,1); fc::add(out,8,5,1,input.arcs[4].weight);
    fc::add(out,8,6,2,input.arcs[5].weight); fc::add(out,9,3,0,1); fc::add(out,9,4,1,1);
  }
  if (nested) {
    out.nodes=12; out.state[11][0]=1;
    fc::add(out,0,10,0,-0.0f); fc::add(out,10,11,0,1); fc::add(out,10,6,1,input.arcs[5].weight);
    fc::add(out,11,9,0,1); fc::add(out,11,5,1,1);
  }
  return out;
}
inline wt::model star() {
  wt::model m{}; m.root=0; m.slots=m.count=m.source_nodes=6; m.edge_slots=5;
  for (uint64_t n=0;n<6;++n) { m.active[n]=n; m.nodes[n].active=true; m.nodes[n].kind=!n ? node_kind::ua : n==1 ? node_kind::inner : node_kind::leaf; }
  m.nodes[1].bases[0]=m.nodes[4].bases[0]=1;
  for (uint64_t n=2;n<4;++n) for (unsigned p=0;p<3;++p) m.nodes[n].bases[p]=1;
  constexpr uint64_t parents[]{0,1,1,1,1}; constexpr float weights[]{-0.0f,5.5f,6,6.5f,7};
  for (uint64_t e=0;e<5;++e) { const auto n=e+1; m.edges[e]={parents[e],n,weights[e],true};
    m.nodes[n].parent=parents[e]; m.nodes[n].incoming=e; m.nodes[parents[e]].children[m.nodes[parents[e]].degree++]=n; }
  return m;
}
inline bool witness() {
  auto m=star(); uint64_t score{},ua{}; int32_t assigned[wt::capacity][3]{};
  if (!m.score(score,ua,assigned) || score!=6 || ua!=1) return false;
  wt::pair pairs[wt::pair_capacity]{}; size_t count{}; if (!m.enumerate(2,pairs,count)) return false;
  wt::pair best{}; bool found{};
  for (uint64_t i=0;i<count;++i) if (pairs[i].valid && (!found || pairs[i].score<best.score ||
      (pairs[i].score==best.score && (pairs[i].src<best.src || (pairs[i].src==best.src && pairs[i].dst<best.dst))))) { best=pairs[i]; found=true; }
  if (!found || best.score!=4 || best.src!=2 || best.dst!=3) return false;
  m.apply(2,3); if (!m.score(score,ua,assigned) || score!=4 || ua!=1 || model(true,true).edges!=21) return false;
  // Rebuild the actual canonical fresh-Fitch BFS before the next R2 scan.
  // AB is now node2, c node3 and d node4. Grafting AB onto c creates ABC;
  // its root can be AAA, so the full score drops while exclusion stays3.
  weighted_refresh_test::named_tree first{},canonical{}; first.tree=m;
  first.names[2]='a'; first.names[3]='b'; first.names[4]='c'; first.names[5]='d';
  if (!weighted_refresh_test::canonical_fitch(first,canonical)) return false;
  count=0; found=false; best={}; if (!canonical.tree.enumerate(2,pairs,count)) return false;
  for (uint64_t i=0;i<count;++i) if (pairs[i].valid && (!found || pairs[i].score<best.score ||
      (pairs[i].score==best.score && (pairs[i].src<best.src || (pairs[i].src==best.src && pairs[i].dst<best.dst))))) { best=pairs[i]; found=true; }
  if (!found || best.score!=3 || best.src!=2 || best.dst!=3) return false;
  canonical.tree.apply(best.src,best.dst);
  return canonical.tree.score(score,ua,assigned) && score==3 && ua==0 && model(true,true,true).edges==26;
}
} // namespace ua_free_optimizer_test
