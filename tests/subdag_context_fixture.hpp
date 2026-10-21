#pragma once
// Five-taxon literal DAG science. Reuse only the earlier tiny emitter/types,
// never a production merge/projection or a historical test runner.
#include "final_context_fixture.hpp"
namespace subdag_test {
using namespace ogi_phylo;
namespace tiny=final_context_test;
using model=tiny::model;
using tiny::add;
constexpr uint64_t mib=tiny::mib,none=tiny::none;
inline model base() {
  model out{}; out.nodes=11; out.state[1][0]=1; out.state[1][1]=1; out.state[2][0]=2;
  for (unsigned n=6;n<11;++n) out.name[n]=uint8_t('a'+n-6);
  add(out,0,1,0,11); add(out,1,3,0,13); add(out,1,10,1,14);
  add(out,0,2,0,12); add(out,2,3,0,15); add(out,2,10,1,16);
  add(out,3,4,0,17); add(out,3,9,1,18); add(out,4,5,0,19); add(out,4,8,1,20);
  add(out,5,6,0,21); add(out,5,7,1,22); return out;
}
inline model donor(unsigned variant=0) {
  model out{}; out.nodes=12; out.state[1][0]=2; out.state[2][0]=1; out.state[2][1]=1;
  out.state[3][0]=3; out.state[3][1]=1; out.state[4][0]=1; out.state[5][0]=2;
  for (unsigned n=7;n<12;++n) out.name[n]=uint8_t('a'+n-7);
  add(out,0,1,0,11); add(out,1,3,0,-0.0f); add(out,1,11,1,14);
  add(out,0,2,0,12); add(out,2,3,0,-3.5f); add(out,2,11,1,16);
  add(out,3,4,0,17); add(out,3,5,0,18); add(out,3,10,1,19);
  add(out,4,6,0,20); add(out,4,9,1,21); add(out,5,6,0,22); add(out,5,9,1,23);
  add(out,6,7,0,24); add(out,6,8,1,25);
  if (variant==1) out.state[9][0]=2; // Valid but changed fixed c genome.
  if (variant==2) out.name[10]='f'; // New identity inside the selected DAG.
  if (variant==3) { // Valid ordinary outside ancestry, including unary H.
    out.nodes=13; out.state[12][2]=3; add(out,0,12,0,30); add(out,12,2,0,31);
  }
  if (variant==4) out.arcs[12].child=10; // V's alternative has abd, not abc.
  if (variant==5) { // Different R clades overlap c; d stays reachable outside.
    out.arcs[8].child=9; add(out,1,10,2,32); add(out,2,10,2,33);
  }
  if (variant==6) out.name[10]='a'; // Duplicate runtime identity, equal genome.
  if (variant==7) { // H has TWO alternatives but only ONE distinct clade.
    out.nodes=14; out.state[13][0]=2; out.state[13][1]=1; out.arcs[4].child=12;
    add(out,12,3,0,40); add(out,12,13,0,41);
    add(out,13,4,0,42); add(out,13,5,0,43); add(out,13,10,1,44);
  }
  if (variant==8) { out.name[10]='e'; out.name[11]='d'; } // Valid but no abce context.
  return out;
}
inline model without_second_parent(const model& source) {
  model out{}; out.nodes=source.nodes-1;
  auto map=[](uint64_t n) { return n>2 ? n-1 : n; };
  for (uint64_t n=0;n<source.nodes;++n) if (n!=2) {
    out.name[map(n)]=source.name[n]; for (unsigned p=0;p<3;++p) out.state[map(n)][p]=source.state[n][p];
  }
  for (uint64_t e=0;e<source.edges;++e) if (source.arcs[e].parent!=2 && source.arcs[e].child!=2) {
    const auto& arc=source.arcs[e]; add(out,map(arc.parent),map(arc.child),arc.clade,arc.weight);
  }
  return out;
}
inline model expected(float attachment=-0.0f) {
  auto out=base(); out.nodes=14; out.state[11][0]=3; out.state[11][1]=1; out.state[12][0]=1; out.state[13][0]=2;
  add(out,11,12,0,17); add(out,11,13,0,18); add(out,11,9,1,19);
  add(out,12,5,0,20); add(out,12,8,1,21); add(out,13,5,0,22); add(out,13,8,1,23);
  // Z->a/b are preexisting, counted again but their smaller weights21/22 win.
  add(out,1,11,0,attachment); add(out,2,11,0,attachment); return out;
}
inline model reordered(const model& source) {
  model out{}; out.nodes=source.nodes; out.edges=source.edges;
  auto map=[&](uint64_t n) { return n ? source.nodes-n : 0; };
  for (uint64_t n=0;n<source.nodes;++n) { out.name[map(n)]=source.name[n]; for (unsigned p=0;p<3;++p) out.state[map(n)][p]=source.state[n][p]; }
  for (uint64_t e=0;e<source.edges;++e) {
    const auto& arc=source.arcs[source.edges-1-e]; out.arcs[e]={map(arc.parent),map(arc.child),arc.clade,arc.weight};
  }
  return out;
}
inline uint64_t selected_edge(const model& source,bool second) {
  for (uint64_t e=0;e<source.edges;++e) {
    const auto& arc=source.arcs[e]; const auto* p=source.state[arc.parent]; const auto* c=source.state[arc.child];
    if (p[0]==(second ? 1 : 2) && p[1]==(second ? 1 : 0) && c[0]==3 && c[1]==1) return e;
  }
  return none;
}
inline model selected(const model& source,uint64_t edge) {
  model out{}; const auto& attachment=source.arcs[edge];
  bool marked[tiny::node_cap]{}; uint64_t order[tiny::node_cap]{attachment.child},count=1,map[tiny::node_cap]{};
  marked[attachment.child]=true;
  for (uint64_t at=0;at<count;++at) for (uint64_t e=0;e<source.edges;++e) if (source.arcs[e].parent==order[at]) {
    const auto child=source.arcs[e].child; if (!marked[child]) { marked[child]=true; order[count++]=child; }
  }
  out.nodes=count+1; for (unsigned p=0;p<3;++p) out.state[0][p]=source.state[attachment.parent][p];
  for (uint64_t n=0;n<count;++n) { map[order[n]]=n+1; out.name[n+1]=source.name[order[n]];
    for (unsigned p=0;p<3;++p) out.state[n+1][p]=source.state[order[n]][p]; }
  add(out,0,1,0,attachment.weight);
  for (uint64_t e=0;e<source.edges;++e) if (marked[source.arcs[e].parent] && marked[source.arcs[e].child]) {
    const auto& arc=source.arcs[e]; add(out,map[arc.parent],map[arc.child],arc.clade,arc.weight);
  }
  return out;
}
inline bool science(const graph& graph,const model& expected,memory_budget& scratch,error& err) {
  if (!graph.finalized || graph.nodes.size()!=expected.nodes || graph.edges.size()!=expected.edges || graph.reference_sequence.size!=3 || graph.samples.size()!=5) return false;
  for (unsigned p=0;p<3;++p) if (graph.strings[graph.reference_sequence.offset+p]!='A') return false;
  uint8_t wanted[tiny::node_cap]{},actual[tiny::node_cap]{}; uint64_t mapping[tiny::node_cap]{}; bool used[tiny::node_cap]{};
  for (size_t n=0;n<expected.nodes;++n) if (expected.name[n]) wanted[n]=uint8_t(1u<<(expected.name[n]-'a'));
  for (size_t pass=0;pass<expected.nodes;++pass) for (size_t e=0;e<expected.edges;++e) wanted[expected.arcs[e].parent]|=wanted[expected.arcs[e].child];
  for (uint64_t n=0;n<graph.nodes.size();++n) if (graph.nodes[n].kind==node_kind::leaf) {
    const auto name=tiny::name(graph,n); if (name<'a' || name>'e' || graph.nodes[n].sample_count!=1) return false; actual[n]=uint8_t(1u<<(name-'a'));
  }
  for (uint64_t pass=0;pass<graph.nodes.size();++pass) for (uint64_t e=0;e<graph.edges.size();++e) actual[graph.edges[e].parent]|=actual[graph.edges[e].child];
  for (uint64_t n=0;n<graph.nodes.size();++n) {
    mapping[n]=none;
    for (uint64_t k=0;k<expected.nodes;++k) {
      const auto kind=!k ? node_kind::ua : expected.name[k] ? node_kind::leaf : node_kind::inner;
      if (used[k] || graph.nodes[n].kind!=kind || actual[n]!=wanted[k] || (expected.name[k] && tiny::name(graph,n)!=expected.name[k])) continue;
      bool equal=true; for (int32_t p=1;p<=3;++p) equal&=fitch_test::base(graph,n,p)==expected.state[k][p-1];
      if (equal) { mapping[n]=k; used[k]=true; break; }
    }
    if (mapping[n]==none) return false;
  }
  bool seen[tiny::edge_cap]{}; uint64_t total{};
  for (uint64_t e=0;e<graph.edges.size();++e) {
    const auto& edge=graph.edges[e]; uint64_t match=none;
    for (uint64_t k=0;k<expected.edges;++k) if (!seen[k] && expected.arcs[k].parent==mapping[edge.parent] && expected.arcs[k].child==mapping[edge.child] &&
      expected.arcs[k].clade==edge.clade && tiny::bits(expected.arcs[k].weight)==tiny::bits(edge.weight)) { match=k; break; }
    if (match==none) return false; seen[match]=true; const auto& want=expected.arcs[match]; uint64_t at{};
    for (int32_t p=1;p<=3;++p) {
      const auto from=expected.state[want.parent][p-1],to=expected.state[want.child][p-1]; if (from==to) continue;
      if (at>=edge.mutation_count) return false; const auto& mutation=graph.mutations[edge.mutation_begin+at++];
      if (mutation.position!=p || mutation.parent!=from || mutation.has_reference || mutation.reference || mutation.allele_count!=1 ||
        graph.alleles[mutation.alleles_begin]!=to || mutation.chromosome.size) return false;
    }
    if (at!=edge.mutation_count) return false; total+=at;
  }
  return total==graph.mutations.size() && total==graph.alleles.size() && validate_semantics(graph,{.memory=&scratch},err) && validate_semantics_dense(graph,{.memory=&scratch},err);
}
} // namespace subdag_test
