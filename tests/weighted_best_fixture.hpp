#pragma once
// Independent ordered-tree/Sankoff and partition oracle, never production
// scoring, novelty or candidate selection. Tiny fixed-capacity test storage.
#include "merger_checkpoints_fixture.hpp"
namespace weighted_best_test {
using namespace ogi_phylo;
namespace wt=radius_walk_test;
namespace cp=checkpoint_test;
namespace fc=final_context_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
inline wt::model six(){wt::model m{};m.root=0;m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  const uint64_t parent[]{0,1,1,2,2,2,3,3,3},child[]{1,2,3,4,5,6,7,8,9};const float weights[]{-0.0f,3,4,5,6,7,8,9,10};
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=n==0?node_kind::ua:n<4?node_kind::inner:node_kind::leaf;if(n)m.nodes[n].bases[1]=1;}
  const unsigned c[]{3,7,8,9};for(auto n:c)m.nodes[n].bases[0]=1;
  for(uint64_t e=0;e<9;++e){m.edges[e]={parent[e],child[e],weights[e],true};auto& p=m.nodes[parent[e]];p.children[p.degree++]=child[e];m.nodes[child[e]].parent=parent[e];m.nodes[child[e]].incoming=e;}return m;}
inline wt::model proper(){wt::model m{};m.root=0;m.slots=m.count=m.source_nodes=6;m.edge_slots=5;
  // Anchored extraction numbers REAL nodes in preorder: ABC,AB,a,b,c.
  const uint64_t parent[]{0,1,2,2,1},child[]{1,2,3,4,5};const float weights[]{-0.0f,17,19,20,18};
  for(uint64_t n=0;n<6;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=n==0?node_kind::ua:n<3?node_kind::inner:node_kind::leaf;m.nodes[n].bases[0]=1;}
  for(uint64_t e=0;e<5;++e){m.edges[e]={parent[e],child[e],weights[e],true};auto& p=m.nodes[parent[e]];p.children[p.degree++]=child[e];m.nodes[child[e]].parent=parent[e];m.nodes[child[e]].incoming=e;}return m;}
struct partition{uint64_t parts[16]{},degree{};};
inline bool equal(const partition& a,const partition& b){if(a.degree!=b.degree)return false;for(uint64_t i=0;i<a.degree;++i)if(a.parts[i]!=b.parts[i])return false;return true;}
inline uint64_t partitions(const wt::model& m,partition* out,bool six_taxa){uint64_t masks[wt::capacity]{},order[wt::capacity]{m.root},n=1,count{};
  for(uint64_t i=0;i<n;++i)for(uint64_t c=0;c<m.nodes[order[i]].degree;++c)order[n++]=m.nodes[order[i]].children[c];
  for(uint64_t i=n;i--;){const auto id=order[i];if(m.nodes[id].kind==node_kind::leaf){const uint8_t names[]{'a','b','e','c','d','f'};
      const auto name=six_taxa?names[id-4]:id==3?'a':id==4?'b':'c';masks[id]=uint64_t{1}<<(name-'a');}
    else for(uint64_t c=0;c<m.nodes[id].degree;++c)masks[id]|=masks[m.nodes[id].children[c]];
    if(id==m.root||m.nodes[id].kind!=node_kind::inner)continue;auto& p=out[count++];p.degree=m.nodes[id].degree;
    for(uint64_t c=0;c<p.degree;++c)p.parts[c]=masks[m.nodes[id].children[c]];
    for(uint64_t a=1;a<p.degree;++a)for(uint64_t b=a;b&&p.parts[b]<p.parts[b-1];--b){const auto x=p.parts[b];p.parts[b]=p.parts[b-1];p.parts[b-1]=x;}}
  return count;}
inline uint64_t novel(const wt::model& base,const wt::model& candidate,bool six_taxa){partition before[16]{},after[16]{};const auto n=partitions(base,before,six_taxa),m=partitions(candidate,after,six_taxa);uint64_t count{};
  for(uint64_t i=0;i<m;++i){bool found{};for(uint64_t j=0;j<n;++j)found|=equal(before[j],after[i]);count+=!found;}return count;}
struct recipe{wt::pair move{};uint64_t index{},novelty{};int64_t delta{},cost{};};
struct prediction{recipe best[wt::pair_capacity]{};uint64_t pairs{},valid{},evaluated{},negative{},baseline{},ua{},last{none};};
inline bool predict(const wt::model& m,uint64_t radius,int32_t pc,int32_t nc,int64_t ceiling,bool all,bool six_taxa,prediction& out){
  out={};int32_t assigned[wt::capacity][3]{};if(!m.score(out.baseline,out.ua,assigned))return false;wt::pair pairs[wt::pair_capacity]{};size_t count{};
  if(!m.enumerate(radius,pairs,count))return false;out.pairs=count;
  for(uint64_t i=0;i<count;++i)if(pairs[i].valid){++out.valid;const auto delta=int64_t(pairs[i].score)-int64_t(out.baseline);if(!all&&delta>ceiling)continue;
    auto changed=m;changed.apply(pairs[i].src,pairs[i].dst);const auto n=novel(m,changed,six_taxa);const auto cost=int64_t(pc)*delta+int64_t(nc)*int64_t(n);
    ++out.evaluated;out.last=i;if(cost>=0)continue;recipe value{pairs[i],i,n,delta,cost};uint64_t at=out.negative++;
    while(at){const auto& p=out.best[at-1];const bool less=value.cost<p.cost||(value.cost==p.cost&&(value.move.src<p.move.src||
      (value.move.src==p.move.src&&(value.move.dst<p.move.dst||(value.move.dst==p.move.dst&&value.index<p.index)))));if(!less)break;out.best[at]=p;--at;}out.best[at]=value;}
  return true;}
inline fc::model proper_base(unsigned boundary){auto m=fc::four();m.state[1][0]=uint8_t(boundary);for(unsigned n=4;n<=6;++n)m.state[n][0]=1;return m;}
inline fc::model proper_source(){auto m=fc::four();for(unsigned n=1;n<8;++n)m.state[n][0]=1;return m;}
inline fc::model proper_expected(){fc::model m{};m.nodes=13;m.state[1][0]=1;m.state[2][0]=2;
  m.name[4]='d';m.name[6]='c';m.name[7]='a';m.name[8]='b';const unsigned c[]{6,7,8,9,10,11,12};for(auto n:c)m.state[n][0]=1;
  fc::add(m,0,1,0,11);fc::add(m,0,2,0,11);fc::add(m,1,3,0,-0.0f);fc::add(m,1,4,1,14);fc::add(m,2,3,0,-0.0f);fc::add(m,2,4,1,14);
  fc::add(m,3,5,0,17);fc::add(m,3,6,1,18);fc::add(m,5,7,0,19);fc::add(m,5,8,1,20);
  fc::add(m,1,9,0,-0.0f);fc::add(m,2,9,0,-0.0f);fc::add(m,9,10,0,17);fc::add(m,9,6,1,18);fc::add(m,10,7,0,19);fc::add(m,10,8,1,20);
  fc::add(m,1,11,0,-0.0f);fc::add(m,2,11,0,-0.0f);fc::add(m,11,12,0,1);fc::add(m,11,8,1,1);fc::add(m,12,7,0,1);fc::add(m,12,6,1,1);return m;}
} // namespace weighted_best_test
