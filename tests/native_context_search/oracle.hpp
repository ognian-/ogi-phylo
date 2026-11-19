#pragma once
#include "../native_dag_chart/region_oracle.hpp"

namespace context_original {
using namespace native_region_test;
namespace old=native_chart_test;
inline constexpr uint64_t none=__UINT64_MAX__;
// Independent post-detach root-slot extension of the retained literal model.
inline bool regraft_root(region_model& m,uint64_t src,uint64_t dst,bool full){
  if(src>=m.slots||dst>=m.slots||!m.active[src]||!m.active[dst]||!m.strict(src,m.carrier)||!m.below(dst,m.carrier)||m.below(dst,src))return false;
  const auto old=m.parent[src];uint64_t child[region_live]{};const auto degree=m.children(old,child);if(degree<2)return false;
  if(degree==2){const auto bridge=child[0]==src?child[1]:child[0];m.parent[bridge]=m.parent[old];m.active[old]=false;m.parent[old]=none;if(old==m.carrier)m.carrier=bridge;}
  m.parent[src]=none;if(!m.active[dst]||(!full&&dst==m.carrier)||!m.below(dst,m.carrier))return false;
  const auto graft=m.slots;NC_CHECK(graft<region_slots&&m.parent[dst]!=none);++m.slots;m.active[graft]=m.member[graft]=true;m.parent[graft]=m.parent[dst];m.leaf[graft]=-1;m.parent[src]=m.parent[dst]=graft;if(dst==m.carrier)m.carrier=graft;return true;
}
inline pair_minimum neighbors(const fixture& f,const region_model& initial,bool full){pair_minimum result{};result.score=exact_score(f,initial).total;
  for(uint64_t src=0;src<initial.slots;++src)for(uint64_t dst=0;dst<initial.slots;++dst){auto trial=initial;if(!regraft_root(trial,src,dst,full))continue;++result.pairs;const auto score=exact_score(f,trial).total;if(score<result.score){result.score=score;result.src=src;result.dst=dst;}}return result;
}
inline fixture root_edge(){fixture f{"root-edge-only-strict","A",10};add(f,0,1,0);add(f,1,2,0);add(f,1,3,1);add(f,3,4,0);add(f,3,5,1);add(f,5,6,0);add(f,5,7,1);add(f,7,8,0);add(f,7,9,1);f.states[2]=f.states[8]="A";f.states[4]=f.states[6]=f.states[9]="C";f.names[2]="z";f.names[4]="b";f.names[6]="e";f.names[8]="u";f.names[9]="c";return f;}
inline fixture optimal_root_edge(){fixture f=root_edge();f.name="optimal-context-random-starts";f.states[4]="A";f.names[4]="u";f.states[8]="C";f.names[8]="e";f.names[6]="b";return f;}
inline fixture nni_positive(){auto f=root_edge();f.name="nonroot-NNI-strict-improvement";f.states[4]="A";return f;}
inline fixture free_root(){fixture f{"free-root-state-constant-outside","A",6};add(f,0,1,0);add(f,1,2,0);add(f,1,3,1);add(f,3,4,0);add(f,3,5,1);f.states[2]=f.states[4]=f.states[5]="C";f.names[2]="z";f.names[4]="c";f.names[5]="d";return f;}
inline fixture unary_context(){auto f=free_root();f.name="literal-unary-identity-and-exterior";f.node_count=8;for(size_t e=0;e<f.edge_count;++e){if(f.edges[e].parent==3)f.edges[e].parent=6;if(f.edges[e].parent==0&&f.edges[e].child==1)f.edges[e].child=7;}add(f,3,6,0);add(f,7,1,0);return f;}
inline fixture four_state_star(){fixture f{"literal-four-state-context","A",8};add(f,0,1,0);add(f,1,2,0);add(f,1,3,1);const char* names[]{"outside","a","c","g","t"};const char* states[]{"A","A","C","G","T"};f.states[2]=states[0];f.names[2]=names[0];for(size_t k=0;k<4;++k){add(f,3,4+k,k);f.names[4+k]=names[1+k];f.states[4+k]=states[1+k];}return f;}
inline fixture hard_polytomy(){auto f=four_state_star();f.name="hard-AACC-polytomy-must-not-refine-identity";f.states[4]=f.states[5]="A";f.states[6]=f.states[7]="C";return f;}
// Three parses have raw-site minima[2,2,2],[3,1,1],[1,2,2]. Witness
// RA/YAC scores5; L0=3. W→RA adds1 and later nested Y→YAC adds1.
inline fixture nested_tension(){fixture f{"nested-weighted-tension","AAA",19};
  add(f,0,1,0);add(f,1,2,0);add(f,1,18,1);add(f,2,3,0);add(f,2,4,0);add(f,3,5,0);add(f,3,17,1);add(f,5,6,0);add(f,5,7,0);add(f,6,8,0);add(f,6,9,1);add(f,7,10,0);add(f,7,11,1);
  add(f,8,13,0);add(f,8,14,1);add(f,9,15,0);add(f,9,16,1);add(f,10,13,0);add(f,10,15,1);add(f,11,14,0);add(f,11,16,1);add(f,4,8,0);add(f,4,12,1);add(f,12,9,0);add(f,12,17,1);
  const char* names[]{"y1","y2","y3","y4","e","z"};const char* states[]{"AAA","ACC","CAA","CCC","CAA","AAA"};for(size_t n=0;n<6;++n){f.names[13+n]=names[n];f.states[13+n]=states[n];}return f;
}
struct clamp_row {uint64_t source{},before{},after{},tau{};};
struct clamp_chain {clamp_row rows[max_nodes]{};size_t count{};uint64_t initial{},final{},sum{};};
// Filter literal parses, then independently minimize each RAW site. No new DP.
inline clamp_chain clamping(const fixture& f,const oracle_result& parses,uint64_t witness,const uint64_t* preorder,size_t count){clamp_chain c;bool allowed[max_trees]{};for(size_t t=0;t<parses.count;++t)allowed[t]=true;
  const auto bound=[&](){uint64_t total{};for(size_t s=0;s<f.sites();++s){uint64_t best=none;for(size_t t=0;t<parses.count;++t)if(allowed[t]&&parses.trees[t].site_scores[s]<best)best=parses.trees[t].site_scores[s];NC_CHECK(best!=none);total+=best;}return total;};c.initial=bound();uint64_t before=c.initial;
  for(size_t k=0;k<count;++k){const auto n=preorder[k];NC_CHECK(n<f.node_count);uint64_t outgoing{};for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==n)outgoing|=uint64_t{1}<<e;
    for(size_t t=0;t<parses.count;++t)if(allowed[t]&&(!has(parses.trees[t].nodes,n)||(parses.trees[t].edges&outgoing)!=(witness&outgoing)))allowed[t]=false;
    const auto after=bound();NC_CHECK(after>=before);c.rows[c.count++]={n,before,after,after-before};c.sum+=after-before;before=after;}
  c.final=before;NC_CHECK(c.sum==c.final-c.initial);return c;
}
inline uint64_t whole_edges(const fixture& f){NC_CHECK(f.edge_count<64);return (uint64_t{1}<<f.edge_count)-1;}
inline region_model fixture_model(const fixture& f,uint64_t edges){region_model m;m.slots=f.node_count;m.ua=0;m.active[0]=true;
  for(size_t e=0;e<f.edge_count;++e)if(has(edges,e)){const auto a=f.edges[e];NC_CHECK(m.parent[a.child]==none);m.parent[a.child]=a.parent;m.active[a.parent]=m.active[a.child]=true;}for(size_t n=0;n<f.node_count;++n)if(m.active[n]&&f.leaf(n))m.leaf[n]=int(n);return m;
}
} // namespace context_original
