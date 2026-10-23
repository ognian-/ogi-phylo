#pragma once
// Independent active-topology BFS and ordered Sankoff/rank projection. The
// source's immutable graph depth and historical scratch IDs are not inputs.
#include "automatic_repeated_drift_fixture.hpp"
namespace endpoint_depth_test {
using namespace ogi_phylo;
namespace rt=repeated_drift_test;namespace wt=radius_walk_test;namespace cp=checkpoint_test;namespace rf=weighted_refresh_test;
inline bool depth(const wt::model& m,uint64_t& out){
  if(m.nodes[m.root].degree!=1)return false;uint64_t queue[wt::capacity]{m.nodes[m.root].children[0]},levels[wt::capacity]{},size=1;bool seen[wt::capacity]{};out=0;
  for(uint64_t at=0;at<size;++at){const auto id=queue[at];if(id>=m.slots||seen[id]||!m.nodes[id].active||id==m.root)return false;seen[id]=true;
    if(levels[at]>out)out=levels[at];for(uint64_t c=0;c<m.nodes[id].degree;++c){const auto child=m.nodes[id].children[c];
      if(size==wt::capacity||m.nodes[child].parent!=id)return false;queue[size]=child;levels[size++]=levels[at]+1;}}
  return size+1==m.count;}
struct scan{uint64_t pairs{},valid{},profits{},ranked{};radius_spr_rank best[2]{};};
inline bool rank(wt::model& m,uint64_t radius,scan& out){out={};uint64_t baseline{},ua{};int32_t assigned[wt::capacity][3]{};
  if(!m.score(baseline,ua,assigned))return false;wt::pair values[wt::pair_capacity]{};size_t count{};if(!m.enumerate(radius,values,count))return false;out.pairs=count;
  for(uint64_t i=0;i<count;++i){const auto& p=values[i];if(!p.valid)continue;++out.valid;
    const auto before=m;m.apply(p.src,p.dst);const auto n=m.slots,e=m.edge_slots;m=before;m.slots=n;m.edge_slots=e;
    if(p.score>=baseline)continue;++out.profits;radius_spr_rank r{i,p.src,p.dst,p.lca,p.score,p.ua};uint64_t at{};
    while(at<out.ranked){const auto& old=out.best[at];if(r.score<old.score||(r.score==old.score&&(r.src<old.src||(r.src==old.src&&r.dst<old.dst))))break;++at;}
    if(at<2){if(out.ranked<2)++out.ranked;for(uint64_t j=out.ranked-1;j>at;--j)out.best[j]=out.best[j-1];out.best[at]=r;}}
  return true;}
struct expected{rf::named_tree rows[4]{};cp::step steps[4]{};scan scans[4]{};cp::union_model all{};
  uint64_t depths[4]{},radii[4]{},rng[4]{},spent[4]{},ranked{};
  bool initialize(uint64_t start,size_t count){all=rt::base();const auto source=rf::initial();
    for(size_t i=0;i<count;++i)if(!rt::add_named(all,source))return false;
    for(size_t i=0;i<count;++i){rows[i]=source;rng[i]=wt::keyed(2718,start+i);
      if(!cp::advance(rows[i].tree,rng[i],spent[i],{3,64,1,2718,0,0},steps[i])||!steps[i].scan.committed||!rt::add_named(all,rows[i]))return false;}
    for(size_t i=0;i<count;++i){auto& m=rows[i].tree;if(!depth(m,depths[i]))return false;radii[i]=depths[i]?2*depths[i]:1;
      // A full-radius8 control must have the same complete ordered pair list.
      wt::pair a[wt::pair_capacity]{},b[wt::pair_capacity]{};size_t na{},nb{};
      if(!m.enumerate(radii[i],a,na)||!m.enumerate(8,b,nb)||na!=nb)return false;
      for(size_t p=0;p<na;++p)if(a[p].src!=b[p].src||a[p].dst!=b[p].dst||a[p].lca!=b[p].lca||a[p].valid!=b[p].valid||a[p].score!=b[p].score||a[p].ua!=b[p].ua)return false;
      if(!rank(m,radii[i],scans[i]))return false;ranked+=scans[i].ranked;}
    for(unsigned k=0;k<2;++k)for(size_t i=0;i<count;++i)if(k<scans[i].ranked){auto& m=rows[i].tree;const auto before=m;const auto& r=scans[i].best[k];
      m.apply(r.src,r.dst);if(!rt::add_named(all,rows[i]))return false;const auto n=m.slots,e=m.edge_slots;m=before;m.slots=n;m.edge_slots=e;}
    constexpr uint64_t d[]{3,3,4,4},chosen[]{1,24,23,20},pairs[]{40,36,32,32},valid[]{32,28,24,24},first[]{11,29,9,10},second[]{9,11,19,27};
    for(size_t i=0;i<count;++i){const auto n=start+i-8;if(n>=4||depths[i]!=d[n]||steps[i].scan.chosen!=chosen[n]||
      scans[i].pairs!=pairs[n]||scans[i].valid!=valid[n]||scans[i].ranked!=2||scans[i].best[0].candidate_index!=first[n]||scans[i].best[1].candidate_index!=second[n])return false;}
    return count==2?all.nodes==30&&all.edges==57&&all.mutations()==33&&all.inputs==9&&all.source_nodes==91&&all.source_edges==84:
      all.nodes==32&&all.edges==64&&all.mutations()==38&&all.inputs==17&&all.source_nodes==171&&all.source_edges==156;}
};
inline bool automatic(cp::union_model& out){out=rt::base();auto m=rf::initial();for(unsigned n=0;n<4;++n)if(!rt::add_named(out,m))return false;
  uint64_t rng=wt::keyed(2718,8),spent{};cp::step step{};rt::dt::strict_scan s{};
  if(!cp::advance(m.tree,rng,spent,{3,64,1,2718,0,0},step)||step.scan.chosen!=1||!rt::add_named(out,m)||!rt::dt::strict(m.tree,6,s)||
    s.best.candidate_index!=11||s.best.src!=4||s.best.dst!=9)return false;
  m.tree.apply(4,9);return rt::add_named(out,m)&&rt::add_named(out,m)&&out.nodes==19&&out.edges==32&&out.mutations()==20&&
    out.inputs==8&&out.source_nodes==81&&out.source_edges==75&&rt::dt::minimum(out)==2;}
} // namespace endpoint_depth_test
