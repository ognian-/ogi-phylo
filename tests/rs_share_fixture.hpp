#pragma once
#include "rs_fold_fixture.hpp"

namespace rs_share_test {
using namespace ogi_phylo;
enum class topology {star,balanced,crossed,condensed};
struct configuration {
  topology shape{topology::balanced};
  uint64_t sites{8};
  uint8_t reference[8]{0,1,2,3,0,1,2,3};
  uint8_t masks[4][8]{};
  const char* reference_id{"reference-one"};
  bool lowercase_reference{},different_last_name{};
  configuration(){constexpr uint8_t a[]{3,6,15,2,1,3,6,15},b[]{5,9,15,2,4,5,9,15};
    for(unsigned leaf=0;leaf<4;++leaf)for(unsigned site=0;site<8;++site)masks[leaf][site]=leaf<2?a[site]:b[site];}
};
inline bool fixture(graph& graph,const load_options& options,error& err,const configuration& config){
  constexpr uint64_t none=__UINT64_MAX__;uint64_t nodes{},parents[8]{none,0},leaf_rank[8]{none,none,none,none,none,none,none,none};
  unsigned counts[8]{};
  if(config.shape==topology::star){nodes=6;for(unsigned n=2;n<6;++n){parents[n]=1;leaf_rank[n]=n-2;counts[n]=1;}}
  else if(config.shape==topology::condensed){nodes=4;parents[2]=parents[3]=1;leaf_rank[2]=0;leaf_rank[3]=2;counts[2]=counts[3]=2;}
  else{nodes=8;parents[2]=parents[3]=1;parents[4]=parents[5]=2;parents[6]=parents[7]=3;
    const unsigned balanced[]{0,1,2,3},crossed[]{0,2,1,3};const auto* ranks=config.shape==topology::balanced?balanced:crossed;
    for(unsigned n=4;n<8;++n){leaf_rank[n]=ranks[n-4];counts[n]=1;}}
  if(config.sites>8)return false;char names[4][64]{};uint64_t name_sizes[4]{},strings=config.sites+strlen(config.reference_id),alleles{},mutations{};
  for(unsigned leaf=0;leaf<4;++leaf){const auto size=snprintf(names[leaf],sizeof names[leaf],"identical-long-name-prefix-%u%s",leaf,
      config.different_last_name&&leaf==3?"-different":"");if(size<=0||size>=int(sizeof names[leaf]))return false;name_sizes[leaf]=uint64_t(size);strings+=uint64_t(size);}
  for(unsigned n=1;n<nodes;++n)if(counts[n])for(uint64_t site=0;site<config.sites;++site){const auto mask=config.masks[leaf_rank[n]][site];if(!mask)return false;
    for(unsigned alias=1;alias<counts[n];++alias)if(config.masks[leaf_rank[n]+alias][site]!=mask)return false;
    ++mutations;alleles+=rs_tree_test::population(mask);}
  if(!graph.initialize({.nodes=nodes,.edges=nodes-1,.mutations=mutations,.alleles=alleles,.strings=strings,.samples=4},options,err))return false;
  for(uint64_t site=0;site<config.sites;++site)graph.strings[site]=uint8_t((config.lowercase_reference?"acgt":"ACGT")[config.reference[site]]);
  graph.reference_sequence={0,config.sites};uint64_t text=config.sites;const auto reference_size=strlen(config.reference_id);graph.reference_id={text,reference_size};
  for(size_t i=0;i<reference_size;++i)graph.strings[text+i]=uint8_t(config.reference_id[i]);text+=reference_size;uint64_t sample{},mutation{},allele{},slots[8]{};
  for(unsigned n=1;n<nodes;++n){auto& edge=graph.edges[n-1];edge={.parent=parents[n],.child=n,.clade=slots[parents[n]]++,.mutation_begin=mutation};
    if(!counts[n])continue;auto& node=graph.nodes[n];node.samples_begin=sample;node.sample_count=counts[n];
    for(unsigned alias=0;alias<counts[n];++alias){const auto leaf=leaf_rank[n]+alias;
      for(uint64_t k=0;k<name_sizes[leaf];++k)graph.strings[text+k]=uint8_t(names[leaf][k]);graph.samples[sample++]={text,name_sizes[leaf]};text+=name_sizes[leaf];}
    for(uint64_t site=0;site<config.sites;++site){const auto mask=config.masks[leaf_rank[n]][site];graph.mutations[mutation++]={.position=int32_t(site+1),
      .parent=int32_t(config.reference[site]),.reference=int32_t(config.reference[site]),.has_reference=true,.alleles_begin=allele,.allele_count=rs_tree_test::population(mask)};
      for(unsigned state=0;state<4;++state)if(mask&(1u<<state))graph.alleles[allele++]=int32_t(state);++edge.mutation_count;}}
  return sample==4&&mutation==mutations&&allele==alleles&&text==strings&&finalize_graph(graph,options,err);
}
} // namespace rs_share_test
