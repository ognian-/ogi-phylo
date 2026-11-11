#pragma once
#include "rs_tree_fixture.hpp"
#include <ogi_phylo/rs_fold.hpp>

// Test-only structural reads and direct state enumeration, independent of the
// production normalization and scoring algorithms.
namespace rs_fold_test {
using namespace ogi_phylo;
constexpr uint64_t none=__UINT64_MAX__;
struct objective {uint64_t total{},ua{};};
inline uint64_t members(const rs_fold& fold,uint64_t node){
  auto cursor=fold.begin_clade(node);uint64_t leaf{},bits{};
  while(fold.next_clade(cursor,leaf)){if(leaf>=63)return none;bits|=uint64_t{1}<<leaf;}return bits;
}
inline bool text_equal(byte_view a,byte_view b){return a.size==b.size&&(!a.size||!memcmp(a.data,b.data,a.size));}
inline int lexical(byte_view a,byte_view b){const auto n=a.size<b.size?a.size:b.size;const auto prefix=memcmp(a.data,b.data,n);
  return prefix?prefix:(a.size<b.size?-1:a.size>b.size?1:0);}
inline uint8_t reference(const rs_fold& fold,uint64_t site){const auto& observations=fold.observations();
  const auto* column=observations.class_info(observations.site_class(site));return column?column->reference:255;}
inline objective exhaustive(const rs_fold& fold){
  const auto n=fold.node_count();if(!n||n>10)return {none,none};uint64_t parents[16]{};bool child[16]{};
  for(uint64_t id=0;id<n;++id){const auto* node=fold.node(id);if(!node)return {none,none};
    if(node->logical_leaf!=none)continue;if(node->partition_count!=1)return {none,none};const auto* part=fold.partition(node->partitions_begin);if(!part)return {none,none};
    for(uint64_t k=0;k<part->slot_count;++k){const auto* slot=fold.slot(part->slots_begin+k);if(!slot||slot->alternative_count!=1)return {none,none};
      const auto alternative=fold.alternative(slot->alternatives_begin);if(alternative>=n||child[alternative])return {none,none};parents[alternative]=id;child[alternative]=true;}}
  objective out{};error err{};
  for(uint64_t site=1;site<=fold.observations().site_count();++site){uint64_t best=none,inside_best=none;uint8_t root_states{};
    const uint64_t assignments=uint64_t{1}<<(2*n);
    for(uint64_t code=0;code<assignments;++code){uint8_t states[16]{};bool allowed=true;
      for(uint64_t id=0;id<n;++id){states[id]=uint8_t((code>>(2*id))&3);const auto* node=fold.node(id);
        if(node->logical_leaf!=none){uint8_t mask{};if(!fold.mask(node->logical_leaf,site,mask,err)||!(mask&(1u<<states[id]))){allowed=false;break;}}}
      if(!allowed)continue;uint64_t inside{};for(uint64_t id=0;id<n;++id)if(child[id])inside+=states[id]!=states[parents[id]];
      const auto cost=inside+uint64_t(states[fold.root()]!=reference(fold,site));if(cost<best)best=cost;
      if(inside<inside_best){inside_best=inside;root_states=uint8_t(1u<<states[fold.root()]);}
      else if(inside==inside_best)root_states|=uint8_t(1u<<states[fold.root()]);}
    out.total+=best;out.ua+=!(root_states&(1u<<reference(fold,site)));}
  return out;
}
inline bool same_structure(const rs_fold& a,uint64_t an,const rs_fold& b,uint64_t bn){
  const auto* x=a.node(an);const auto* y=b.node(bn);if(!x||!y||members(a,an)!=members(b,bn)||x->logical_leaf!=y->logical_leaf||x->partition_count!=y->partition_count)return false;
  for(uint64_t p=0;p<x->partition_count;++p){const auto* xp=a.partition(x->partitions_begin+p);const auto* yp=b.partition(y->partitions_begin+p);
    if(!xp||!yp||xp->slot_count!=yp->slot_count)return false;
    for(uint64_t k=0;k<xp->slot_count;++k){const auto* xs=a.slot(xp->slots_begin+k);const auto* ys=b.slot(yp->slots_begin+k);
      if(!xs||!ys||xs->alternative_count!=ys->alternative_count)return false;
      for(uint64_t alt=0;alt<xs->alternative_count;++alt)if(!same_structure(a,a.alternative(xs->alternatives_begin+alt),b,b.alternative(ys->alternatives_begin+alt)))return false;}}
  return true;
}
inline bool same(const rs_fold& a,const rs_fold& b){
  if(a.metrics().logical_leaves!=b.metrics().logical_leaves||a.node_count()!=b.node_count()||a.partition_count()!=b.partition_count()||
     a.slot_count()!=b.slot_count()||a.alternative_count()!=b.alternative_count()||a.observations().site_count()!=b.observations().site_count())return false;
  error err{};for(uint64_t leaf=0;leaf<a.metrics().logical_leaves;++leaf){if(!text_equal(a.name(leaf),b.name(leaf)))return false;
    for(uint64_t site=1;site<=a.observations().site_count();++site){uint8_t am{},bm{};if(!a.mask(leaf,site,am,err)||!b.mask(leaf,site,bm,err)||am!=bm)return false;}}
  for(uint64_t site=1;site<=a.observations().site_count();++site)if(reference(a,site)!=reference(b,site))return false;
  return same_structure(a,a.root(),b,b.root());
}
inline bool copied_variant(const graph& source,graph& out,const load_options& options,error& err,const uint64_t* remap,bool reverse_edges,unsigned prefix=0){
  const auto n=source.nodes.size(),e=source.edges.size();
  if(!out.initialize({.nodes=n+prefix,.edges=e+prefix,.mutations=source.mutations.size(),.alleles=source.alleles.size(),
    .strings=source.strings.size(),.samples=source.samples.size(),.annotations=source.annotations.size()},options,err))return false;
  out.reference_sequence=source.reference_sequence;out.reference_id=source.reference_id;
  for(uint64_t i=0;i<source.strings.size();++i)out.strings[i]=source.strings[i];
  for(uint64_t i=0;i<source.samples.size();++i)out.samples[i]=source.samples[i];
  for(uint64_t i=0;i<source.annotations.size();++i)out.annotations[i]=source.annotations[i];
  for(uint64_t i=0;i<source.mutations.size();++i)out.mutations[i]=source.mutations[i];
  for(uint64_t i=0;i<source.alleles.size();++i)out.alleles[i]=source.alleles[i];
  for(uint64_t i=0;i<n;++i){auto node=source.nodes[i];node.outgoing_begin=node.outgoing_count=node.incoming_begin=node.incoming_count=0;node.genome={};out.nodes[remap?remap[i]:i]=node;}
  const auto ua=remap?remap[source.root]:source.root;
  for(uint64_t i=0;i<e;++i){auto edge=source.edges[i];edge.parent=remap?remap[edge.parent]:edge.parent;edge.child=remap?remap[edge.child]:edge.child;
    if(prefix&&source.edges[i].parent==source.root)edge.parent=n+prefix-1;out.edges[reverse_edges?e-1-i:i]=edge;}
  for(unsigned i=0;i<prefix;++i)out.edges[e+i]={.parent=i?n+i-1:ua,.child=n+i};
  return finalize_graph(out,options,err);
}
// Rebuild the normalized display as a raw in-memory tree, preserving ALL
// observations. This TEST adapter is not native serialization or RS export.
inline bool normalized_graph(const rs_fold& fold,graph& out,const load_options& options,error& err){
  const auto n=fold.node_count(),leaves=fold.metrics().logical_leaves,sites=fold.observations().site_count();uint64_t alleles{},name_bytes{};
  for(uint64_t leaf=0;leaf<leaves;++leaf){name_bytes+=fold.name(leaf).size;for(uint64_t site=1;site<=sites;++site){uint8_t mask{};if(!fold.mask(leaf,site,mask,err))return false;alleles+=rs_tree_test::population(mask);}}
  if(!out.initialize({.nodes=n+1,.edges=n,.mutations=leaves*sites,.alleles=alleles,.strings=sites+name_bytes,.samples=leaves},options,err))return false;
  for(uint64_t site=1;site<=sites;++site)out.strings[site-1]=uint8_t("ACGT"[reference(fold,site)]);out.reference_sequence={0,sites};uint64_t text=sites;
  for(uint64_t id=0;id<n;++id){const auto* node=fold.node(id);if(node->logical_leaf==none)continue;const auto leaf=node->logical_leaf;const auto name=fold.name(leaf);
    for(size_t k=0;k<name.size;++k)out.strings[text+k]=name.data[k];out.samples[leaf]={text,name.size};out.nodes[id+1].samples_begin=leaf;out.nodes[id+1].sample_count=1;text+=name.size;}
  uint64_t edge_at{},mutation_at{},allele_at{};
  const auto edge=[&](uint64_t parent,uint64_t child,uint64_t slot) noexcept {
    auto& value=out.edges[edge_at++];value={.parent=parent,.child=child+1,.clade=slot,.mutation_begin=mutation_at};const auto* node=fold.node(child);
    if(node->logical_leaf!=none)for(uint64_t site=1;site<=sites;++site){uint8_t mask{};if(!fold.mask(node->logical_leaf,site,mask,err))return false;
      out.mutations[mutation_at++]={.position=int32_t(site),.parent=int32_t(reference(fold,site)),.reference=int32_t(reference(fold,site)),.has_reference=true,
        .alleles_begin=allele_at,.allele_count=rs_tree_test::population(mask)};
      for(unsigned state=0;state<4;++state)if(mask&(1u<<state))out.alleles[allele_at++]=int32_t(state);++value.mutation_count;}return true;
  };
  if(!edge(0,fold.root(),0))return false;
  for(uint64_t id=0;id<n;++id){const auto* node=fold.node(id);if(node->logical_leaf!=none)continue;const auto* part=fold.partition(node->partitions_begin);
    for(uint64_t k=0;k<part->slot_count;++k){const auto* slot=fold.slot(part->slots_begin+k);if(!edge(id+1,fold.alternative(slot->alternatives_begin),k))return false;}}
  return edge_at==n&&mutation_at==leaves*sites&&allele_at==alleles&&finalize_graph(out,options,err);
}
} // namespace rs_fold_test
