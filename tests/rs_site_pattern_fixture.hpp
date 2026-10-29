#pragma once
#include <ogi_phylo/graph.hpp>
#include <stdio.h>
#include <string.h>

// Dense authored observations and a deliberately dense logical-column oracle.
// Expected masks/classes never use production rows, payload IDs, hashes or mask().
namespace rs_site_pattern_test {
using namespace ogi_phylo;
inline constexpr uint64_t none=__UINT64_MAX__;
inline constexpr unsigned max_nodes=12,max_sites=128,max_names=4,max_logical=max_nodes*max_names;
struct specification {
  uint64_t nodes{4},sites{1};
  uint64_t parent[max_nodes]{none,0,1,1};
  uint8_t reference[max_sites]{};
  // Zero is an absent incoming mutation and inherits the parent allowed mask.
  uint8_t overrides[max_nodes][max_sites]{};
  uint8_t names[max_nodes]{};
  uint8_t name_owner[max_nodes]{};
  bool reverse_names{};
};
inline unsigned population(uint8_t mask) noexcept {
  unsigned out{};for(unsigned state=0;state<4;++state)out+=bool(mask&(1u<<state));return out;
}
inline unsigned first(uint8_t mask) noexcept {unsigned state{};while(!(mask&(1u<<state)))++state;return state;}
inline unsigned name_count(const specification& s,uint64_t node) noexcept {return s.names[node]?s.names[node]:1;}
inline int name(const specification& s,uint64_t node,unsigned index,char (&out)[64]) noexcept {
  const auto selected=s.reverse_names?name_count(s,node)-1-index:index;
  const auto owner=s.name_owner[node]?uint64_t(s.name_owner[node]):node;
  return snprintf(out,sizeof out,"complete-pattern-leaf-%llu-%u",static_cast<unsigned long long>(owner),selected);
}
inline void dense_masks(const specification& s,uint8_t (&out)[max_nodes][max_sites]) noexcept {
  for(uint64_t site=0;site<s.sites;++site)out[0][site]=uint8_t(1u<<s.reference[site]);
  for(uint64_t node=1;node<s.nodes;++node)for(uint64_t site=0;site<s.sites;++site)
    out[node][site]=s.overrides[node][site]?s.overrides[node][site]:out[s.parent[node]][site];
}
struct dense_result {
  uint64_t classes{},logical{},physical{},payloads{},entries{};
  uint64_t mapping[max_sites]{},representatives[max_sites]{},weights[max_sites]{};
  uint64_t physical_node[max_logical]{};unsigned name_index[max_logical]{};
  uint8_t masks[max_nodes][max_sites]{};
};
inline dense_result dense_oracle(const specification& s) noexcept {
  dense_result out{};dense_masks(s,out.masks);uint64_t children[max_nodes]{};
  for(uint64_t node=1;node<s.nodes;++node)++children[s.parent[node]];
  uint64_t physical[max_nodes]{};
  for(uint64_t node=1;node<s.nodes;++node)if(!children[node]){
    physical[out.physical++]=node;
    for(unsigned n=0;n<name_count(s,node);++n){out.physical_node[out.logical]=node;out.name_index[out.logical++]=n;}
  }
  for(uint64_t at=0;at<out.physical;++at){const auto node=physical[at];bool duplicate{};
    for(uint64_t before=0;before<at;++before){bool equal=true;
      for(uint64_t site=0;site<s.sites;++site)equal=equal&&out.masks[node][site]==out.masks[physical[before]][site];
      if(equal){duplicate=true;break;}
    }
    if(!duplicate){++out.payloads;for(uint64_t site=0;site<s.sites;++site)out.entries+=out.masks[node][site]!=uint8_t(1u<<s.reference[site]);}
  }
  for(uint64_t site=0;site<s.sites;++site){uint64_t selected=none;
    for(uint64_t id=0;id<out.classes;++id){const auto previous=out.representatives[id]-1;bool equal=s.reference[site]==s.reference[previous];
      for(uint64_t leaf=0;leaf<out.logical&&equal;++leaf){const auto node=out.physical_node[leaf];equal=out.masks[node][site]==out.masks[node][previous];}
      if(equal){selected=id;break;}
    }
    if(selected==none){selected=out.classes++;out.representatives[selected]=site+1;}
    out.mapping[site]=selected;++out.weights[selected];
  }
  return out;
}
inline bool fixture(graph& g,const load_options& options,error& err,const specification& s) noexcept {
  if(s.nodes<2||s.nodes>max_nodes||!s.sites||s.sites>max_sites)return false;
  uint64_t children[max_nodes]{},mutations{},alleles{},samples{},strings=s.sites;
  constexpr char identity[]="sparse-pattern-reference";strings+=sizeof identity-1;
  char names[max_nodes][max_names][64]{};uint64_t lengths[max_nodes][max_names]{};
  for(uint64_t node=1;node<s.nodes;++node){if(s.parent[node]>=node)return false;++children[s.parent[node]];
    for(uint64_t site=0;site<s.sites;++site)if(const auto mask=s.overrides[node][site]){
      if(mask>15)return false;
      ++mutations;alleles+=population(mask);
    }
  }
  for(uint64_t node=1;node<s.nodes;++node)if(!children[node]){
    if(name_count(s,node)>max_names)return false;
    for(unsigned n=0;n<name_count(s,node);++n){const auto length=name(s,node,n,names[node][n]);
      if(length<=0||length>=int(sizeof names[node][n]))return false;
      lengths[node][n]=uint64_t(length);strings+=uint64_t(length);++samples;
    }
  }
  if(!g.initialize({.nodes=s.nodes,.edges=s.nodes-1,.mutations=mutations,.alleles=alleles,.strings=strings,.samples=samples},options,err))return false;
  for(uint64_t site=0;site<s.sites;++site){if(s.reference[site]>3)return false;g.strings[site]=uint8_t("ACGT"[s.reference[site]]);}
  g.reference_sequence={0,s.sites};g.reference_id={s.sites,sizeof identity-1};
  for(uint64_t i=0;i<sizeof identity-1;++i)g.strings[s.sites+i]=uint8_t(identity[i]);
  uint8_t masks[max_nodes][max_sites]{};dense_masks(s,masks);
  uint64_t mutation{},allele{},sample{},text=s.sites+sizeof identity-1,clades[max_nodes]{};
  for(uint64_t node=1;node<s.nodes;++node){const auto parent=s.parent[node];auto& edge=g.edges[node-1];
    edge={.source_id=int64_t(node),.parent=parent,.child=node,.clade=clades[parent]++,.mutation_begin=mutation,.weight=1};
    for(uint64_t site=0;site<s.sites;++site)if(const auto mask=s.overrides[node][site]){
      g.mutations[mutation++]={.position=int32_t(site+1),.parent=int32_t(first(masks[parent][site])),
        .reference=int32_t(s.reference[site]),.has_reference=true,.alleles_begin=allele,.allele_count=population(mask)};
      for(unsigned state=0;state<4;++state)if(mask&(1u<<state))g.alleles[allele++]=int32_t(state);
      ++edge.mutation_count;
    }
    if(!children[node]){g.nodes[node].samples_begin=sample;g.nodes[node].sample_count=name_count(s,node);
      for(unsigned n=0;n<name_count(s,node);++n){const auto length=lengths[node][n];g.samples[sample++]={text,length};
        for(uint64_t i=0;i<length;++i)g.strings[text+i]=uint8_t(names[node][n][i]);
        text+=length;
      }
    }
  }
  return mutation==mutations&&allele==alleles&&sample==samples&&text==strings&&finalize_graph(g,options,err);
}
inline specification discriminators() noexcept {
  specification s{};s.sites=8;
  const uint8_t refs[]{0,0,0,1,0,0,0,0};
  const uint8_t a[]{2,1,2,2,1,1,4,1},b[]{1,2,2,2,1,1,1,4};
  for(unsigned i=0;i<8;++i){s.reference[i]=refs[i];s.overrides[2][i]=a[i];s.overrides[3][i]=b[i];}
  return s;
}
} // namespace rs_site_pattern_test
