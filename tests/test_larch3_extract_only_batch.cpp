#include "extraction_only_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;namespace ex=extraction_only_test;
namespace {
int failures{};void check(bool good,int line){if(!good){fprintf(stderr,"extraction-only science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m,storage_backend storage=storage_backend::chain,genome_mode mode=genome_mode::shared){return {.memory=&m,.storage=storage,.genomes=mode,.workers=1,.max_nodes=32,.max_edges=64};}
struct owner{memory_budget memory{16*ex::mib};graph value{};};
struct charge{uint64_t live,peak,allocations,copies,scratch,scratch_peak;};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(charge a,charge b){return a.live==b.live&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool payload(const graph& g,const fitch_test::frozen& f){bool good=f.count==fitch_test::frozen::size(g);if(good)f.transfer(g,nullptr,good);
  return good&&!memcmp(&g.metrics,&f.metrics,sizeof f.metrics)&&!memcmp(&g.genome_storage.metrics(),&f.genomes,sizeof f.genomes);}
void native(storage_backend storage,genome_mode mode,uint32_t workers,bool partial=false){
  memory_budget source_memory{32*ex::mib},atlas_memory{16*ex::mib},controller{8*ex::mib},scratch{16*ex::mib},tiny{1};owner out[4]{};
  {graph source{};anchored_source atlas{};anchor_handle anchors[4]{};error e{};
    REQUIRE(ex::emit(source,options(source_memory),e)&&atlas.initialize(source,77,options(atlas_memory,storage,mode),e));
    for(unsigned i=0;i<4;++i)REQUIRE(atlas.prepare_anchor(ex::roots[i],anchors[i],e));
    fitch_test::frozen frozen{source};const auto atlas_before=observe(atlas_memory);const unsigned count=partial?2:4;
    sampling_executor executor{};const sampling_batch_options plan{.memory=&controller,.workers=workers,.aggregate_owned_bytes=256*ex::mib};
    REQUIRE(executor.initialize(count,plan,e));const auto control_current=controller.current();anchored_extraction_job jobs[4]{};
    uint64_t limits{};for(unsigned i=0;i<count;++i){auto& memory=partial&&i==1?tiny:out[i].memory;limits+=memory.limit();
      jobs[i].id=91+i;jobs[i].anchor=&anchors[i==3?0:i];jobs[i].output=&out[i].value;jobs[i].options=options(memory,storage,mode);}
    anchored_extraction_batch_metrics batch{};CHECK(executor.run_anchored_extraction(jobs,count,batch,e)==!partial);
    CHECK(batch.started&&batch.submitted==count&&batch.succeeded==(partial?1u:4u)&&batch.failed==uint64_t(partial)&&!batch.cancelled&&
      batch.workers_used==(partial?1u:workers)&&batch.aggregate_reserved_bytes==source_memory.current()+atlas_memory.current()+control_current+limits&&
      frozen.unchanged(source)&&same(atlas_before,observe(atlas_memory)));
    CHECK(e.code==(partial?errc::resource_limit:errc::none));e={};
    for(unsigned i=0;i<count;++i){const auto& j=jobs[i];if(partial&&i==1){CHECK(j.status==anchored_job_status::failed&&j.attempted&&j.problem.code==errc::resource_limit);continue;}
      CHECK(j.id==91+i&&j.status==anchored_job_status::succeeded&&j.attempted&&j.extracted&&j.verified&&j.problem.code==errc::none&&
        j.extraction.nodes==ex::sizes[i==3?0:i]+1&&j.extraction.edges==ex::sizes[i==3?0:i]&&ex::science(out[i].value,i,false,scratch,e));
      owner serial{};anchored_extraction_metrics metrics{};REQUIRE(atlas.extract(anchors[i],serial.value,options(serial.memory,storage,mode),metrics,e)&&
        atlas.verify(anchors[i],serial.value,options(serial.memory,storage,mode),e));
      CHECK(ex::science(serial.value,i,false,scratch,e)&&larch3_test::same_graph(out[i].value,serial.value));}
    if(!partial)CHECK(&out[0].value!=&out[3].value&&out[0].value.memory!=out[3].value.memory&&&out[0].value.nodes[0]!=&out[3].value.nodes[0]);
  }CHECK(!source_memory.current()&&!atlas_memory.current()&&!controller.current());error e{};
  for(unsigned i=0;i<(partial?1u:4u);++i)CHECK(ex::science(out[i].value,i,false,scratch,e));
}
bool fragment(const larch3::workspace& w,larch3::object_handle h){larch3::workspace_snapshot inventory{};error e{};if(!w.list_objects(inventory,e))return false;
  for(uint64_t i=0;i<inventory.graph_count;++i)if(inventory.graphs[i].handle.slot==h.slot&&inventory.graphs[i].handle.generation==h.generation&&inventory.graphs[i].handle.owner==h.owner)
    return inventory.graphs[i].kind==larch3::object_kind::anchored_fragment;return false;}
void resident(const char* path,storage_backend storage,uint32_t workers){memory_budget main{64*ex::mib},scratch{16*ex::mib};error e{};
  auto o=larch3_test::options(storage,workers);o.controller_bytes=16*ex::mib;o.output_bytes=16*ex::mib;
  o.working_bytes=o.score_bytes=o.seed_bytes=o.merge_bytes=0;
  {larch3::workspace w{main,o};larch3::object_handle held[12]{},parent{};REQUIRE(w.load("raw",path,held[0],e)&&w.sample("tree",held[0],1979,12,parent,e));held[1]=parent;
    for(unsigned i=2;i<12;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto* source=w.graph_view(parent,e);REQUIRE(source&&source->memory==&main);fitch_test::frozen frozen{*source};const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
    if(workers==1){larch3::object_handle serial[4]{};larch3::resident_extraction_batch_report r{};
      REQUIRE(w.extract_clades("serial",parent,ex::sampled_roots,4,serial,r,e));for(unsigned i=0;i<4;++i){const auto* g=w.graph_view(serial[i],e);REQUIRE(g);
        CHECK(ex::science(*g,i,true,scratch,e));REQUIRE(w.drop_graph(serial[i],e));}}
    const auto current=main.current(),held_limit=w.reserved_bytes();larch3::object_handle result[4]{};larch3::resident_parallel_extraction_report r{};
    REQUIRE(w.extract_clades_parallel("parallel",parent,ex::sampled_roots,4,result,r,e));const auto& c=r.common;
    CHECK(w.object_count()==16&&c.count==4&&c.published==4&&c.atlas_prepared&&!c.cancelled&&c.atlas.nodes==8&&c.atlas.edges==7&&c.atlas.leaves==4&&
      c.atlas.index_bytes==8*4*sizeof(uint64_t)&&!c.controller.current_bytes&&c.controller.peak_bytes&&
      c.reserved_bytes==held_limit+o.controller_bytes+4*o.output_bytes&&w.reserved_bytes()==held_limit+4*o.output_bytes&&
      r.batch.started&&r.batch.submitted==4&&r.batch.succeeded==4&&!r.batch.failed&&!r.batch.cancelled&&r.batch.workers_used==workers&&
      r.runtime.workers_used==workers&&r.source_current_bytes>=current&&r.controller_current_bytes&&
      r.batch.aggregate_reserved_bytes==r.source_current_bytes+r.controller_current_bytes+4*o.output_bytes&&payload(*source,frozen)&&
      main.allocation_count()>allocations&&main.tracked_copy_bytes()>=copies);
    constexpr uint64_t parents[]{1,2,4,1},edges[]{1,3,6,1},begins[]{2,3,5,2},ends[]{7,6,6,7};
    for(unsigned i=0;i<4;++i){const auto k=i==3?0:i;const auto& j=c.jobs[i];const auto* g=w.graph_view(result[i],e);REQUIRE(g);
      CHECK(r.attempted[i]&&r.status[i]==anchored_job_status::succeeded&&j.anchor_prepared&&j.extracted&&j.verified&&j.published&&!j.cancelled&&
        j.source_node==ex::sampled_roots[i]&&j.source_parent==parents[i]&&j.source_edge==edges[i]&&j.preorder_begin==begins[i]&&j.preorder_end==ends[i]&&
        j.subtree_nodes==ex::sizes[k]&&j.boundary_entries==ex::boundaries[k]&&j.output_nodes==ex::sizes[k]+1&&j.output_edges==ex::sizes[k]&&
        j.output_mutations==ex::changes[k]&&j.output_alleles==ex::changes[k]&&j.output.limit_bytes==o.output_bytes&&j.output.current_bytes&&fragment(w,result[i])&&ex::science(*g,i,true,scratch,e));
      for(unsigned n=0;n<i;++n)CHECK(g!=w.graph_view(result[n],e)&&g->memory!=w.graph_view(result[n],e)->memory);}
    for(auto h:held)REQUIRE(w.drop_graph(h,e));for(unsigned i=0;i<4;++i)CHECK(ex::science(*w.graph_view(result[i],e),i,true,scratch,e));
    REQUIRE(w.drop_graph(result[0],e));CHECK(ex::science(*w.graph_view(result[3],e),0,true,scratch,e));w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){native(storage_backend::chain,genome_mode::shared,1);native(storage_backend::cdra,genome_mode::copied,4);native(storage_backend::chain,genome_mode::shared,1,true);
  char path[]="/tmp/ogi-extract-only-XXXXXX";const auto fd=mkstemp(path);if(fd<0)return 1;close(fd);unlink(path);
  {memory_budget memory{32*ex::mib},writer{8*ex::mib};graph g{};error e{};if(!ex::emit(g,options(memory),e)||!save_native(g,path,writer,e))return 1;}
  resident(path,storage_backend::chain,1);resident(path,storage_backend::cdra,4);CHECK(!unlink(path));
  if(!failures)puts("literal CAA-bound extraction-only native/serial/resident jobs, private success and owned P1P4 outputs pass");return failures?1:0;}
