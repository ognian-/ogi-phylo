#pragma once

// Independent automatic ALL truth: literal clade/genome roles plus the test's
// ordered-parent tree/Sankoff model, never production search or merging.
#include "weighted_refresh_fixture.hpp"

namespace optimizer_all_test {
using namespace ogi_phylo;
namespace ac=all_collect_test;namespace rf=weighted_refresh_test;
namespace wt=radius_walk_test;namespace fc=final_context_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
inline ac::projection base(){ac::projection out{};for(auto edge:ac::base)out.add(edge);out.finish();return out;}
inline uint64_t minimum(const ac::projection& p,uint64_t* worlds=nullptr){uint64_t scores[16]{},count{},best=none;
  if(!ac::world_scores(p,0,scores,count))return none;for(uint64_t i=0;i<count;++i)if(scores[i]<best)best=scores[i];
  if(worlds)*worlds=count;return best;}
inline bool same(const ac::projection& a,const ac::projection& b){
  if(a.nodes!=b.nodes||a.count!=b.count||a.mutations!=b.mutations)return false;
  for(uint64_t i=0;i<a.count;++i){bool found{};for(uint64_t j=0;j<b.count;++j)
    found|=a.edges[i].parent==b.edges[j].parent&&a.edges[i].child==b.edges[j].child&&
      fc::bits(a.edges[i].weight)==fc::bits(b.edges[j].weight);if(!found)return false;}return true;}

// Match explicit roles by assigned genome, named descendants and child clade
// partition. New graft IDs never become expected biological identities.
inline bool add_tree(const rf::named_tree& input,ac::projection& out){
  const auto& m=input.tree;uint64_t order[wt::capacity]{m.root},size=1,masks[wt::capacity]{},roles[wt::capacity]{};
  int32_t assigned[wt::capacity][3]{};uint64_t score{},ua{};if(!m.score(score,ua,assigned))return false;
  for(uint64_t at=0;at<size;++at)for(uint64_t c=0;c<m.nodes[order[at]].degree;++c){
    if(size==wt::capacity)return false;order[size++]=m.nodes[order[at]].children[c];}
  for(uint64_t at=size;at--;){const auto id=order[at];if(input.names[id])masks[id]=uint64_t{1}<<(input.names[id]-'a');
    else for(uint64_t c=0;c<m.nodes[id].degree;++c)masks[id]|=masks[m.nodes[id].children[c]];}
  for(uint64_t at=0;at<size;++at){const auto id=order[at];const auto& n=m.nodes[id];uint64_t role{};
    for(;role<25;++role){const auto& r=ac::roles[role];
      if(r.name!=input.names[id]||ac::mask(role)!=masks[id]||(role==0)!=(id==m.root))continue;
      bool equal=true;for(unsigned s=0;s<3;++s)equal&=r.states[s]==assigned[id][s];
      const auto degree=uint64_t(bool(r.parts[0]))+bool(r.parts[1]);if(degree!=n.degree)continue;
      for(uint64_t c=0;c<n.degree;++c){const auto part=masks[n.children[c]];equal&=part==r.parts[0]||part==r.parts[1];}if(equal)break;}
    if(role==25)return false;roles[id]=role;}
  for(uint64_t at=1;at<size;++at){const auto id=order[at];out.add({roles[m.nodes[id].parent],roles[id],m.edges[m.nodes[id].incoming].weight});}
  out.finish();return true;}

// Preparations reached by this witness have ONE physical optimum. Recover it
// from literal record costs and lexicographic clades, without a native sampler.
inline bool minimum_tree(const ac::projection& p,rf::named_tree& out){
  uint64_t costs[25]{},counts[25]{};bool ready[25]{};
  for(unsigned pass=0;pass<25;++pass)for(uint64_t role=0;role<25;++role)if(p.present[role]&&!ready[role]){
    bool complete=true;uint64_t total{},product=1;
    for(auto part:ac::roles[role].parts)if(part){uint64_t best=none,ties{};
      for(uint64_t e=0;e<p.count;++e){const auto& a=p.edges[e];if(a.parent!=role||ac::mask(a.child)!=part)continue;
        if(!ready[a.child]){complete=false;continue;}uint64_t cost=costs[a.child];
        for(unsigned s=0;s<3;++s)cost+=ac::roles[role].states[s]!=ac::roles[a.child].states[s];
        if(cost<best){best=cost;ties=counts[a.child];}else if(cost==best)ties+=counts[a.child];}
      if(best==none)complete=false;else{total+=best;product*=ties;}}
    if(complete){ready[role]=true;costs[role]=total;counts[role]=product;}}
  if(!ready[0]||counts[0]!=1)return false;
  out={};auto& m=out.tree;uint64_t order[25]{0},size=1;m.root=0;
  for(uint64_t at=0;at<size;++at){const auto role=order[at];auto& n=m.nodes[at];
    n.active=true;n.kind=role==0?node_kind::ua:ac::roles[role].name?node_kind::leaf:node_kind::inner;
    out.names[at]=ac::roles[role].name;m.active[at]=at;for(unsigned s=0;s<3;++s)n.bases[s]=ac::roles[role].states[s];
    uint64_t parts[2]{ac::roles[role].parts[0],ac::roles[role].parts[1]};
    if(parts[1]&&ac::less(parts[1],parts[0])){const auto v=parts[0];parts[0]=parts[1];parts[1]=v;}
    for(auto part:parts)if(part){uint64_t chosen=none,best=none;
      for(uint64_t e=0;e<p.count;++e){const auto& a=p.edges[e];if(a.parent!=role||ac::mask(a.child)!=part)continue;
        uint64_t cost=costs[a.child];for(unsigned s=0;s<3;++s)cost+=ac::roles[role].states[s]!=ac::roles[a.child].states[s];
        if(cost<best){best=cost;chosen=e;}}
      if(chosen==none||size==25)return false;const auto& a=p.edges[chosen];const auto child=size++,edge=child-1;
      order[child]=a.child;n.children[n.degree++]=child;m.nodes[child].parent=at;m.nodes[child].incoming=edge;m.edges[edge]={at,child,a.weight,true};}}
  m.count=m.slots=m.source_nodes=size;m.edge_slots=size-1;return true;}
struct directed{uint64_t index{},src{},dst{},score{};};
struct stage{uint64_t radius{},baseline{},ua{},pairs{},valid{},profitable{},last_index{},last_src{},last_dst{},last_score{};
  directed moves[6]{};ac::projection after{};};
struct trajectory{stage stages[3]{};ac::projection output{};uint64_t baselines{},alternatives{},refreshes{},pre_objective{};};
inline bool ladder(bool refresh,unsigned stages,trajectory& result){
  if(!stages||stages>3)return false;result={};result.output=base();result.pre_objective=minimum(result.output);
  rf::named_tree raw{},current{};if(!minimum_tree(result.output,raw)||!rf::canonical_fitch(raw,current))return false;
  for(unsigned s=0;s<stages;++s){auto& expected=result.stages[s];expected.radius=uint64_t{2}<<s;
    int32_t assigned[wt::capacity][3]{};if(!current.tree.score(expected.baseline,expected.ua,assigned))return false;
    if(!add_tree(current,result.output))return false;++result.baselines;
    wt::pair pairs[wt::pair_capacity]{};size_t count{};if(!current.tree.enumerate(expected.radius,pairs,count))return false;expected.pairs=count;
    for(uint64_t i=0;i<count;++i)if(pairs[i].valid){++expected.valid;if(pairs[i].score>=expected.baseline)continue;
      auto changed=current;changed.tree.apply(pairs[i].src,pairs[i].dst);if(!add_tree(changed,result.output))return false;
      if(expected.profitable==6)return false;expected.moves[expected.profitable++]={i,pairs[i].src,pairs[i].dst,pairs[i].score};
      ++result.alternatives;expected.last_index=i;expected.last_src=pairs[i].src;expected.last_dst=pairs[i].dst;expected.last_score=pairs[i].score;}
    expected.after=result.output;
    if(refresh&&expected.profitable&&s+1<stages){if(!minimum_tree(result.output,raw)||!rf::canonical_fitch(raw,current))return false;++result.refreshes;}}
  return true;}
inline ac::projection refresh_expected(){auto out=rf::complete();
  // Reverse b<->DE at R2 lowers BCDE->c; reverse b<->e after refresh lowers
  // BDE->d. Both are physical inputs even though each repeats a topology.
  for(uint64_t e=0;e<out.count;++e)if((out.edges[e].parent==14&&out.edges[e].child==7)||
      (out.edges[e].parent==15&&out.edges[e].child==8))out.edges[e].weight=1;return out;}
inline fc::model proper_source(unsigned exterior){auto m=fc::four();for(unsigned n=1;n<8;++n)m.state[n][0]=1;m.state[1][0]=uint8_t(exterior);return m;}
inline fc::model proper_expected(){fc::model m{};m.nodes=9;for(unsigned n=1;n<9;++n)m.state[n][0]=1;m.state[2][0]=2;
  for(unsigned n=5;n<9;++n)m.name[n]=uint8_t('a'+n-5);
  const fc::arc arcs[]{{0,1,0,11},{0,2,0,11},{1,3,0,-0.0f},{1,8,1,14},{2,3,0,-0.0f},{2,8,1,14},
    {3,4,0,17},{3,7,1,18},{4,5,0,19},{4,6,1,20}};for(auto a:arcs)fc::add(m,a.parent,a.child,a.clade,a.weight);return m;}
} // namespace optimizer_all_test
