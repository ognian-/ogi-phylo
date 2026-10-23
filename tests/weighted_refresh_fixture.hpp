#pragma once
// Literal source generations, using only pure Sankoff/tree and payload math.
#include "weighted_radii_fixture.hpp"
namespace weighted_refresh_test {
using namespace ogi_phylo;
namespace wr=weighted_radii_test;namespace wt=radius_walk_test;namespace ac=all_collect_test;
namespace fc=final_context_test;namespace cp=checkpoint_test;
struct named_tree{wt::model tree{};uint8_t names[wt::capacity]{};};
inline named_tree initial(){named_tree out{};out.tree=wr::fixed();out.names[2]='a';out.names[4]='b';out.names[6]='c';out.names[8]='d';out.names[9]='e';return out;}
// Canonical child partitions order a minimum TREE; fresh Fitch preserves BFS.
inline bool canonical_fitch(const named_tree& input,named_tree& output){
  const auto& m=input.tree;int32_t assigned[wt::capacity][3]{};uint64_t score{},ua{},order[wt::capacity]{m.root},size=1,masks[wt::capacity]{},map[wt::capacity]{};
  if(!m.score(score,ua,assigned))return false;
  for(uint64_t n=0;n<size;++n)for(uint64_t c=0;c<m.nodes[order[n]].degree;++c)order[size++]=m.nodes[order[n]].children[c];
  for(uint64_t n=size;n--;){const auto id=order[n];if(input.names[id])masks[id]=uint64_t{1}<<(input.names[id]-'a');
    else for(uint64_t c=0;c<m.nodes[id].degree;++c)masks[id]|=masks[m.nodes[id].children[c]];}
  size=1;for(uint64_t n=0;n<size;++n){const auto& node=m.nodes[order[n]];uint64_t children[16]{};
    for(uint64_t c=0;c<node.degree;++c)children[c]=node.children[c];
    for(uint64_t a=1;a<node.degree;++a)for(uint64_t b=a;b&&cp::less_mask(masks[children[b]],masks[children[b-1]]);--b){const auto x=children[b];children[b]=children[b-1];children[b-1]=x;}
    for(uint64_t c=0;c<node.degree;++c)order[size++]=children[c];}
  output={};auto& out=output.tree;out.root=0;out.slots=out.count=out.source_nodes=size;out.edge_slots=size-1;
  for(uint64_t n=0;n<size;++n){map[order[n]]=n;out.active[n]=n;out.nodes[n].active=true;out.nodes[n].kind=m.nodes[order[n]].kind;
    output.names[n]=input.names[order[n]];for(unsigned s=0;s<3;++s)out.nodes[n].bases[s]=assigned[order[n]][s];}
  for(uint64_t n=1;n<size;++n){const auto old=order[n],p=map[m.nodes[old].parent],e=n-1;out.edges[e]={p,n,m.edges[m.nodes[old].incoming].weight,true};
    out.nodes[p].children[out.nodes[p].degree++]=n;out.nodes[n].parent=p;out.nodes[n].incoming=e;}return true;
}
inline bool generation(unsigned index,named_tree& out){out=initial();for(unsigned g=0;g<index;++g){
  out.tree.apply(g?6:4,g?9:7);named_tree next{};if(!canonical_fitch(out,next))return false;out=next;}return true;}
inline ac::projection complete(){auto out=wr::fixed_expected(2);for(uint64_t e=0;e<out.count;++e)
  if(out.edges[e].parent==14&&out.edges[e].child==15)out.edges[e].weight=1;return out;}
inline fc::model shrink(){auto out=wr::tiny(true);out.nodes=9;
  fc::add(out,0,5,0,-0.0f);fc::add(out,5,6,0,2);fc::add(out,5,4,1,3);fc::add(out,6,2,0,4);fc::add(out,6,3,1,5);
  // Lexicographic source IDs choose C3→A4: suppress REAL root and preserve B5.
  fc::add(out,0,7,0,1);fc::add(out,7,8,0,1);fc::add(out,7,3,1,5);fc::add(out,8,2,0,1);fc::add(out,8,4,1,1);return out;}
} // namespace weighted_refresh_test
