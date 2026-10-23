#pragma once
// Independent selector annotations and proper-context science. The selector
// fixture is a valid TREE, not claimed to be its own optimal Fitch assignment.
#include "prepared_fragment_fixture.hpp"
#include "collect_all_fixture.hpp"
namespace auto_clade_test {
using namespace ogi_phylo;
using model=final_context_test::model;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
inline model selector_tree(){model m{};m.nodes=10;
  m.state[3][0]=1;m.state[5][0]=2;m.state[5][1]=1;m.state[7][1]=m.state[7][2]=3;
  m.name[2]='a';m.name[4]='b';m.name[6]='c';m.name[8]='d';m.name[9]='e';
  final_context_test::add(m,0,1,0,11);final_context_test::add(m,1,2,0,2);final_context_test::add(m,1,3,1,3);
  final_context_test::add(m,3,4,0,4);final_context_test::add(m,3,5,1,5);final_context_test::add(m,5,6,0,6);
  final_context_test::add(m,5,7,1,7);final_context_test::add(m,7,8,0,8);final_context_test::add(m,7,9,1,9);return m;}
constexpr uint64_t eligible_nodes[4]{1,3,5,7},eligible_leaves[4]{5,4,3,2},eligible_weights[4]{1,2,5,10};
inline model constant_source(){auto m=prepared_fragment_test::whole();for(uint64_t n=1;n<m.nodes;++n){m.state[n][0]=1;m.state[n][1]=m.state[n][2]=0;}return m;}
inline model compatible_source(){return prepared_fragment_test::whole();}
// BASE has outsideAAA and two CAA/GAA exterior parents. Input outsideCAA is
// deliberately irrelevant to the proper a/e/f selection and never imported.
inline model proper_expected(uint64_t rows=1){auto m=prepared_fragment_test::expected(rows);m.state[14][0]=1;
  m.arcs[14].weight=2;m.arcs[15].weight=3;m.arcs[16].weight=6;m.arcs[17].weight=7;return m;}
// One compatible whole baseline contributes full-universe AAA parent15; a
// following proper row also attaches to that third exterior context.
inline model mixed_expected(){auto m=proper_expected();m.nodes=16;
  final_context_test::add(m,0,15,0,11);final_context_test::add(m,15,13,0,0.0f);final_context_test::add(m,15,4,1,14);return m;}
inline bool emit(const model& m,graph& g,const load_options& o,error& e){return final_context_test::emit(m,g,o,e);}
inline bool proper_science(const graph& g,uint64_t rows,memory_budget& scratch,error& e){return prepared_fragment_test::science(g,proper_expected(rows),scratch,e);}
} // namespace auto_clade_test
