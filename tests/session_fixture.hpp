#pragma once

#include "scored_spr_fixture.hpp"

namespace session_test {
using namespace scored_spr_test;

// The smallest leaf inventory with legal SPR moves. Site 1 prefers the pair
// (2,3); sites 2 and 3 prefer (3,4). Resolving the star first with the weaker
// pair and then with the stronger pair gives actual fixed-UA scores 6,5,4.
inline bool make_session_fixture(graph& g,const load_options& o,error& err,bool zero=false){
  constexpr int32_t states[5][3]{{0,0,0},{1,1,1},{1,0,0},{1,1,1},{0,1,1}};
  constexpr char strings[]="AAAsessionx0x1x2";
  if(!g.initialize({.nodes=5,.edges=4,.mutations=zero?uint64_t{0}:uint64_t{6},
      .alleles=zero?uint64_t{0}:uint64_t{6},.strings=16,.samples=3,.annotations=1},o,err))return false;
  for(uint64_t i=0;i<16;++i)g.strings[i]=uint8_t(strings[i]);
  g.reference_sequence={0,3};g.reference_id={3,7};g.newick={3,7};g.annotations[0]={3,7};
  for(uint64_t n=0;n<5;++n){auto& node=g.nodes[n];node.source_id=int64_t(101+3*n);node.label={3,7};node.annotation_count=1;
    if(n>=2){node.samples_begin=n-2;node.sample_count=1;node.compat_sample_present=true;
      node.compat_sample={10+2*(n-2),2};g.samples[n-2]=node.compat_sample;}}
  uint64_t at{};
  for(uint64_t n=1;n<5;++n){const auto parent=n==1?uint64_t{0}:uint64_t{1};auto& edge=g.edges[n-1];
    edge={.source_id=int64_t(201+n),.parent=parent,.child=n,.clade=n==1?uint64_t{0}:n-2,
      .mutation_begin=at,.weight=n==1?-0.0f:float(n+1)};
    if(!zero)for(uint64_t p=0;p<3;++p)if(states[parent][p]!=states[n][p]){
      g.mutations[at]={.position=int32_t(p+1),.parent=states[parent][p],.reference=0,.has_reference=true,
        .alleles_begin=at,.allele_count=1};g.alleles[at++]=states[n][p];++edge.mutation_count;}}
  return finalize_graph(g,o,err);
}

inline bool exact_score(const graph& graph,uint64_t expected,error& err){
  memory_budget scratch{uint64_t{8}<<20};buffer<int32_t> assigned{scratch,true};uint64_t score{},ua{};
  return oracle(graph,assigned,score,ua,err)&&score==expected;
}

// The older one-site replay also checks parent remapping, IDs, edge weights,
// clades and all opaque payload. Extend its independent state check to EVERY
// reference position; a session fixture must not accidentally check only site1.
inline bool session_replay(const graph& source,const scored_spr_job& job){
  if(!replay(source,job))return false;
  const auto n=source.nodes.size();if(n>32)return false;
  const auto& move=job.metrics.move;uint64_t runtime{};
  for(uint64_t working=0;working<=n;++working){
    if(move.suppressed&&working==move.old_parent)continue;
    const auto original=working<n?working:move.old_destination_parent;
    for(uint64_t p=0;p<source.reference_sequence.size;++p)
      if(base(*job.snapshot,runtime,int32_t(p+1))!=base(source,original,int32_t(p+1)))return false;
    ++runtime;
  }
  return runtime==job.snapshot->nodes.size();
}

inline bool session_exact_output(const graph& source,const scored_spr_job& job,error& err){
  uint64_t score{},ua{};
  return session_replay(source,job)&&exact(*job.snapshot,*job.output,score,ua,err)&&
    job.metrics.reassignment.score==score&&job.metrics.validation.score==score&&job.metrics.validation.ua_score==ua;
}

constexpr scored_spr_pair promotion_pairs[3]{{2,3},{3,4},{3,2}};
constexpr uint64_t incumbent_scores[4]{6,5,4,4};
constexpr uint64_t candidate_scores[3]{5,4,5};

// Five distinct samples: CA,CA,AC,AC,AA. Two unsuppressed cherry moves give
// scores4,3,2 and node counts7,8,9. The extra AA leaf keeps a multifurcation
// through both moves and makes the accumulated merge cross its edge-index
// growth boundary (6,13,19 distinct edges).
inline bool make_failure_fixture(graph& g,const load_options& o,error& err){
  constexpr int32_t states[7][2]{{0,0},{0,0},{1,0},{1,0},{0,1},{0,1},{0,0}};
  constexpr char strings[]="AAsessionz0z1z2z3z4";
  if(!g.initialize({.nodes=7,.edges=6,.mutations=4,.alleles=4,.strings=19,.samples=5},o,err))return false;
  for(uint64_t i=0;i<19;++i)g.strings[i]=uint8_t(strings[i]);g.reference_sequence={0,2};g.reference_id={2,7};
  for(uint64_t n=0;n<7;++n){g.nodes[n].source_id=int64_t(n);if(n>=2){auto& node=g.nodes[n];
      node.samples_begin=n-2;node.sample_count=1;node.compat_sample_present=true;node.compat_sample={9+2*(n-2),2};
      g.samples[n-2]=node.compat_sample;}}
  uint64_t at{};for(uint64_t n=1;n<7;++n){const auto parent=n==1?uint64_t{0}:uint64_t{1};auto& edge=g.edges[n-1];
    edge={.source_id=int64_t(n-1),.parent=parent,.child=n,.clade=n==1?uint64_t{0}:n-2,.mutation_begin=at,.weight=1.0f};
    for(uint64_t p=0;p<2;++p)if(states[parent][p]!=states[n][p]){g.mutations[at]={.position=int32_t(p+1),.parent=states[parent][p],
        .reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=states[n][p];++edge.mutation_count;}}
  return finalize_graph(g,o,err);
}
constexpr scored_spr_pair failure_pairs[2]{{2,3},{4,5}};

} // namespace session_test
