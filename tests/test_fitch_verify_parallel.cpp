#include "fitch_fixture.hpp"
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
#include <stdlib.h>
using namespace ogi_phylo;
namespace ft=fitch_test;
namespace {
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"parallel Fitch verification science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20,sites=37;
constexpr fitch_genome_access access_modes[]{fitch_genome_access::point,fitch_genome_access::stream,fitch_genome_access::stream_events,fitch_genome_access::stream_bulk};
int32_t reference(uint64_t p){return ft::reference(uint8_t("aCgTNx"[(p-1)%6]));}
int32_t state(uint64_t n,uint64_t p,bool fixed,bool zero){const auto base=reference(p);if(zero)return base;if(n==1&&p==17)return (base+2)%4;
  if(!n&&fixed&&(p==1||p==16||p==37))return (base+2)%4;
  if((n==2||n==3)&&(p==1||p==17||p==37))return (base+1)%4;if(n==4&&(p==2||p==16||p==31))return (base+1)%4;return base;}
bool fixture(graph& g,const load_options& o,error& e,bool fixed,bool zero,bool reordered){uint64_t changes{};
  for(uint64_t n=1;n<6;++n)for(uint64_t p=1;p<=sites;++p)changes+=state(n==1?0:1,p,fixed,zero)!=state(n,p,fixed,zero);
  if(!g.initialize({.nodes=6,.edges=5,.mutations=changes,.alleles=changes,.strings=sites+32+ft::label_bytes,.samples=5,.annotations=2},o,e))return false;
  for(uint64_t i=0;i<g.strings.size();++i)g.strings[i]=uint8_t((i*37)%251);for(uint64_t p=1;p<=sites;++p)g.strings[p-1]=uint8_t("aCgTNx"[(p-1)%6]);
  g.reference_sequence={0,sites};g.reference_id={sites,7};g.newick={sites+7,3};g.samples[0]=g.samples[1]={sites+10,3};g.samples[2]=g.samples[4]={sites+13,2};g.samples[3]={sites+32,ft::label_bytes};
  g.annotations[0]={sites+13,2};g.annotations[1]={sites+32,ft::label_bytes};for(uint64_t n=0;n<6;++n){auto& out=g.nodes[ft::runtime(n,reordered)];out.source_id=n%2?-17:991;
    out.label={sites+32,ft::label_bytes};out.annotations_begin=n%2;out.annotation_count=1;if(n>=2){out.samples_begin=n-2;out.sample_count=n==5?2:1;out.compat_sample_present=true;out.compat_sample=g.samples[n-2];}}
  uint64_t at{};for(uint64_t n=1;n<6;++n){const uint64_t parent=n==1?0:1,edge=n-1;auto& out=g.edges[reordered?4-edge:edge];
    out={.source_id=edge%2?-99:711,.parent=ft::runtime(parent,reordered),.child=ft::runtime(n,reordered),.clade=edge?edge-1:0,.mutation_begin=at,.weight=edge==2?-3.5f:edge?float(edge+1):-0.0f};
    for(uint64_t p=1;p<=sites;++p){const auto before=state(parent,p,fixed,zero),after=state(n,p,fixed,zero);if(before==after)continue;
      g.mutations[at]={.position=int32_t(p),.parent=before,.reference=reference(p),.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=after;++out.mutation_count;}}
  memory_budget boundary_memory{mib};storage_pool pool{};genome_store store{};genome_handle root{};auto effective=o;
  if(fixed&&!zero){if(!pool.initialize(boundary_memory,o.storage,e)||!store.initialize(boundary_memory,pool,o.genomes,e))return false;
    const genome_entry entries[]{{1,state(0,1,true,false)},{16,state(0,16,true,false)},{37,state(0,37,true,false)}};
    if(!store.from_entries(entries,3,root,e))return false;effective.root_boundary={&store,root};}return at==changes&&finalize_graph(g,effective,e);}
struct expected{int32_t assigned[6*sites]{};uint64_t score{},ua{},nodes[6]{},edges[5]{};};
bool oracle(const graph& source,expected& out){out={};uint64_t order[6]{source.root},parent[6]{},count=1;
  for(uint64_t i=0;i<count;++i)for(uint64_t e=0;e<source.edges.size();++e)if(source.edges[e].parent==order[i]){if(count==6)return false;
    order[count++]=source.edges[e].child;parent[source.edges[e].child]=order[i];}if(count!=6)return false;
  for(uint64_t p=1;p<=sites;++p){uint64_t costs[6*4]{};uint8_t masks[6]{};
    for(uint64_t i=count;i--;){const auto n=order[i];uint64_t best=__UINT64_MAX__;for(int32_t base=0;base<4;++base){uint64_t cost{};
      if(source.nodes[n].kind==node_kind::leaf)cost=ft::base(source,n,int32_t(p))==base?0:1000000000;
      else for(uint64_t e=0;e<source.edges.size();++e)if(source.edges[e].parent==n){const auto child=source.edges[e].child;uint64_t minimum=__UINT64_MAX__;
        for(int32_t value=0;value<4;++value){const auto c=costs[child*4+uint64_t(value)]+uint64_t(base!=value);if(c<minimum)minimum=c;}cost+=minimum;}
      costs[n*4+uint64_t(base)]=cost;if(cost<best){best=cost;masks[n]=uint8_t(1u<<base);}else if(cost==best)masks[n]|=uint8_t(1u<<base);}}
    const auto fixed=ft::base(source,source.root,int32_t(p));out.score+=costs[source.root*4+uint64_t(fixed)];
    for(uint64_t i=0;i<count;++i){const auto n=order[i];int32_t chosen=fixed;if(n!=source.root){chosen=out.assigned[parent[n]*sites+p-1];if(!(masks[n]&(1u<<chosen))){chosen=0;while(!(masks[n]&(1u<<chosen)))++chosen;}}
      out.assigned[n*sites+p-1]=chosen;out.nodes[n]+=chosen!=reference(p);}
    for(uint64_t e=0;e<source.edges.size();++e){const auto& link=source.edges[e];const auto changed=out.assigned[link.parent*sites+p-1]!=out.assigned[link.child*sites+p-1];out.edges[e]+=changed;if(link.parent==source.root)out.ua+=changed;}
  }return true;
}
bool exact(const graph& source,const graph& candidate,const expected& want){if(!ft::payload(source,candidate)||source.strings.size()!=candidate.strings.size())return false;
  for(uint64_t i=0;i<source.strings.size();++i)if(source.strings[i]!=candidate.strings[i])return false;
  for(uint64_t n=0;n<6;++n){if(candidate.nodes[n].genome.count!=want.nodes[n])return false;auto cursor=candidate.genome_storage.begin(candidate.nodes[n].genome);genome_entry entry{};uint64_t count{};
    for(uint64_t p=1;p<=sites;++p){const auto value=want.assigned[n*sites+p-1];if(ft::base(candidate,n,int32_t(p))!=value)return false;if(value!=reference(p)){
        if(!candidate.genome_storage.next(cursor,entry)||entry.position!=int32_t(p)||entry.base!=value)return false;++count;}}
    if(count!=want.nodes[n]||candidate.genome_storage.next(cursor,entry))return false;}
  uint64_t total{};for(uint64_t e=0;e<5;++e){const auto& link=candidate.edges[e];if(link.mutation_count!=want.edges[e])return false;uint64_t at=link.mutation_begin;
    for(uint64_t p=1;p<=sites;++p){const auto before=want.assigned[link.parent*sites+p-1],after=want.assigned[link.child*sites+p-1];if(before==after)continue;
      const auto& m=candidate.mutations[at++];if(m.position!=int32_t(p)||m.parent!=before||!m.has_reference||m.reference!=reference(p)||m.chromosome.size||m.allele_count!=1||candidate.alleles[m.alleles_begin]!=after)return false;}
    if(at!=link.mutation_begin+want.edges[e])return false;total+=want.edges[e];}return total==want.score&&candidate.mutations.size()==total&&candidate.alleles.size()==total;
}
load_options options(memory_budget& m,storage_backend storage,genome_mode mode,const graph* source=nullptr){load_options o{.memory=&m,.storage=storage,.genomes=mode};
  if(source)o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return o;}
void science(fitch_genome_access access,unsigned lanes,storage_backend storage,genome_mode mode,bool fixed,bool zero,bool reordered){
  memory_budget output_memory{32*mib},retired_scratch{16*mib};graph candidate{};expected want{};error e{};
  {memory_budget source_memory{32*mib},controller{16*mib};graph source{};REQUIRE(fixture(source,options(source_memory,storage,mode),e,fixed,zero,reordered)&&oracle(source,want));
    CHECK(want.score==(zero?0u:fixed?12u:9u)&&want.ua==(zero?0u:fixed?3u:0u));const uint64_t counts[]{fixed&&!zero?3u:0u,0,zero?0u:3u,zero?0u:3u,zero?0u:3u,0};
    for(unsigned n=0;n<6;++n)CHECK(want.nodes[ft::runtime(n,reordered)]==counts[n]);tree_fitch owner{};REQUIRE(owner.initialize(source,options(source_memory,storage,mode,&source),e));
    const fitch_options algorithm{.tile_sites=lanes==1?4u:1u,.max_active_sites=zero?0u:6u,.max_node_site_work=zero?0u:36u,.genome_access=access,.emission=fitch_emission::transition_journal};
    fitch_metrics generated{};REQUIRE(owner.reassign(candidate,options(output_memory,storage,mode,&source),algorithm,generated,e));CHECK(exact(source,candidate,want));
    ft::frozen source_frozen{source},output_frozen{candidate};memory_budget scratch[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};fitch_verify_lane lane[4]{};
    for(unsigned i=0;i<lanes;++i)lane[i].memory=&scratch[i];sampling_executor executor{};const sampling_batch_options batch{.memory=&controller,.workers=lanes,.aggregate_owned_bytes=512*mib};
    REQUIRE(executor.initialize(lanes,batch,e));const auto source_current=source_memory.current(),candidate_current=output_memory.current(),controller_current=controller.current();sampling_fitch_verification_metrics r{};
    REQUIRE(executor.run_fitch_verification(owner,candidate,options(controller,storage,mode,&source),algorithm,lane,lanes,r,e));const auto& v=r.validation;const uint64_t active_sites=zero?0:6,tiles=zero?0:(6+algorithm.tile_sites-1)/algorithm.tile_sites;
    const auto active=tiles<lanes?tiles:lanes;CHECK(r.prepared&&r.completed&&!r.cancelled&&r.started&&r.lanes==lanes&&r.active_lanes==active&&r.submitted==active&&r.succeeded==active&&!r.failed&&!r.cancelled_lanes&&
      v.nodes==6&&v.edges==5&&v.leaves==4&&v.active_sites==active_sites&&v.score==want.score&&v.ua_score==want.ua&&v.tiles==tiles&&v.node_site_cells==6*active_sites&&v.edge_site_cells==5*active_sites&&
      r.source_current_bytes==source_current&&r.candidate_current_bytes==candidate_current&&controller.current()==controller_current&&
      (active_sites?r.controller_current_bytes>controller_current:r.controller_current_bytes==controller_current)&&
      r.aggregate_reserved_bytes==source_current+candidate_current+r.controller_current_bytes+lanes*8*mib);
    bool covered[6]{};uint64_t seen{},score{},ua{};for(unsigned i=0;i<lanes;++i){CHECK(!scratch[i].current()&&!scratch[i].scratch_current());if(!lane[i].tile_count)continue;
      CHECK(lane[i].status==fitch_job_status::succeeded&&lane[i].first_tile+lane[i].tile_count<=tiles);uint64_t positions{};
      for(uint64_t t=lane[i].first_tile;t<lane[i].first_tile+lane[i].tile_count;++t){CHECK(!covered[t]);covered[t]=true;++seen;const auto begin=t*algorithm.tile_sites;positions+=active_sites-begin<algorithm.tile_sites?active_sites-begin:algorithm.tile_sites;}
      CHECK(lane[i].validation.tiles==lane[i].tile_count&&lane[i].validation.node_site_cells==6*positions&&lane[i].validation.edge_site_cells==5*positions);score+=lane[i].validation.score;ua+=lane[i].validation.ua_score;}
    CHECK(seen==tiles&&score==want.score&&ua==want.ua&&source_frozen.unchanged(source)&&output_frozen.unchanged(candidate)&&exact(source,candidate,want));
    fitch_validation_metrics serial{};REQUIRE(owner.verify(candidate,options(retired_scratch,storage,mode,&source),algorithm,e,&serial));CHECK(serial.score==v.score&&serial.ua_score==v.ua_score&&serial.active_sites==v.active_sites&&output_frozen.unchanged(candidate));
  }
  CHECK(validate_semantics(candidate,options(retired_scratch,storage,mode,&candidate),e)&&validate_semantics_dense(candidate,options(retired_scratch,storage,mode,&candidate),e));
}
} // namespace
int main(){constexpr unsigned widths[]{1,4};for(auto access:access_modes)for(auto lanes:widths){science(access,lanes,storage_backend::chain,genome_mode::shared,false,false,false);
    science(access,lanes,storage_backend::cdra,genome_mode::copied,true,false,true);science(access,lanes,storage_backend::chain,genome_mode::shared,false,true,false);}
  if(!failures)puts("independent fixed-UA Sankoff, full per-owner coordinates/cardinalities and exact parallel verification P1P4 pass");return failures?1:0;
}
