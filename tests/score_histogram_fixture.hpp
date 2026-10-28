#pragma once
// Private valid10N13E source: a has cheap/direct and expensive/unary choices;
// b has TWO same-cost unary choices. Root contexts2 × a2 × b2 gives8 physical
// worlds but only2 clade-multiset topologies. No minimum/unique-tree filtering.
#include "edge_penalty_fixture.hpp"
#include "minimum_sampling_fixture.hpp"
#include "fitch_fixture.hpp"
namespace score_histogram_test {
using namespace ogi_phylo;namespace ep=edge_penalty_test;namespace mt=minimum_test;
constexpr uint64_t parent[]{0,0,1,1,2,2,3,3,3,7,8,3,9},child[]{1,2,3,6,3,6,4,7,8,4,5,9,5},clade[]{0,0,0,1,0,1,0,0,1,0,0,1,0},cost[]{2,1,0,5,1,0,0,4,2,0,0,2,0};
constexpr float weights[]{99,-0.0f,-13,3.25f,-17,0.5f,11,-0.0f,2.5f,23.5f,3.5f,-100,7.25f};
inline bool emit(graph& g,const load_options& o,error& e){if(!g.initialize({.nodes=10,.edges=13,.mutations=17,.alleles=17,.strings=128,.samples=6,.annotations=2},o,e))return false;
  for(uint64_t i=0;i<128;++i)g.strings[i]=uint8_t(0xa0+i%29);ep::bytes(g,0,"AAAref",6);g.reference_sequence={0,3};g.reference_id={3,3};
  for(uint64_t n=0;n<10;++n){g.strings[10+2*n]='n';g.strings[11+2*n]=uint8_t('A'+n);auto& node=g.nodes[n];node.source_id=ep::node_source(n);node.label={10+2*n,2};node.annotations_begin=n%2;node.annotation_count=1;}
  ep::bytes(g,40,"abc",3);ep::bytes(g,50,"alias-a",7);ep::bytes(g,60,"alias-b",7);ep::bytes(g,70,"alias-c",7);ep::bytes(g,80,"text\0tag",8);ep::bytes(g,90,"\xff" "ann",4);ep::bytes(g,100,"(archived:1);",13);ep::bytes(g,118,"chr1",4);g.annotations[0]={80,8};g.annotations[1]={90,4};g.newick={100,13};
  for(unsigned n=0;n<3;++n){g.samples[2*n]={40+n,1};g.samples[2*n+1]={50+10*n,7};auto& node=g.nodes[4+n];node.compat_sample_present=true;node.compat_sample=g.samples[2*n];node.samples_begin=2*n;node.sample_count=2;}
  uint64_t at{};for(uint64_t i=0;i<13;++i){g.edges[i]={.source_id=ep::edge_source(i),.parent=parent[i],.child=child[i],.clade=clade[i],.mutation_begin=at,.mutation_count=cost[i],.weight=weights[i]};for(uint64_t k=0;k<cost[i];++k){const bool event=i<2&&k+1==cost[i];g.mutations[at]={.position=event?2:1,.parent=0,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1,.chromosome={118,4}};g.alleles[at]=event?2:0;++at;}}g.format=source_format::usher;return at==17&&finalize_graph(g,o,e);}
struct oracle{mt::worlds worlds{};record_score_count rows[4]{};uint64_t support{},total{};bool kinds[8]{};
  bool initialize(const graph& source,bool exclude){*this={};if(!worlds.enumerate(source)||worlds.count!=8)return false;for(uint64_t i=0;i<worlds.count;++i){const auto& world=worlds.values[i];uint64_t score{};bool expensive{},other_b{};for(uint64_t e=0;e<world.edge_count;++e){const auto id=world.edges[e];expensive|=id==7;other_b|=id==11;if(!exclude||source.edges[id].parent!=source.root)score+=source.edges[id].mutation_count;}
      const auto kind=unsigned(world.edges[0]==1)*4+unsigned(expensive)*2+unsigned(other_b);if(kinds[kind])return false;kinds[kind]=true;uint64_t at{};while(at<support&&rows[at].score<score)++at;if(at==support||rows[at].score!=score){if(support==4)return false;for(auto j=support;j>at;--j)rows[j]=rows[j-1];rows[at]={score,0};++support;}++rows[at].multiplicity;++total;}
    return true;}
};
inline bool exact(const buffer<record_score_count>& got,const oracle& expected){if(got.size()!=expected.support)return false;for(uint64_t i=0;i<expected.support;++i)if(got[i].score!=expected.rows[i].score||got[i].multiplicity!=expected.rows[i].multiplicity)return false;return true;}
} // namespace score_histogram_test
