#pragma once

#include <ogi_phylo/graph.hpp>
#include <stdio.h>
#include <string.h>

// Tiny authored inputs and a direct label-assignment oracle. The oracle does
// not use Sankoff/Fitch recurrences, message masks, or production class tables.
namespace rs_tree_test {
using namespace ogi_phylo;
constexpr uint64_t none=__UINT64_MAX__;
constexpr unsigned max_nodes=12,max_sites=8,max_logical=16;
struct specification {
  uint64_t nodes{4},sites{1};
  uint64_t parent[max_nodes]{none,0,1,1};
  uint8_t reference[max_sites]{};
  // Zero means an absent incoming-edge entry, which inherits the parent mask.
  uint8_t overrides[max_nodes][max_sites]{};
  // Zero means one name on a physical leaf; two exercises condensed names.
  uint8_t names[max_nodes]{};
  bool duplicate_names{};
};
inline unsigned first(uint8_t mask){unsigned s{};while(!(mask&(1u<<s)))++s;return s;}
inline unsigned population(uint8_t mask){unsigned n{};for(unsigned s=0;s<4;++s)n+=bool(mask&(1u<<s));return n;}
inline void masks(const specification& spec,uint8_t (&out)[max_nodes][max_sites]){
  for(uint64_t site=0;site<spec.sites;++site)out[0][site]=uint8_t(1u<<spec.reference[site]);
  for(uint64_t n=1;n<spec.nodes;++n)for(uint64_t site=0;site<spec.sites;++site)
    out[n][site]=spec.overrides[n][site]?spec.overrides[n][site]:out[spec.parent[n]][site];
}
inline bool fixture(graph& graph,const load_options& options,error& err,const specification& spec){
  if(spec.nodes>max_nodes||spec.sites>max_sites)return false;
  uint64_t children[max_nodes]{},mutations{},alleles{},samples{},string_bytes=spec.sites;
  char names[max_nodes][2][64]{};uint64_t lengths[max_nodes][2]{};
  for(uint64_t n=1;n<spec.nodes;++n){if(spec.parent[n]>=n)return false;++children[spec.parent[n]];
    for(uint64_t site=0;site<spec.sites;++site)if(spec.overrides[n][site]){++mutations;alleles+=population(spec.overrides[n][site]);}}
  for(uint64_t n=1;n<spec.nodes;++n)if(!children[n]){const unsigned count=spec.names[n]?spec.names[n]:1;if(count>2)return false;
    for(unsigned j=0;j<count;++j){const auto size=snprintf(names[n][j],sizeof names[n][j],"same-prefix-logical-leaf-%llu-%u",
      static_cast<unsigned long long>(spec.duplicate_names?0:n),spec.duplicate_names?0:j);
      if(size<0||size>=int(sizeof names[n][j]))return false;lengths[n][j]=uint64_t(size);string_bytes+=uint64_t(size);++samples;}}
  if(!graph.initialize({.nodes=spec.nodes,.edges=spec.nodes-1,.mutations=mutations,.alleles=alleles,
      .strings=string_bytes,.samples=samples},options,err))return false;
  for(uint64_t site=0;site<spec.sites;++site)graph.strings[site]=uint8_t("ACGT"[spec.reference[site]]);
  graph.reference_sequence={0,spec.sites};
  uint8_t inherited[max_nodes][max_sites]{};masks(spec,inherited);
  uint64_t mutation{},allele{},sample{},text=spec.sites,clades[max_nodes]{};
  for(uint64_t n=1;n<spec.nodes;++n){const auto parent=spec.parent[n];auto& edge=graph.edges[n-1];
    edge={.source_id=int64_t(n*11),.parent=parent,.child=n,.clade=clades[parent]++,.mutation_begin=mutation,.weight=float(n+4)};
    for(uint64_t site=0;site<spec.sites;++site){const auto mask=spec.overrides[n][site];if(!mask)continue;
      auto& m=graph.mutations[mutation++];m={.position=int32_t(site+1),.parent=int32_t(first(inherited[parent][site])),
        .reference=int32_t(spec.reference[site]),.has_reference=true,.alleles_begin=allele,.allele_count=population(mask)};
      for(unsigned state=0;state<4;++state)if(mask&(1u<<state))graph.alleles[allele++]=int32_t(state);++edge.mutation_count;}
    if(!children[n]){const unsigned count=spec.names[n]?spec.names[n]:1;auto& leaf=graph.nodes[n];leaf.samples_begin=sample;leaf.sample_count=count;
      for(unsigned j=0;j<count;++j){const auto length=lengths[n][j];for(uint64_t k=0;k<length;++k)graph.strings[text+k]=uint8_t(names[n][j][k]);
        graph.samples[sample++]={text,length};if(!j){leaf.compat_sample_present=true;leaf.compat_sample={text,length};}text+=length;}}}
  return finalize_graph(graph,options,err);
}
struct direct_result {uint64_t total{},ua{},logical_leaves{},nodes{};};
inline direct_result exhaustive(const specification& spec){
  direct_result out{};uint8_t observed[max_nodes][max_sites]{};masks(spec,observed);
  uint64_t parent[max_logical]{},physical_children[max_nodes]{};
  uint64_t physical[max_logical]{};bool terminal[max_logical]{};uint64_t nodes=spec.nodes;
  for(uint64_t n=1;n<spec.nodes;++n){parent[n]=spec.parent[n];++physical_children[spec.parent[n]];physical[n]=n;}
  for(uint64_t n=1;n<spec.nodes;++n)if(!physical_children[n]){const auto names=spec.names[n]?spec.names[n]:1;out.logical_leaves+=names;
    if(names==1)terminal[n]=true;else for(unsigned j=0;j<names;++j){parent[nodes]=n;physical[nodes]=n;terminal[nodes]=true;++nodes;}}
  out.nodes=nodes;
  // Tests deliberately keep this exponential independent oracle tiny.
  if(nodes>10||nodes>max_logical)return {none,none,none,nodes};
  for(uint64_t site=0;site<spec.sites;++site){uint64_t best=none,best_inside=none;uint8_t root_states{};
    const uint64_t assignments=uint64_t{1}<<(2*(nodes-1));
    for(uint64_t assignment=0;assignment<assignments;++assignment){uint8_t states[max_logical]{};states[0]=spec.reference[site];bool allowed=true;
      for(uint64_t n=1;n<nodes;++n){states[n]=uint8_t((assignment>>(2*(n-1)))&3);
        if(terminal[n]&&!(observed[physical[n]][site]&(1u<<states[n]))){allowed=false;break;}}
      if(!allowed)continue;uint64_t cost{},inside{};
      for(uint64_t n=1;n<nodes;++n){const uint64_t change=states[n]!=states[parent[n]];cost+=change;if(parent[n])inside+=change;}
      if(cost<best)best=cost;if(inside<best_inside){best_inside=inside;root_states=uint8_t(1u<<states[1]);}
      else if(inside==best_inside)root_states|=uint8_t(1u<<states[1]);}
    out.total+=best;out.ua+=!(root_states&(1u<<spec.reference[site]));
  }
  return out;
}
inline specification two(uint8_t a,uint8_t b,unsigned reference=0){specification s{};s.reference[0]=uint8_t(reference);s.overrides[2][0]=a;s.overrides[3][0]=b;return s;}
} // namespace rs_tree_test
