#pragma once
// Test-only exhaustive whole-world oracle. Shared AB has two entry contexts,
// a sibling cost at each root, and two physical a edges. Cost is stored RECORDS,
// independent of endpoint genotype differences and old float weights.
#include "minimum_sampling_fixture.hpp"
#include "fitch_fixture.hpp"
#include "larch3_science_fixture.hpp"
namespace edge_penalty_test {
using namespace ogi_phylo;namespace mt=minimum_test;
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr uint64_t parent[]{0,0,1,1,2,2,3,3,3,7},child[]{1,2,3,6,3,6,4,7,5,4},clade[]{0,0,0,1,0,1,0,0,1,0},cost[]{2,1,0,5,1,0,0,4,2,0};
constexpr float old_weights[]{99,-0.0f,-13,3.25f,-17,0.5f,11,-0.0f,2.5f,23.5f};
constexpr uint64_t conditioned[2][10]{{9,4,9,9,4,4,4,8,4,8},{7,3,7,7,3,3,3,7,3,7}};
constexpr uint64_t penalties[2][10]{{5,0,5,5,0,0,0,4,0,4},{4,0,4,4,0,0,0,4,0,4}};
constexpr int64_t node_source(uint64_t n){return n%2?-17:991;}
constexpr int64_t edge_source(uint64_t e){return e%2?-99:711;}
inline load_options options(memory_budget& memory,storage_backend storage=storage_backend::chain,const graph* source=nullptr){load_options o{.memory=&memory,.storage=storage,.workers=1,.max_nodes=1024,.max_edges=4096};if(source)o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return o;}
inline void bytes(graph& g,uint64_t offset,const char* value,size_t size){for(size_t i=0;i<size;++i)g.strings[offset+i]=uint8_t(value[i]);}
inline bool emit(graph& g,const load_options& o,error& e){if(!g.initialize({.nodes=8,.edges=10,.mutations=15,.alleles=15,.strings=128,.samples=6,.annotations=2},o,e))return false;
  for(uint64_t i=0;i<128;++i)g.strings[i]=uint8_t(0xa0+i%29);bytes(g,0,"AAAref",6);g.reference_sequence={0,3};g.reference_id={3,3};
  for(uint64_t n=0;n<8;++n){g.strings[10+2*n]='n';g.strings[11+2*n]=uint8_t('A'+n);auto& node=g.nodes[n];node.source_id=node_source(n);node.label={10+2*n,2};node.annotations_begin=n%2;node.annotation_count=1;}
  bytes(g,40,"abc",3);bytes(g,50,"alias-a",7);bytes(g,60,"alias-b",7);bytes(g,70,"alias-c",7);bytes(g,80,"text\0tag",8);bytes(g,90,"\xff" "ann",4);bytes(g,100,"(archived:1);",13);bytes(g,118,"chr1",4);
  g.annotations[0]={80,8};g.annotations[1]={90,4};g.newick={100,13};for(unsigned n=0;n<3;++n){g.samples[2*n]={40+n,1};g.samples[2*n+1]={50+10*n,7};auto& node=g.nodes[4+n];node.compat_sample_present=true;node.compat_sample=g.samples[2*n];node.samples_begin=2*n;node.sample_count=2;}
  uint64_t at{};for(uint64_t i=0;i<10;++i){g.edges[i]={.source_id=edge_source(i),.parent=parent[i],.child=child[i],.clade=clade[i],.mutation_begin=at,.mutation_count=cost[i],.weight=old_weights[i]};
    for(uint64_t k=0;k<cost[i];++k){const bool event=i<2&&k+1==cost[i];g.mutations[at]={.position=event?2:1,.parent=0,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1,.chromosome={118,4}};g.alleles[at]=event?2:0;++at;}}
  g.format=source_format::usher;return at==15&&finalize_graph(g,o,e);}
struct oracle{mt::worlds worlds{};record_edge_score rows[10]{};uint64_t minimum{},world_costs[4]{};
  bool initialize(const graph& source,bool exclude){*this={};if(!worlds.enumerate(source)||worlds.count!=4)return false;minimum=mt::none;for(auto& r:rows)r.constrained_min=mt::none;
    for(uint64_t i=0;i<worlds.count;++i){const auto& world=worlds.values[i];for(uint64_t j=0;j<world.edge_count;++j){const auto id=world.edges[j];if(!exclude||source.edges[id].parent!=source.root)world_costs[i]+=source.edges[id].mutation_count;}if(world_costs[i]<minimum)minimum=world_costs[i];
      for(uint64_t j=0;j<world.edge_count;++j){auto& r=rows[world.edges[j]];if(world_costs[i]<r.constrained_min)r.constrained_min=world_costs[i];}}
    for(auto& r:rows){if(r.constrained_min==mt::none)return false;r.penalty=r.constrained_min-minimum;}return true;}};
inline bool same_except_weights(const graph& source,const graph& out,const record_edge_score* expected){if(source.finalized!=out.finalized||source.root!=out.root||source.format!=out.format||source.nodes.size()!=out.nodes.size()||source.edges.size()!=out.edges.size()||source.mutations.size()!=out.mutations.size()||source.alleles.size()!=out.alleles.size()||source.strings.size()!=out.strings.size()||source.samples.size()!=out.samples.size()||source.annotations.size()!=out.annotations.size()||source.reference_sequence.offset!=out.reference_sequence.offset||source.reference_sequence.size!=out.reference_sequence.size||source.reference_id.offset!=out.reference_id.offset||source.reference_id.size!=out.reference_id.size||source.newick.offset!=out.newick.offset||source.newick.size!=out.newick.size)return false;
  for(uint64_t i=0;i<source.strings.size();++i)if(source.strings[i]!=out.strings[i])return false;for(uint64_t i=0;i<source.samples.size();++i)if(source.samples[i].offset!=out.samples[i].offset||source.samples[i].size!=out.samples[i].size)return false;for(uint64_t i=0;i<source.annotations.size();++i)if(source.annotations[i].offset!=out.annotations[i].offset||source.annotations[i].size!=out.annotations[i].size)return false;
  for(uint64_t n=0;n<source.nodes.size();++n){if(!larch3_test::same_node_payload(source,n,out,n))return false;const auto& a=source.nodes[n];const auto& b=out.nodes[n];if(a.outgoing_begin!=b.outgoing_begin||a.outgoing_count!=b.outgoing_count||a.incoming_begin!=b.incoming_begin||a.incoming_count!=b.incoming_count||source.topological[n]!=out.topological[n])return false;}
  for(uint64_t i=0;i<source.edges.size();++i){if(source.outgoing[i]!=out.outgoing[i]||source.incoming[i]!=out.incoming[i])return false;const auto& a=source.edges[i];const auto& b=out.edges[i];if(a.source_id!=b.source_id||a.parent!=b.parent||a.child!=b.child||a.clade!=b.clade||a.mutation_begin!=b.mutation_begin||a.mutation_count!=b.mutation_count||larch3_test::float_bits(b.weight)!=larch3_test::float_bits(float(expected[i].penalty)))return false;}
  for(uint64_t i=0;i<source.mutations.size();++i){const auto& a=source.mutations[i];const auto& b=out.mutations[i];if(a.position!=b.position||a.parent!=b.parent||a.reference!=b.reference||a.has_reference!=b.has_reference||a.alleles_begin!=b.alleles_begin||a.allele_count!=b.allele_count||a.chromosome.offset!=b.chromosome.offset||a.chromosome.size!=b.chromosome.size)return false;}for(uint64_t i=0;i<source.alleles.size();++i)if(source.alleles[i]!=out.alleles[i])return false;return true;}
inline bool literal_owned(const graph& g,bool exclude){if(!g.finalized||g.root||g.format!=source_format::usher||g.nodes.size()!=8||g.edges.size()!=10||g.mutations.size()!=15||g.alleles.size()!=15||g.strings.size()!=128||g.samples.size()!=6||g.annotations.size()!=2||g.newick.size!=13||g.newick.offset!=100)return false;
  for(unsigned n=0;n<8;++n){const auto& node=g.nodes[n];if(node.source_id!=node_source(n)||node.label.offset!=10+2*n||node.label.size!=2||g.strings[node.label.offset]!='n'||g.strings[node.label.offset+1]!=uint8_t('A'+n)||node.annotation_count!=1||node.annotations_begin!=n%2)return false;auto cursor=g.genome_storage.begin(node.genome);genome_entry value{};if(n){if(!g.genome_storage.next(cursor,value)||value.position!=2||value.base!=2)return false;}if(g.genome_storage.next(cursor,value))return false;
    if(n>=4&&n<=6){const auto first=2*(n-4);if(!node.compat_sample_present||node.sample_count!=2||node.samples_begin!=first||g.samples[first].size!=1||g.strings[g.samples[first].offset]!=uint8_t('a'+n-4)||g.samples[first+1].size!=7||g.strings[g.samples[first+1].offset+6]!=uint8_t('a'+n-4))return false;}}
  uint64_t at{};for(uint64_t i=0;i<10;++i){const auto& edge=g.edges[i];if(edge.source_id!=edge_source(i)||edge.parent!=parent[i]||edge.child!=child[i]||edge.clade!=clade[i]||edge.mutation_begin!=at||edge.mutation_count!=cost[i]||larch3_test::float_bits(edge.weight)!=larch3_test::float_bits(float(penalties[exclude][i])))return false;
    for(uint64_t k=0;k<cost[i];++k){const bool event=i<2&&k+1==cost[i];const auto& m=g.mutations[at];if(m.position!=(event?2:1)||m.parent||!m.has_reference||m.reference||m.alleles_begin!=at||m.allele_count!=1||g.alleles[at]!=(event?2:0)||m.chromosome.offset!=118||m.chromosome.size!=4)return false;++at;}}return at==15;}
} // namespace edge_penalty_test
