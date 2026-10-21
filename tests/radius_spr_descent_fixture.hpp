#pragma once
// Pure literal source plus independent ordered-topology/Sankoff math. No search
// kernel, sampler or historical test runner constructs these expectations.
#include "radius_spr_fixture.hpp"
namespace radius_descent_test {
using namespace ogi_phylo;
namespace rt=radius_test;
constexpr uint64_t none=rt::none;
constexpr uint64_t parents[12]{0,1,1,3,3,4,4,6,6,4,10,10};
constexpr uint64_t children[12]{1,2,3,4,5,6,7,8,9,10,8,9};
constexpr uint64_t clades[12]{0,0,1,0,1,0,1,0,1,0,0,1};
constexpr int32_t states[11][3]{
  {0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{1,1,0},
  {0,0,0},{0,0,0},{0,1,0},{1,1,0},{2,2,0}
};
constexpr uint64_t epoch_src[3][20]{
  {2,2,2,3,4,4,5,5,5,5,6,6,7,7,7,7,8,8,9,9},
  {2,2,2,4,5,5,5,5,6,6,7,7,7,7,8,8,9,9,22,22},
  {2,2,2,4,5,5,6,6,7,7,7,7,8,8,8,8,9,9,35,35}
};
constexpr uint64_t epoch_dst[3][20]{
  {3,4,5,2,5,2,4,6,7,2,7,5,6,8,9,5,9,7,8,7},
  {4,7,22,2,6,8,9,7,5,7,22,6,5,2,9,5,8,5,7,2},
  {4,7,6,2,9,8,7,2,6,8,35,2,35,9,5,7,5,8,8,7}
};
constexpr uint64_t epoch_score[3][20]{
  {none,4,4,none,none,4,none,3,4,4,none,3,none,4,4,4,none,4,none,4},
  {none,3,3,none,none,3,2,4,none,4,none,4,4,3,none,3,none,2,none,3},
  {none,2,2,none,none,3,none,2,none,3,3,2,none,3,3,3,none,3,none,3}
};
constexpr uint64_t initial_slots[3]{10,23,36},final_slots[3]{23,36,48};
constexpr uint64_t initial_edges[3]{9,61,113},final_edges[3]{61,113,161};
constexpr uint64_t baseline[3]{4,3,2},endpoint[3]{3,2,2};
constexpr uint64_t ties[3]{10,6,4},worse[3]{0,4,8};
constexpr uint64_t winner_src[3]{5,5,none},winner_dst[3]{6,9,none};
constexpr uint64_t winner_lca[3]{3,22,none},winner_index[3]{7,6,none};

inline bool fixture(graph& g,const load_options& requested,error& err,bool dag=false) {
  const uint64_t nodes=dag ? 11 : 10,edges=dag ? 12 : 9,mutations=dag ? 11 : 5;
  if (!g.initialize({.nodes=nodes,.edges=edges,.mutations=mutations,.alleles=mutations,
       .strings=64,.samples=5},requested,err)) return false;
  for (uint64_t b=0;b<64;++b) g.strings[b]='.';
  memcpy(&g.strings[0],"AAAref",6); memcpy(&g.strings[32],"abcde",5);
  g.reference_sequence={0,3}; g.reference_id={3,3};
  for (uint64_t s=0;s<5;++s) g.samples[s]={32+s,1};
  constexpr uint64_t leaf_ids[5]{2,5,7,8,9};
  for (uint64_t n=0;n<nodes;++n) { auto& value=g.nodes[n];
    value.source_id=int64_t(6100+11*n);g.strings[16+n]=uint8_t('A'+n);value.label={16+n,1};
    for (uint64_t s=0;s<5;++s) if (n==leaf_ids[s]) {
      value.samples_begin=s;value.sample_count=1;value.compat_sample_present=true;value.compat_sample=g.samples[s];
    }
  }
  uint64_t at{};
  for (uint64_t e=0;e<edges;++e) { auto& value=g.edges[e];
    value={.source_id=int64_t(7100+13*e),.parent=parents[e],.child=children[e],.clade=clades[e],.mutation_begin=at,.weight=e ? float(e+1) : -0.0f};
    for (unsigned site=0;site<3;++site) if (states[parents[e]][site]!=states[children[e]][site]) {
      ++value.mutation_count;g.mutations[at]={.position=int32_t(site+1),.parent=states[parents[e]][site],.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=states[children[e]][site];
    }
  }
  return at==mutations && finalize_graph(g,requested,err);
}
// Literal transcript is checked against a separate recursive ordered-tree
// model, never against the implementation's constant-state cursor or scorer.
inline bool literal_epoch(const rt::model& model,unsigned epoch) {
  if (epoch>=3 || model.slots!=initial_slots[epoch] || model.edge_slots!=initial_edges[epoch]) return false;
  rt::pair values[rt::pair_capacity]{};size_t count{};
  if (!model.enumerate(2,values,count) || count!=20) return false;
  for (uint64_t i=0;i<20;++i) if (values[i].src!=epoch_src[epoch][i] || values[i].dst!=epoch_dst[epoch][i] ||
      values[i].valid!=(epoch_score[epoch][i]!=none) || (values[i].valid && (values[i].score!=epoch_score[epoch][i] || values[i].ua))) return false;
  return true;
}
} // namespace radius_descent_test
