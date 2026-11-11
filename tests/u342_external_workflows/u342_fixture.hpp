#pragma once
// U342 independently authored public workflows; no producer implementation read.
#include <ogi_phylo/rs_context.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/spr.hpp>
#include "u342_fault.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace u342 {
using namespace ogi_phylo;
inline constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
inline const char* phase="startup";
inline uint64_t assertions{},cases{},faults{},positive_failure_prefixes{},work_boundaries{},budget_boundaries{};
inline uint64_t observed_allocations{},observed_copy_bytes{},observed_work{};
[[noreturn]] inline void failed(const char* text,int line) {
  fprintf(stderr,"U342:%d phase=%s %s\n",line,phase,text);abort();
}
#define CHECK(x) do{++::u342::assertions;if(!(x))::u342::failed(#x,__LINE__);}while(false)
inline void drained(const memory_budget& m){CHECK(!m.current()&&!m.scratch_current());}
struct resources {uint64_t current,allocations,copies,scratch;};
inline resources observe(const memory_budget& m){return {m.current(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current()};}
inline bool same(resources a,resources b){return a.current==b.current&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch;}
inline unsigned population(uint8_t x){unsigned n{};for(unsigned s=0;s<4;++s)n+=bool(x&(1u<<s));return n;}
enum class names {valid,duplicate_first,missing,compat_override,compat_duplicate,compat_empty,secondary_duplicate};
struct star {
  unsigned leaves{97};bool condensed{true},all_condensed{},uniform{};names naming{names::valid};
};
inline constexpr unsigned sites=6,max_leaves=128,max_names=256;
inline unsigned name_count(const star& s,unsigned leaf){return s.all_condensed|| (s.condensed&&leaf%17==0)?2:1;}
inline unsigned logical_count(const star& s){unsigned n{};for(unsigned i=0;i<s.leaves;++i)n+=name_count(s,i);return n;}
inline unsigned reference(unsigned site){return site==5?2:0;}
inline uint8_t observation(const star& s,unsigned leaf,unsigned site){
  if(s.uniform)return 2;
  if(site==5)return 15;
  const auto digit=site==4?0:site;return uint8_t(1u<<(((leaf%79)>>(2*digit))&3));
}
inline size_t name_text(char (&out)[64],unsigned physical,unsigned ordinal){
  const int n=snprintf(out,sizeof out,"u342-complete-name-%03u-%u",physical,ordinal);CHECK(n>0&&n<int(sizeof out));return size_t(n);
}
// Deliberately simple raw TREE: UA0 -> real root1 -> every physical leaf.
// All observations are literal incoming-edge allele masks. No producer output
// contributes to the expected names, payload equivalences, masks or scores.
inline bool make_star(graph& g,memory_budget& m,storage_backend backend,const star& s,error& err,bool collisions=true){
  if(s.leaves<3||s.leaves>max_leaves)return false;
  uint64_t strings=sites,alleles{},samples{};
  for(unsigned i=0;i<s.leaves;++i){for(unsigned j=0;j<name_count(s,i);++j){char text[64]{};strings+=name_text(text,i,j);++samples;}
    for(unsigned site=0;site<sites;++site)alleles+=population(observation(s,i,site));}
  load_options options{.memory=&m,.storage=backend,.force_hash_collisions=collisions};
  if(!g.initialize({.nodes=s.leaves+2,.edges=s.leaves+1,.mutations=s.leaves*sites,.alleles=alleles,.strings=strings,.samples=samples},options,err))return false;
  for(unsigned site=0;site<sites;++site)g.strings[site]=uint8_t("ACGT"[reference(site)]);g.reference_sequence={0,sites};
  g.edges[0]={.source_id=7100,.parent=0,.child=1,.weight=3};uint64_t text=sites,sample{},allele{},mutation{};
  text_ref first[max_leaves]{},second[max_leaves]{};
  for(unsigned i=0;i<s.leaves;++i){auto& n=g.nodes[i+2];n.source_id=int64_t(900001+i*19);n.samples_begin=sample;n.sample_count=name_count(s,i);
    for(unsigned j=0;j<name_count(s,i);++j){char value[64]{};const auto length=name_text(value,i,j);text_ref ref{text,length};
      for(size_t k=0;k<length;++k)g.strings[text+k]=uint8_t(value[k]);text+=length;g.samples[sample++]=ref;if(j)second[i]=ref;else first[i]=ref;}
    if(s.naming==names::compat_override||s.naming==names::compat_duplicate||s.naming==names::compat_empty){n.compat_sample_present=true;n.compat_sample=first[i];}
    auto& e=g.edges[i+1];e={.source_id=int64_t(800001+i*23),.parent=1,.child=i+2,.clade=i,.mutation_begin=mutation,.mutation_count=sites,.weight=float(i+5)};
    for(unsigned site=0;site<sites;++site){const auto mask=observation(s,i,site);g.mutations[mutation++]={.position=int32_t(site+1),.parent=int32_t(reference(site)),.reference=int32_t(reference(site)),.has_reference=true,.alleles_begin=allele,.allele_count=population(mask)};
      for(unsigned state=0;state<4;++state)if(mask&(1u<<state))g.alleles[allele++]=int32_t(state);}}
  if(s.naming==names::duplicate_first)g.samples[g.nodes[s.leaves+1].samples_begin]=first[0];
  if(s.naming==names::missing){g.nodes[s.leaves+1].sample_count=0;g.nodes[s.leaves+1].compat_sample_present=false;}
  if(s.naming==names::compat_override)for(unsigned i=1;i<s.leaves;++i)g.samples[g.nodes[i+2].samples_begin]=first[0];
  if(s.naming==names::compat_duplicate)g.nodes[s.leaves+1].compat_sample=first[0];
  if(s.naming==names::compat_empty)g.nodes[s.leaves+1].compat_sample={};
  if(s.naming==names::secondary_duplicate)for(unsigned i=1;i<s.leaves;++i)g.samples[g.nodes[i+2].samples_begin+1]=second[0];
  return text==strings&&sample==samples&&allele==alleles&&mutation==s.leaves*sites&&finalize_graph(g,options,err);
}
struct objective {uint64_t total{},ua{};};
inline objective star_objective(const star& s){
  objective out{};
  // For each physical terminal, min_b([a!=b]+k*[b outside mask]) is
  // [a outside mask], for every k>=1. This explicitly models condensed stars.
  for(unsigned site=0;site<sites;++site){uint64_t inside[4]{},minimum=none,best=none;uint8_t states{};
    for(unsigned state=0;state<4;++state){for(unsigned i=0;i<s.leaves;++i)inside[state]+=!(observation(s,i,site)&(1u<<state));
      if(inside[state]<minimum){minimum=inside[state];states=uint8_t(1u<<state);}else if(inside[state]==minimum)states|=uint8_t(1u<<state);
      const auto closed=inside[state]+uint64_t(state!=reference(site));if(closed<best)best=closed;}
    out.total+=best;out.ua+=!(states&(1u<<reference(site)));}return out;
}
inline bool bytes_equal(byte_view value,const char* expected,size_t size){return value.size==size&&!memcmp(value.data,expected,size);}
inline uint64_t logical(const rs_tree& t,unsigned physical,unsigned ordinal){char name[64]{};const auto size=name_text(name,physical,ordinal);uint64_t found=none;
  for(uint64_t i=0;i<t.leaf_count();++i)if(bytes_equal(t.name(i),name,size)){CHECK(found==none);found=i;}CHECK(found!=none);return found;}
inline unsigned expected_classes(const star& s){unsigned result{};
  for(unsigned site=0;site<sites;++site){bool repeated{};for(unsigned old=0;old<site;++old){bool equal=reference(site)==reference(old);
      for(unsigned leaf=0;leaf<s.leaves;++leaf)if(observation(s,leaf,site)!=observation(s,leaf,old))equal=false;if(equal)repeated=true;}
    if(!repeated)++result;}return result;}
inline void verify_tree(const rs_tree& t,const star& s){
  CHECK(t.usable()&&t.leaf_count()==logical_count(s)&&t.physical_leaf_count()==s.leaves&&t.site_count()==sites&&t.class_count()==expected_classes(s));
  CHECK(t.payload_count()==(s.uniform?1:(s.leaves<79?s.leaves:79)));error err{};
  for(unsigned physical=0;physical<s.leaves;++physical)for(unsigned ordinal=0;ordinal<name_count(s,physical);++ordinal){const auto id=logical(t,physical,ordinal);
    CHECK(t.payload_id(id)==t.payload_id(logical(t,physical,0)));
    for(unsigned site=0;site<sites;++site){uint8_t actual=255;CHECK(t.mask(id,site+1,actual,err)&&actual==observation(s,physical,site));}
    for(unsigned old=0;old<physical;++old){bool equal=true;for(unsigned site=0;site<sites;++site)if(observation(s,old,site)!=observation(s,physical,site))equal=false;
      CHECK((t.payload_id(id)==t.payload_id(logical(t,old,0)))==equal);}}
  uint64_t weights{};for(uint64_t i=0;i<t.class_count();++i){const auto* c=t.class_info(i);CHECK(c&&c->weight&&c->representative_site>=1&&c->representative_site<=sites);weights+=c->weight;}CHECK(weights==sites);
  for(unsigned site=0;site<sites;++site){uint64_t weight{},representative=none;for(unsigned old=0;old<sites;++old){bool equal=reference(site)==reference(old);
      for(unsigned physical=0;physical<s.leaves;++physical)if(observation(s,physical,site)!=observation(s,physical,old))equal=false;
      CHECK((t.site_class(site+1)==t.site_class(old+1))==equal);if(equal){++weight;if(representative==none)representative=old+1;}}
    const auto* cls=t.class_info(t.site_class(site+1));CHECK(cls&&cls->weight==weight&&cls->representative_site==representative&&cls->reference==reference(site));}
  rs_score_metrics score{};const auto exact=star_objective(s);CHECK(t.score({},score,err)&&score.completed&&score.score==exact.total&&score.ua_score==exact.ua);++cases;
}
inline void report(const char* family){printf("{\"schema\":\"u342-public-workflows-v1\",\"family\":\"%s\",\"assertions\":%llu,\"cases\":%llu,\"allocator_refusals\":%llu,\"positive_failure_prefixes\":%llu,\"work_boundaries\":%llu,\"budget_boundaries\":%llu,\"observed_allocations\":%llu,\"observed_copy_bytes\":%llu,\"observed_work\":%llu}\n",family,
  (unsigned long long)assertions,(unsigned long long)cases,(unsigned long long)faults,(unsigned long long)positive_failure_prefixes,(unsigned long long)work_boundaries,(unsigned long long)budget_boundaries,(unsigned long long)observed_allocations,(unsigned long long)observed_copy_bytes,(unsigned long long)observed_work);}
} // namespace u342
