#pragma once
// Literal scientific continuation, independent of production SPR/DP. Two
// minimum-record embeddings share INNER descendants, not only terminal leaves.
#include "minimum_sampling_fixture.hpp"
namespace minimum_spr_test {
using namespace ogi_phylo;
namespace mt=minimum_test;
constexpr uint64_t parents[12]{0,1,2,2,3,3,4,4,1,1,10,10};
constexpr uint64_t children[12]{1,2,3,4,5,6,7,8,9,10,3,4};
constexpr uint64_t clades[12]{0,0,0,1,0,1,0,1,1,0,0,1};
constexpr float weights[12]{-0.0f,3,4,5,6,7,8,9,10,99,4,5};
constexpr uint8_t states[11][3]{{0,0,0},{0,1,0},{1,1,0},{2,1,0},{2,1,0},
  {0,1,0},{1,1,0},{0,1,0},{1,1,0},{0,1,0},{3,1,0}};
inline bool fixture(graph& output,const load_options& options,error& err) {
  if (!output.initialize({.nodes=11,.edges=12,.mutations=11,.alleles=11,.strings=64,.samples=5,.annotations=2},options,err)) return false;
  for (uint64_t i=0;i<64;++i) output.strings[i]='.';
  constexpr uint8_t reference[]{'A','A','A','r','e','f',0,'c','l','i','p'};
  for (uint64_t i=0;i<sizeof(reference);++i) output.strings[i]=reference[i];
  output.reference_sequence={0,3}; output.reference_id={3,8};
  memcpy(&output.strings[40],"tagxy",5); output.annotations[0]={40,3}; output.annotations[1]={43,2};
  for (uint64_t n=0;n<11;++n) { auto& node=output.nodes[n]; node.source_id=n%2 ? -17 : 991;
    output.strings[12+n]=uint8_t('A'+n); node.label={12+n,1}; node.annotations_begin=n%2; node.annotation_count=1;
    if (n>=5 && n<10) { output.strings[28+n-5]=uint8_t('a'+n-5); output.samples[n-5]={28+n-5,1}; node.samples_begin=n-5; node.sample_count=1; node.compat_sample_present=true; node.compat_sample=output.samples[n-5]; }
  }
  uint64_t at{};
  for (uint64_t e=0;e<12;++e) { auto& edge=output.edges[e];
    edge={.source_id=int64_t(1000+17*e),.parent=parents[e],.child=children[e],.clade=clades[e],.mutation_begin=at,.weight=weights[e]};
    for (unsigned p=0;p<3;++p) if (states[parents[e]][p]!=states[children[e]][p]) {
      output.mutations[at]={.position=int32_t(p+1),.parent=states[parents[e]][p],.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1,.chromosome={40,3}};
      output.alleles[at++]=states[children[e]][p]; ++edge.mutation_count;
    }
  }
  return at==11 && finalize_graph(output,options,err);
}
// Predicted BEFORE execution using an independent ordered-parent/Sankoff model.
// Sampling1979 and SPR2718 share logical IDs12..15; FOUR VALID trials each.
constexpr uint64_t attempts[4][4]{{4,3,1,1},{4,2,2,1},{9,4,2,5},{1,1,1,4}};
constexpr uint64_t sources[4][4]{{6,6,9,3},{5,5,6,4},{6,9,9,6},{4,6,7,9}};
constexpr uint64_t destinations[4][4]{{3,2,2,5},{1,3,3,1},{8,7,4,9},{8,3,2,4}};
constexpr uint64_t final_scores[4]{3,3,2,3};
template<class Report> bool trace(const Report& actual,unsigned index) {
  if (index>=4 || actual.id!=12+index || actual.initial.score!=3 || actual.initial.ua_score!=1 ||
      actual.final_score!=final_scores[index] || actual.final_ua_score!=1 || actual.completed_trials!=4 ||
      actual.accepted!=(index==2 ? 1u : 0u) || actual.ties!=(index==2 ? 1u : 4u) || actual.worse!=(index==2 ? 2u : 0u)) return false;
  for (unsigned t=0;t<4;++t) { const auto& trial=actual.trials[t]; const bool accepted=index==2 && t==1;
    if (trial.attempts!=attempts[index][t] || trial.move.src!=sources[index][t] || trial.move.dst!=destinations[index][t] ||
        trial.candidate_score!=(accepted ? 2u : 3u) || trial.accepted!=accepted) return false;
  }
  return true;
}
} // namespace minimum_spr_test
