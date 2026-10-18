#pragma once

// Independent literal state/topology oracle shared only by sampling tests.
#include <ogi_phylo/sampling.hpp>
#include <stdio.h>

namespace sampling_test {
using namespace ogi_phylo;
constexpr storage_backend pools[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
constexpr bool booleans[]{false,true};
constexpr uint64_t long_label_bytes=17001;
constexpr uint64_t string_bytes=32+long_label_bytes+1;
constexpr uint64_t parents[13]{0,0,1,1,1,2,2,2,3,3,4,5,5};
constexpr uint64_t children[13]{1,2,6,7,8,3,4,8,6,7,5,6,7};
constexpr uint64_t clades[13]{0,0,0,1,2,0,0,1,0,1,0,0,1};
constexpr int32_t states[9][4]{{0,1,2,3},{1,1,2,3},{1,1,2,3},{1,2,2,3},
                              {1,3,2,3},{1,2,2,3},{3,1,2,0},{1,3,0,3},{2,1,2,3}};
constexpr uint64_t permutation[9]{5,2,7,1,8,0,6,4,3};
inline uint64_t runtime_node(uint64_t logical, bool reordered) { return reordered ? permutation[logical] : logical; }
inline uint64_t logical_node(uint64_t runtime, bool reordered) {
  for (uint64_t i=0;i<9;++i) if (runtime_node(i,reordered)==runtime) return i;
  return 99;
}
inline uint64_t runtime_edge(uint64_t logical, bool reordered) { return reordered ? 12-logical : logical; }

// The UA chooses a three-leaf polytomy or a branch with two completions.
// Those three complete trees have local-choice probabilities 1/2,1/4,1/4.
// Shared runtime leaves have aliases; neither names nor old source_id identify them.
inline bool fixture(graph& g,const load_options& options,error& err,bool reordered=false) {
  uint64_t mutation_count=26,allele_count=26;
  for(uint64_t e=0;e<13;++e) for(uint64_t p=0;p<3;++p)
    if(states[parents[e]][p]!=states[children[e]][p]) { ++mutation_count; ++allele_count; }
  if(!g.initialize({.nodes=9,.edges=13,.mutations=mutation_count,.alleles=allele_count,
                   .strings=string_bytes,.samples=4,.annotations=2},options,err)) return false;
  for(uint64_t i=0;i<g.strings.size();++i) g.strings[i]=uint8_t((i*37)%251);
  for(uint64_t i=0;i<4;++i) g.strings[i]=uint8_t("ACGT"[i]);
  g.strings[4]='r';g.strings[5]='e';g.strings[6]='f';g.strings[7]=0;g.strings[8]='x';
  g.strings[16]='a';g.strings[17]='b';g.strings[18]='c';
  g.reference_sequence={0,4};g.reference_id={4,5};g.newick={9,3};
  g.samples[0]={16,1};g.samples[1]={17,1};g.samples[2]={16,1};g.samples[3]={32,long_label_bytes};
  g.annotations[0]={9,3};g.annotations[1]={32,long_label_bytes};
  for(uint64_t n=0;n<9;++n) {
    auto& out=g.nodes[runtime_node(n,reordered)];
    out.source_id=int64_t(9000+n*31);out.label={32,long_label_bytes};
    out.annotations_begin=n%2;out.annotation_count=1;
    if(n>=6) {
      out.samples_begin=n==6?0:n==7?2:3;out.sample_count=n==6?2:1;
      out.compat_sample_present=true;out.compat_sample=g.samples[out.samples_begin];
    }
  }
  uint64_t m=0,a=0;
  for(uint64_t e=0;e<13;++e) {
    auto& out=g.edges[runtime_edge(e,reordered)];
    out={.source_id=int64_t(70000+e*17),.parent=runtime_node(parents[e],reordered),
      .child=runtime_node(children[e],reordered),.clade=clades[e],.mutation_begin=m,.weight=float(e+1)};
    if(e==0) out.weight=-0.0f;
    auto add=[&](uint64_t p,uint64_t count) {
      g.mutations[m++]={.position=int32_t(p+1),.parent=states[parents[e]][p],.reference=2,
        .has_reference=true,.alleles_begin=a,.allele_count=count,.chromosome={9,3}};
      if(count) { g.alleles[a++]=states[children[e]][p]; if(count==2)g.alleles[a++]=(states[children[e]][p]+1)%4; }
      ++out.mutation_count;
    };
    add(3,0); // Empty allele projects to A, then a later record overwrites it.
    for(uint64_t p=3;p-- >0;) if(states[parents[e]][p]!=states[children[e]][p])add(p,1);
    add(3,2); // First allele wins; keep the unused second allele exactly.
  }
  return m==mutation_count && a==allele_count && finalize_graph(g,options,err);
}
inline bool same_text(const graph& a,text_ref x,const graph& b,text_ref y) {
  if(x.size!=y.size)return false;
  for(uint64_t i=0;i<x.size;++i)if(a.strings[x.offset+i]!=b.strings[y.offset+i])return false;
  return true;
}
inline bool literal_states(const graph& result,bool reordered) {
  bool leaves[3]{};
  for(uint64_t n=0;n<result.nodes.size();++n) {
    const auto& node=result.nodes[n];if(node.source_id<0)return false;
    const auto logical=logical_node(uint64_t(node.source_id),reordered);if(logical>=9)return false;
    int32_t actual[4]{0,1,2,3};auto cursor=result.genome_storage.begin(node.genome);genome_entry entry{};
    while(result.genome_storage.next(cursor,entry)) {
      if(entry.position<1||entry.position>4)return false;
      actual[entry.position-1]=entry.base;
    }
    for(unsigned p=0;p<4;++p)if(actual[p]!=states[logical][p])return false;
    if(logical>=6){if(leaves[logical-6])return false;leaves[logical-6]=true;}
  }
  return leaves[0]&&leaves[1]&&leaves[2];
}
inline uint64_t avalanche(uint64_t value) {
  value=(value^(value>>30))*0xbf58476d1ce4e5b9ULL;
  value=(value^(value>>27))*0x94d049bb133111ebULL;return value^(value>>31);
}
struct choices { uint64_t edges[13]{},nodes[9]{},edge_count{},node_count{},draws{}; };
inline choices oracle(const graph& source,uint64_t seed,uint64_t id) {
  choices out{};out.nodes[out.node_count++]=source.root;
  uint64_t state=seed^avalanche(id+0x9e3779b97f4a7c15ULL);
  for(uint64_t head=0;head<out.node_count;++head) {
    const auto& n=source.nodes[out.nodes[head]];
    for(uint64_t begin=0;begin<n.outgoing_count;) {
      uint64_t end=begin+1;
      while(end<n.outgoing_count && source.edges[source.outgoing[n.outgoing_begin+end]].clade==
            source.edges[source.outgoing[n.outgoing_begin+begin]].clade)++end;
      const uint64_t bound=end-begin;uint64_t selected=0;
      if(bound>1){uint64_t draw{};do{state+=0x9e3779b97f4a7c15ULL;draw=avalanche(state);++out.draws;}
        while(draw<(uint64_t(0)-bound)%bound);selected=draw%bound;}
      const auto edge=source.outgoing[n.outgoing_begin+begin+selected];
      out.edges[out.edge_count++]=edge;out.nodes[out.node_count++]=source.edges[edge].child;begin=end;
    }
  }
  return out;
}
inline bool oracle_matches(const graph& source,const graph& output,uint64_t seed,uint64_t id,
                           const sampling_metrics& metrics) {
  const auto expected=oracle(source,seed,id);
  if(expected.node_count!=output.nodes.size()||expected.edge_count!=output.edges.size()||expected.draws!=metrics.rng_draws)return false;
  for(uint64_t n=0;n<expected.node_count;++n)if(output.nodes[n].source_id!=int64_t(expected.nodes[n]))return false;
  for(uint64_t e=0;e<expected.edge_count;++e)if(output.edges[e].source_id!=int64_t(expected.edges[e]))return false;
  return true;
}
inline bool exact_payloads(const graph& source,const graph& out) {
  if(!same_text(source,source.reference_sequence,out,out.reference_sequence)||
     !same_text(source,source.reference_id,out,out.reference_id))return false;
  for(uint64_t i=0;i<out.nodes.size();++i){
    const auto& n=out.nodes[i];if(n.source_id<0||uint64_t(n.source_id)>=source.nodes.size())return false;
    const auto& s=source.nodes[uint64_t(n.source_id)];
    if(n.kind!=s.kind||n.compat_sample_present!=s.compat_sample_present||n.sample_count!=s.sample_count||
       n.annotation_count!=s.annotation_count||!same_text(source,s.label,out,n.label)||
       !same_text(source,s.compat_sample,out,n.compat_sample))return false;
    for(uint64_t j=0;j<n.sample_count;++j)if(!same_text(source,source.samples[s.samples_begin+j],out,out.samples[n.samples_begin+j]))return false;
    for(uint64_t j=0;j<n.annotation_count;++j)if(!same_text(source,source.annotations[s.annotations_begin+j],out,out.annotations[n.annotations_begin+j]))return false;
  }
  for(uint64_t i=0;i<out.edges.size();++i){
    const auto& e=out.edges[i];if(e.source_id<0||uint64_t(e.source_id)>=source.edges.size())return false;
    const auto& s=source.edges[uint64_t(e.source_id)];uint32_t x{},y{};memcpy(&x,&e.weight,4);memcpy(&y,&s.weight,4);
    if(x!=y||e.clade!=s.clade||e.mutation_count!=s.mutation_count||
       out.nodes[e.parent].source_id!=int64_t(s.parent)||out.nodes[e.child].source_id!=int64_t(s.child))return false;
    for(uint64_t j=0;j<e.mutation_count;++j){
      const auto& a=out.mutations[e.mutation_begin+j];const auto& b=source.mutations[s.mutation_begin+j];
      if(a.position!=b.position||a.parent!=b.parent||a.reference!=b.reference||a.has_reference!=b.has_reference||
         a.allele_count!=b.allele_count||!same_text(source,b.chromosome,out,a.chromosome))return false;
      for(uint64_t k=0;k<a.allele_count;++k)if(out.alleles[a.alleles_begin+k]!=source.alleles[b.alleles_begin+k])return false;
    }
  }
  return true;
}
// Exact retained bytes, not a fingerprint, detect source table writes.
struct frozen_tables {
  node nodes[9];edge edges[13];mutation mutations[100];int32_t alleles[100];uint8_t strings[string_bytes];
  text_ref samples[4],annotations[2];uint64_t incoming[13],outgoing[13],topological[9];
  graph_metrics metrics{};genome_metrics genomes{};uint64_t mutation_count{},allele_count{},allocations{},live{},copies{};
  explicit frozen_tables(const graph& g):metrics{g.metrics},genomes{g.genome_storage.metrics()},
    mutation_count{g.mutations.size()},allele_count{g.alleles.size()},allocations{g.memory->allocation_count()},
    live{g.memory->current()},copies{g.memory->tracked_copy_bytes()} {
    for(uint64_t i=0;i<9;++i){nodes[i]=g.nodes[i];topological[i]=g.topological[i];}
    for(uint64_t i=0;i<13;++i){edges[i]=g.edges[i];incoming[i]=g.incoming[i];outgoing[i]=g.outgoing[i];}
    for(uint64_t i=0;i<mutation_count;++i)mutations[i]=g.mutations[i];
    for(uint64_t i=0;i<allele_count;++i)alleles[i]=g.alleles[i];
    for(uint64_t i=0;i<string_bytes;++i)strings[i]=g.strings[i];
    for(uint64_t i=0;i<4;++i)samples[i]=g.samples[i];for(uint64_t i=0;i<2;++i)annotations[i]=g.annotations[i];
  }
  bool unchanged(const graph& g)const {
    if(memcmp(&metrics,&g.metrics,sizeof(metrics))||memcmp(&genomes,&g.genome_storage.metrics(),sizeof(genomes))||
       allocations!=g.memory->allocation_count()||live!=g.memory->current()||copies!=g.memory->tracked_copy_bytes())return false;
    for(uint64_t i=0;i<9;++i)if(memcmp(&nodes[i],&g.nodes[i],sizeof(node))||topological[i]!=g.topological[i])return false;
    for(uint64_t i=0;i<13;++i)if(memcmp(&edges[i],&g.edges[i],sizeof(edge))||incoming[i]!=g.incoming[i]||outgoing[i]!=g.outgoing[i])return false;
    for(uint64_t i=0;i<mutation_count;++i)if(memcmp(&mutations[i],&g.mutations[i],sizeof(mutation)))return false;
    for(uint64_t i=0;i<allele_count;++i)if(alleles[i]!=g.alleles[i])return false;
    for(uint64_t i=0;i<string_bytes;++i)if(strings[i]!=g.strings[i])return false;
    for(uint64_t i=0;i<4;++i)if(memcmp(&samples[i],&g.samples[i],sizeof(text_ref)))return false;
    for(uint64_t i=0;i<2;++i)if(memcmp(&annotations[i],&g.annotations[i],sizeof(text_ref)))return false;
    return true;
  }
};
} // namespace sampling_test
