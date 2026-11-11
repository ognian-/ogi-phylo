#pragma once
#include "rs_union_fixture.hpp"
namespace rs_envelope_test {
using namespace ogi_phylo;namespace uf=rs_union_test;constexpr uint64_t none=__UINT64_MAX__;
struct configuration {
  uf::configuration topology{};uint64_t sites{7};uint8_t reference[12]{};uint8_t masks[6][12]{};
  configuration(){for(unsigned site=0;site<7;++site)for(unsigned leaf=0;leaf<6;++leaf)
    masks[leaf][site]=uint8_t(site<2?((leaf==0||leaf==1)?2:1):((leaf==1||leaf==2)?2:1));}
};
inline bool fixture(graph& g,const load_options& options,error& err,const configuration& c){
  memory_budget topology_memory{uint64_t{16}<<20};graph topology{};
  if(!uf::fixture(topology,{.memory=&topology_memory},err,c.topology)||!c.sites||c.sites>12)return false;
  uint64_t alleles{},strings=c.sites+strlen(c.topology.identity);char names[6][64]{};uint64_t lengths[6]{};
  for(unsigned leaf=0;leaf<6;++leaf){const auto size=snprintf(names[leaf],sizeof names[leaf],"%c-full-original-leaf",'a'+leaf);if(size<=0||size>=int(sizeof names[leaf]))return false;
    lengths[leaf]=uint64_t(size);strings+=uint64_t(size);for(uint64_t site=0;site<c.sites;++site){if(!c.masks[leaf][site]||c.masks[leaf][site]>15)return false;alleles+=rs_tree_test::population(c.masks[leaf][site]);}}
  if(!g.initialize({.nodes=12,.edges=11,.mutations=6*c.sites,.alleles=alleles,.strings=strings,.samples=6},options,err))return false;
  for(uint64_t site=0;site<c.sites;++site)g.strings[site]=uint8_t("ACGT"[c.reference[site]]);g.reference_sequence={0,c.sites};uint64_t text=c.sites;
  g.reference_id={text,strlen(c.topology.identity)};for(size_t i=0;i<strlen(c.topology.identity);++i)g.strings[text+i]=uint8_t(c.topology.identity[i]);text+=strlen(c.topology.identity);
  for(unsigned leaf=0;leaf<6;++leaf){for(uint64_t k=0;k<lengths[leaf];++k)g.strings[text+k]=uint8_t(names[leaf][k]);g.samples[leaf]={text,lengths[leaf]};
    g.nodes[leaf+1].samples_begin=leaf;g.nodes[leaf+1].sample_count=1;text+=lengths[leaf];}
  uint64_t mutation{},allele{};
  for(uint64_t e=0;e<11;++e){auto value=topology.edges[e];value.mutation_begin=mutation;value.mutation_count=0;g.edges[e]=value;
    if(value.child<=6)for(uint64_t site=0;site<c.sites;++site){const auto mask=c.masks[value.child-1][site];g.mutations[mutation++]={.position=int32_t(site+1),.parent=int32_t(c.reference[site]),
      .reference=int32_t(c.reference[site]),.has_reference=true,.alleles_begin=allele,.allele_count=rs_tree_test::population(mask)};
      for(unsigned state=0;state<4;++state)if(mask&(1u<<state))g.alleles[allele++]=int32_t(state);++g.edges[e].mutation_count;}}
  return mutation==6*c.sites&&allele==alleles&&text==strings&&finalize_graph(g,options,err);
}
struct conditional {uint64_t inside[4]{none,none,none,none},message[4]{none,none,none,none};};
// Direct endpoint assignments: no DP, message reduction or envelope code.
inline conditional exhaustive(const char* shape,const configuration& config,uint64_t site){
  uf::parsed_tree tree{};const char* remaining=shape;tree.root=uf::parse(remaining,tree);conditional result{};if(tree.root<0||*remaining)return result;
  uint8_t states[16]{};const auto assign=[&](auto&& self,unsigned at)->void{
    if(at==tree.count){uint64_t inside{};for(unsigned id=0;id<tree.count;++id)if(tree.nodes[id].leaf<0){inside+=states[id]!=states[unsigned(tree.nodes[id].left)];inside+=states[id]!=states[unsigned(tree.nodes[id].right)];}
      auto& best=result.inside[states[unsigned(tree.root)]];if(inside<best)best=inside;return;}
    const int leaf=tree.nodes[at].leaf;const auto allowed=leaf<0?uint8_t{15}:config.masks[unsigned(leaf)][site];
    for(unsigned state=0;state<4;++state)if(allowed&(1u<<state)){states[at]=uint8_t(state);self(self,at+1);}
  };assign(assign,0);
  for(unsigned parent=0;parent<4;++parent)for(unsigned root=0;root<4;++root)if(result.inside[root]!=none){const auto value=result.inside[root]+uint64_t(root!=parent);if(value<result.message[parent])result.message[parent]=value;}
  return result;
}
inline conditional envelope(const uf::language& language,const configuration& config,uint64_t site){conditional out{};
  for(uint64_t tree=0;tree<language.count;++tree){const auto row=exhaustive(language.trees[tree],config,site);
    for(unsigned s=0;s<4;++s){if(row.inside[s]<out.inside[s])out.inside[s]=row.inside[s];if(row.message[s]<out.message[s])out.message[s]=row.message[s];}}return out;}
inline uint64_t reachable(const rs_fold& fold,rs_form_ref root,error& err){rs_form_ref seen[128]{};uint64_t count{};
  const auto visit=[&](auto&& self,rs_form_ref form)->bool{
    for(uint64_t i=0;i<count;++i)if(seen[i]==form)return true;if(count==128)return false;seen[count++]=form;rs_form_view view{};if(!fold.form_view(form,view,err))return false;
    for(uint64_t p=0;p<view.partition_count;++p){rs_partition_ref partition{};rs_partition_view part{};if(!fold.partition_at(form,p,partition,err)||!fold.partition_view(partition,part,err))return false;
      for(uint64_t s=0;s<part.slot_count;++s){rs_slot_ref slot{};rs_slot_view choices{};if(!fold.slot_at(partition,s,slot,err)||!fold.slot_view(slot,choices,err))return false;
        for(uint64_t a=0;a<choices.alternative_count;++a){rs_form_ref child{};if(!fold.alternative_at(slot,a,child,err)||!self(self,child))return false;}}}return true;
  };return visit(visit,root)?count:none;
}
} // namespace rs_envelope_test
