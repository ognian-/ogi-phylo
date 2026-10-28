#include "rf_sampling_fixture.hpp"
#include "optimizer_source_fixture.hpp"
#include "final_context_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/diverse_sampling.hpp>
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rf=rf_sampling_test;namespace os=optimizer_source_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"diverse guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
template<class T>struct saved{uint8_t bytes[sizeof(T)]{};explicit saved(const T& value){memcpy(bytes,&value,sizeof value);}bool matches(const T& value)const{return !memcmp(bytes,&value,sizeof value);}};
bool handle(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool payload(const fitch_test::frozen& f,const graph& g){bool equal=f.count==fitch_test::frozen::size(g);if(equal)f.transfer(g,nullptr,equal);return equal&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
bool fresh(const graph& g){return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.mutations.size()&&!g.alleles.size()&&!g.strings.size()&&!g.samples.size()&&!g.annotations.size();}
load_options graph_options(memory_budget& memory){return rf::options(memory);}
auto equal_worlds(){auto m=rf::two();m.state[5][0]=0;return m;}
diverse_sampling_options options(memory_budget& memory){diverse_sampling_options o{};o.memory=&memory;o.graphs=graph_options(memory);o.seed=1979;o.start=0;o.pool_size=2;o.requested_trees=2;o.keep_target=2;o.working_bytes=o.score_bytes=16*mib;o.aggregate_owned_bytes=512*mib;o.algorithm.tile_sites=2;return o;}
bool drained(const diverse_sampling_report& r){return !r.controller.current_bytes&&!r.working.current_bytes&&!r.score.current_bytes;}

void cheap_guards(){memory_budget source_memory{32*mib},controller{32*mib},output0{16*mib},output1{16*mib};error e{};
  {graph source{},out0{},out1{};REQUIRE(rf::emit(equal_worlds(),source,graph_options(source_memory),e));fitch_test::frozen fs{source};
    const auto reject=[&](diverse_sampling_options o,diverse_sampling_job* jobs,size_t capacity,errc code){diverse_sampling_report r{};r.selected=91;r.cutoff_score=23;const saved before{r};saved a{jobs[0]},b{jobs[1]};const auto c=observe(controller),x=observe(output0),y=observe(output1);CHECK(!extract_diverse_trees(source,o,jobs,capacity,r,e)&&e.code==code&&before.matches(r)&&a.matches(jobs[0])&&b.matches(jobs[1])&&same(c,observe(controller))&&same(x,observe(output0))&&same(y,observe(output1))&&fs.unchanged(source));};
    const auto base=options(controller);diverse_sampling_job jobs[2]{{&out0,graph_options(output0)},{&out1,graph_options(output1)}};jobs[0].logical_id=81;jobs[1].logical_id=82;
    auto o=base;o.requested_trees=0;reject(o,jobs,2,errc::resource_limit);o=base;o.pool_size=1;reject(o,jobs,2,errc::resource_limit);o=base;o.keep_target=1;reject(o,jobs,2,errc::resource_limit);
    o=base;o.start=__UINT64_MAX__;reject(o,jobs,2,errc::overflow);o=base;o.keep_target=0;o.requested_trees=o.pool_size=(uint64_t{1}<<63);reject(o,jobs,2,errc::overflow);reject(base,jobs,1,errc::invalid_graph);
    o=base;o.memory=&source_memory;o.graphs.memory=nullptr;reject(o,jobs,2,errc::invalid_graph);o=base;o.graphs.memory=&source_memory;reject(o,jobs,2,errc::invalid_graph);o=base;o.working_bytes=0;reject(o,jobs,2,errc::invalid_graph);o=base;o.algorithm.genome_access=fitch_genome_access(255);reject(o,jobs,2,errc::invalid_graph);o=base;o.aggregate_owned_bytes=1;reject(o,jobs,2,errc::resource_limit);
    const auto original=jobs[1];jobs[1].output=&out0;reject(base,jobs,2,errc::invalid_graph);jobs[1]=original;jobs[1].options.memory=&output0;reject(base,jobs,2,errc::invalid_graph);jobs[1]=original;jobs[1].options.memory=&controller;reject(base,jobs,2,errc::invalid_graph);jobs[1]=original;jobs[1].output=&source;reject(base,jobs,2,errc::invalid_graph);jobs[1]=original;
    CHECK(fresh(out0)&&fresh(out1));
  }CHECK(!source_memory.current()&&!controller.current()&&!output0.current()&&!output1.current());}

void admitted_guards(){memory_budget source_memory{32*mib},controller{32*mib},output0{16*mib},output1{16*mib};error e{};
  {graph source{};REQUIRE(rf::emit(equal_worlds(),source,graph_options(source_memory),e));fitch_test::frozen fs{source};
    {graph out[2]{};diverse_sampling_job jobs[2]{{&out[0],graph_options(output0)},{&out[1],graph_options(output1)}};auto o=options(controller);ogi::stop_source stop{};REQUIRE(stop.request_stop());o.cancellation=stop.get_token();diverse_sampling_report r{};CHECK(!extract_diverse_trees(source,o,jobs,2,r,e)&&e.code==errc::unsupported&&r.attempted&&r.cancelled&&!r.completed&&!r.sampled&&!r.selected&&!r.completed_outputs&&drained(r)&&fresh(out[0])&&fresh(out[1])&&fs.unchanged(source));}
    {memory_budget tiny{1};graph out[2]{};diverse_sampling_job jobs[2]{{&out[0],graph_options(output0)},{&out[1],graph_options(output1)}};auto o=options(tiny);diverse_sampling_report r{};CHECK(!extract_diverse_trees(source,o,jobs,2,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.completed&&!r.completed_outputs&&drained(r)&&!tiny.current()&&fresh(out[0])&&fresh(out[1])&&fs.unchanged(source));}
    {graph out[2]{};diverse_sampling_job jobs[2]{{&out[0],graph_options(output0)},{&out[1],graph_options(output1)}};auto o=options(controller);o.score_bytes=1;diverse_sampling_report r{};CHECK(!extract_diverse_trees(source,o,jobs,2,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.completed&&!r.completed_outputs&&drained(r)&&fresh(out[0])&&fresh(out[1])&&fs.unchanged(source));}
    // Both physical trees have record/Fitch cost0 and multiset RF4. Distinct
    // earliest draws0/1 are selected before output0 succeeds and output1 fails.
    {memory_budget tiny_output{1};{graph out[2]{};diverse_sampling_job jobs[2]{{&out[0],graph_options(output0)},{&out[1],graph_options(tiny_output)}};diverse_sampling_report r{};REQUIRE(!extract_diverse_trees(source,options(controller),jobs,2,r,e)&&e.code==errc::resource_limit);
        CHECK(r.attempted&&!r.completed&&r.sampled==2&&r.unique_topologies==2&&!r.duplicates&&r.retained==2&&r.selected==2&&r.completed_outputs==1&&r.regenerations==2&&!r.shortfall&&drained(r));CHECK(jobs[0].complete&&!jobs[1].complete&&jobs[0].logical_id==0&&jobs[1].logical_id==1&&jobs[0].total_rf==4&&jobs[1].total_rf==4&&jobs[1].minimum_rf_to_selected==4&&jobs[1].sum_rf_to_selected==4&&!jobs[0].fitch_score&&!jobs[1].fitch_score&&out[0].finalized&&output0.current()&&!out[0].mutations.size()&&out[0].nodes.size()==8&&out[0].edges.size()==7&&fs.unchanged(source));memory_budget verify{8*mib};REQUIRE(validate_semantics(out[0],graph_options(verify),e));CHECK(!verify.current());
      }CHECK(!output0.current()&&!tiny_output.current());}
    CHECK(fs.unchanged(source));
  }CHECK(!source_memory.current()&&!controller.current()&&!output0.current()&&!output1.current());}

void identity_guards(){for(unsigned variant=0;variant<3;++variant){memory_budget source_memory{32*mib},controller{32*mib},output0{16*mib},output1{16*mib};error e{};
    {graph source{},out[2]{};REQUIRE(rf::emit(equal_worlds(),source,graph_options(source_memory),e));if(variant==0)source.nodes[7].compat_sample={};if(variant==1)source.nodes[7].compat_sample=source.nodes[8].compat_sample;if(variant==2){source.nodes[7].compat_sample_present=false;source.nodes[7].sample_count=0;}fitch_test::frozen fs{source};diverse_sampling_job jobs[2]{{&out[0],graph_options(output0)},{&out[1],graph_options(output1)}};diverse_sampling_report r{};CHECK(!extract_diverse_trees(source,options(controller),jobs,2,r,e)&&e.code==errc::unsupported&&r.attempted&&!r.completed&&!r.sampled&&!r.completed_outputs&&drained(r)&&fresh(out[0])&&fresh(out[1])&&fs.unchanged(source));}CHECK(!source_memory.current()&&!controller.current()&&!output0.current()&&!output1.current());}}

void unary_multiset(){// Different multiplicities [a] and [a,a] have RF1.
  memory_budget source_memory{32*mib},controller{32*mib},output0{16*mib},output1{16*mib};error e{};
  {final_context_test::model literal{};literal.nodes=7;literal.name[6]='a';final_context_test::add(literal,0,1,0,1);final_context_test::add(literal,0,2,0,2);final_context_test::add(literal,1,3,0,3);final_context_test::add(literal,3,6,0,4);final_context_test::add(literal,2,4,0,5);final_context_test::add(literal,4,5,0,6);final_context_test::add(literal,5,6,0,7);
    graph source{},out[2]{};REQUIRE(final_context_test::emit(literal,source,graph_options(source_memory),e));fitch_test::frozen fs{source};diverse_sampling_job jobs[2]{{&out[0],graph_options(output0)},{&out[1],graph_options(output1)}};diverse_sampling_report r{};REQUIRE(extract_diverse_trees(source,options(controller),jobs,2,r,e));CHECK(r.completed&&r.sampled==2&&r.unique_topologies==2&&!r.duplicates&&r.clade_records==3&&r.selected==2&&r.completed_outputs==2&&!r.shortfall&&drained(r));CHECK(jobs[0].logical_id==0&&jobs[1].logical_id==1&&jobs[0].total_rf==1&&jobs[1].total_rf==1&&jobs[1].minimum_rf_to_selected==1&&jobs[1].sum_rf_to_selected==1&&out[0].nodes.size()==5&&out[0].edges.size()==4&&out[1].nodes.size()==4&&out[1].edges.size()==3&&out[0].mutations.size()==0&&out[1].mutations.size()==0&&fs.unchanged(source));
  }CHECK(!source_memory.current()&&!controller.current()&&!output0.current()&&!output1.current());}

larch3::workspace_options resident_options(uint64_t output){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=1;o.aggregate_bytes=512*mib;o.controller_bytes=32*mib;o.working_bytes=o.score_bytes=16*mib;o.output_bytes=output;o.max_nodes=512;o.max_edges=2048;return o;}
template<class Call>void rejected(larch3::workspace& w,memory_budget& main,larch3::object_handle base,Call call,errc code,bool cheap){error e{};larch3::workspace_snapshot before{},after{};REQUIRE(w.list_objects(before,e));const auto* source=w.graph_view(base,e);REQUIRE(source);fitch_test::frozen fs{*source};const auto memory=observe(main);CHECK(!call(e)&&e.code==code);CHECK(w.list_objects(after,e)&&before.graph_count==after.graph_count&&before.load_count==after.load_count&&before.reserved_bytes==after.reserved_bytes&&before.private_owned_bytes==after.private_owned_bytes&&main.current()==memory.current&&w.graph_view(base,e)==source&&payload(fs,*source));if(cheap)CHECK(same(memory,observe(main)));}
void resident_guards(const char* path,uint64_t output){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,resident_options(output)},foreign{main,resident_options(output)};larch3::object_handle base{},collision{};REQUIRE(w.load("base",path,base,e)&&w.load("collision_0",path,collision,e));
    const auto sample=[&](const char* prefix,larch3::object_handle source,uint64_t start,uint64_t pool,size_t count,uint64_t keep,errc code,bool cheap){rejected(w,main,base,[&](error& err){larch3::object_handle outputs[4]{base,base,base,base};larch3::resident_diverse_sample_report r{};const auto okay=w.sample_diverse_trees(prefix,source,1979,start,pool,count,keep,outputs,r,err);CHECK(!r.published&&!r.completed&&drained(r.extraction));for(unsigned i=0;i<4;++i)CHECK(handle(outputs[i],base)&&!r.jobs[i].output.current_bytes);return okay;},code,cheap);};
    sample("bad",base,0,2,0,0,errc::resource_limit,true);sample("bad",base,0,5,5,0,errc::resource_limit,true);sample("bad",base,0,1,2,0,errc::resource_limit,true);sample("bad",base,0,2,2,1,errc::resource_limit,true);sample("bad",base,__UINT64_MAX__,2,2,0,errc::overflow,true);sample("collision",base,0,2,2,0,errc::invalid_graph,true);
    auto stale=base;++stale.generation;auto other=base;other.owner=&foreign;sample("bad",stale,0,2,2,0,errc::invalid_graph,true);sample("bad",other,0,2,2,0,errc::invalid_graph,true);if(output==1)sample("quota",base,0,2,2,0,errc::resource_limit,false);
    else{for(unsigned i=0;i<14;++i){char name[32]{};snprintf(name,sizeof name,"held_%u",i);larch3::object_handle held{};REQUIRE(w.load(name,path,held,e));}CHECK(w.object_count()==16);sample("no_slots",base,0,2,2,0,errc::resource_limit,true);}
  }CHECK(!main.current()&&!main.scratch_current());}
}
int main(){char directory[]="/tmp/ogi-diverse-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);{memory_budget memory{32*mib},writer{mib};graph source{};error e{};if(!rf::emit(equal_worlds(),source,graph_options(memory),e)||!save_native(source,path,writer,e))return 1;}
  cheap_guards();admitted_guards();identity_guards();unary_multiset();resident_guards(path,16*mib);resident_guards(path,1);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("diverse options/span/owners, true private output failure prefix and atomic resident publication guards preserve SOURCE and drain");return failures?1:0;}
