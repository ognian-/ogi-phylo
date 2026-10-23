#pragma once
// Literal request-final rescue: AC is absent from BASE child-clades, and is
// supplied by a later ABC fragment. Local AC ranks0/1 map to global0/2.
#include "final_context_fixture.hpp"
namespace prepared_final_test {
using namespace ogi_phylo;
using model=final_context_test::model;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
inline uint32_t bits(float v){return final_context_test::bits(v);}
inline model base(){return final_context_test::four();}
inline model provider_tree(){return final_context_test::four(1);}
inline model needed_tree(bool minus=false){auto m=final_context_test::four(2);m.arcs[3].weight=minus?-0.0f:0.0f;return m;}
inline model provider(){return final_context_test::fragment(provider_tree(),2);}
inline model needed(bool minus=false){return final_context_test::fragment(needed_tree(minus),3);}
// Roles0..7 are the BASE. New8=TCA/ABC,9=GAA/AC,10=AAT/AC.
inline model expected(bool minus_first=false){
  auto m=base();m.nodes=11;m.state[8][0]=3;m.state[8][1]=1;m.state[9][0]=2;m.state[10][2]=3;
  final_context_test::add(m,1,8,0,-0.0f);final_context_test::add(m,8,9,0,17);final_context_test::add(m,8,5,1,18);
  final_context_test::add(m,9,4,0,19);final_context_test::add(m,9,6,1,20);
  final_context_test::add(m,8,10,0,minus_first?-0.0f:0.0f);final_context_test::add(m,10,4,0,19);final_context_test::add(m,10,6,1,20);return m;
}
inline uint64_t mutations(const model& m){uint64_t total{};for(uint64_t e=0;e<m.edges;++e)for(unsigned p=0;p<3;++p)
  total+=m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p];return total;}
inline void masks(const model& m,uint64_t* out){for(uint64_t n=0;n<m.nodes;++n)out[n]=m.name[n]?uint64_t{1}<<(m.name[n]-'a'):0;
  for(uint64_t pass=0;pass<m.nodes;++pass)for(uint64_t e=0;e<m.edges;++e)out[m.arcs[e].parent]|=out[m.arcs[e].child];}
inline bool child_clade(const model& m,uint64_t mask){uint64_t sets[32]{};masks(m,sets);for(uint64_t e=0;e<m.edges;++e)
  if(sets[m.arcs[e].child]==mask)return true;return false;}
inline uint64_t node_occurrence(uint64_t role){const uint64_t counts[]{1,1,1,1,4,2,4,1,1,1,2};return counts[role];}
inline uint64_t edge_occurrence(uint64_t edge){return edge<12?1:2;}
inline bool emit(const model& m,graph& g,const load_options& o,error& e){return final_context_test::emit(m,g,o,e);}
inline bool science(const graph& g,bool minus_first,memory_budget& scratch,error& e){const auto m=expected(minus_first);
  return g.mutations.size()==16&&g.alleles.size()==16&&g.samples.size()==4&&!g.newick.size&&!g.annotations.size()&&
    final_context_test::science(g,m,scratch,e);
}
} // namespace prepared_final_test
