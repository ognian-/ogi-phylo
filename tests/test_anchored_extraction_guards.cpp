#include "extraction_only_guard_fixture.hpp"
#include <stdio.h>
using namespace ogi_phylo;
namespace eg=extraction_guard_test;
namespace {
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"extraction-only native guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
anchored_extraction_job job(uint64_t id,const anchor_handle& anchor,graph& output,memory_budget& memory){
  return {.id=id,.anchor=&anchor,.output=&output,.options=eg::load(memory)};}
void preflight(){memory_budget raw_memory{32*eg::mib},source_memory{32*eg::mib},atlas_memory{16*eg::mib},controller{16*eg::mib};
  memory_budget private_memory[2]{memory_budget{16*eg::mib},memory_budget{16*eg::mib}};error e{};
  {graph raw{},source{},outputs[2]{};REQUIRE(eg::tree(raw,source,raw_memory,source_memory,e));anchored_source atlas{};
    REQUIRE(atlas.initialize(source,17,eg::load(atlas_memory),e));anchor_handle anchors[2]{},absent{};
    REQUIRE(atlas.prepare_anchor(2,anchors[0],e)&&atlas.prepare_anchor(9,anchors[1],e));
    anchored_extraction_job jobs[]{job(40,anchors[0],outputs[0],private_memory[0]),job(41,anchors[1],outputs[1],private_memory[1])};
    const auto original=jobs[1];fitch_test::frozen frozen{source};const auto source_history=eg::observe(source_memory),atlas_history=eg::observe(atlas_memory);
    const auto atlas_before=atlas.metrics();
    for(unsigned fault=0;fault<15;++fault){jobs[1]=original;
      if(fault==0)jobs[1].output=jobs[0].output;
      if(fault==1)jobs[1].options.memory=jobs[0].options.memory;
      if(fault==2)jobs[1].output=&source;
      if(fault==3)jobs[1].options.memory=&source_memory;
      if(fault==4)jobs[1].options.memory=&atlas_memory;
      if(fault==5)jobs[1].options.memory=&controller;
      if(fault==6)jobs[1].output=reinterpret_cast<graph*>(jobs);
      if(fault==7)jobs[1].anchor=reinterpret_cast<const anchor_handle*>(jobs);
      if(fault==8)jobs[1].options.memory=reinterpret_cast<memory_budget*>(jobs);
      if(fault==9)jobs[1].output=reinterpret_cast<graph*>(&atlas);
      if(fault==10)jobs[1].output=reinterpret_cast<graph*>(anchors);
      if(fault==11)jobs[1].options.root_boundary=atlas.boundary(anchors[1]);
      if(fault==12)jobs[1].status=anchored_job_status::succeeded;
      if(fault==13)jobs[1].anchor=&absent;
      if(fault==14)jobs[1].options.max_nodes=1;
      unsigned char before[sizeof jobs]{};memcpy(before,jobs,sizeof jobs);uint64_t admission=777;
      CHECK(!anchored_extraction_detail::check_jobs(jobs,2,&controller,128*eg::mib,admission,e)&&admission==777&&
        !memcmp(before,jobs,sizeof jobs)&&eg::fresh(outputs[0])&&eg::fresh(outputs[1])&&
        !private_memory[0].current()&&!private_memory[1].current()&&!controller.current()&&frozen.unchanged(source)&&
        eg::same(source_history,eg::observe(source_memory))&&eg::same(atlas_history,eg::observe(atlas_memory))&&
        !memcmp(&atlas_before,&atlas.metrics(),sizeof atlas_before));
    }
    jobs[1]=original;uint64_t admission=777;
    CHECK(!anchored_extraction_detail::check_jobs(nullptr,1,&controller,128*eg::mib,admission,e)&&admission==777);
    CHECK(!anchored_extraction_detail::check_jobs(jobs,0,&controller,128*eg::mib,admission,e)&&admission==777);
    CHECK(!anchored_extraction_detail::check_jobs(jobs,__SIZE_MAX__,&controller,128*eg::mib,admission,e)&&admission==777);
    const auto exact=source_memory.current()+atlas_memory.current()+controller.current()+32*eg::mib;
    CHECK(anchored_extraction_detail::check_jobs(jobs,2,&controller,exact,admission,e)&&admission==exact);
    CHECK(!anchored_extraction_detail::check_jobs(jobs,2,&controller,exact-1,admission,e)&&e.code==errc::resource_limit&&admission==exact);
    // A cancelled direct leaf enters native code, but acquires no output data.
    ogi::stop_source stop{};REQUIRE(stop.request_stop());auto cancelled=jobs[0];
    CHECK(!run_anchored_extraction(cancelled,stop.get_token())&&cancelled.status==anchored_job_status::cancelled&&
      cancelled.attempted&&!cancelled.extracted&&!cancelled.verified&&eg::fresh(outputs[0])&&!private_memory[0].current());
    anchored_extraction_metrics extracted{};REQUIRE(atlas.extract(anchors[1],outputs[1],eg::load(private_memory[1]),extracted,e));
    fitch_test::frozen populated{outputs[1]};unsigned char before[sizeof jobs]{};memcpy(before,jobs,sizeof jobs);
    CHECK(!anchored_extraction_detail::check_jobs(jobs,2,&controller,128*eg::mib,admission,e)&&
      !memcmp(before,jobs,sizeof jobs)&&populated.unchanged(outputs[1])&&frozen.unchanged(source));
  }CHECK(!raw_memory.current()&&!source_memory.current()&&!atlas_memory.current()&&!controller.current()&&
    !private_memory[0].current()&&!private_memory[1].current());
}
void shared_current(unsigned sharing){memory_budget raw_memory{32*eg::mib},source_memory{32*eg::mib},controller{16*eg::mib};
  memory_budget private_memory[2]{memory_budget{16*eg::mib},memory_budget{16*eg::mib}};error e{};
  {graph raw{},source{},outputs[2]{};REQUIRE(eg::tree(raw,source,raw_memory,source_memory,e));
    auto& memory=sharing==0?source_memory:controller;anchored_source atlas{};REQUIRE(atlas.initialize(source,19,eg::load(memory),e));
    anchor_handle anchor{};REQUIRE(atlas.prepare_anchor(2,anchor,e));
    anchored_extraction_job jobs[]{job(4,anchor,outputs[0],private_memory[0]),job(5,anchor,outputs[1],private_memory[1])};
    const auto exact=source_memory.current()+controller.current()+32*eg::mib;uint64_t admission{};
    CHECK(anchored_extraction_detail::check_jobs(jobs,2,&controller,exact,admission,e)&&admission==exact&&
      !anchored_extraction_detail::check_jobs(jobs,2,&controller,exact-1,admission,e)&&e.code==errc::resource_limit&&
      admission==exact&&eg::fresh(outputs[0])&&eg::fresh(outputs[1]));
  }CHECK(!raw_memory.current()&&!source_memory.current()&&!controller.current());
}
void joined(uint32_t workers,bool stopped){memory_budget raw_memory{32*eg::mib},source_memory{32*eg::mib},atlas_memory{16*eg::mib},controller{16*eg::mib},scratch{16*eg::mib};
  memory_budget private_memory[3]{memory_budget{16*eg::mib},memory_budget{stopped?16*eg::mib:1},memory_budget{16*eg::mib}};error e{};
  {graph outputs[3]{};
    {graph raw{},source{};REQUIRE(eg::tree(raw,source,raw_memory,source_memory,e));anchored_source atlas{};
      REQUIRE(atlas.initialize(source,21,eg::load(atlas_memory),e));anchor_handle anchors[2]{};
      REQUIRE(atlas.prepare_anchor(2,anchors[0],e)&&atlas.prepare_anchor(1,anchors[1],e));
      fitch_test::frozen frozen{source};const auto atlas_history=eg::observe(atlas_memory);
      anchored_extraction_job jobs[]{job(60,anchors[0],outputs[0],private_memory[0]),job(61,anchors[1],outputs[1],private_memory[1])};
      ogi::stop_source stop{};sampling_executor executor{};
      REQUIRE(executor.initialize(2,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=256*eg::mib,.cancellation=stop.get_token()},e));
      const auto control_current=controller.current();if(stopped)REQUIRE(stop.request_stop());anchored_extraction_batch_metrics batch{};
      CHECK(!executor.run_anchored_extraction(jobs,2,batch,e)&&batch.started&&
        batch.aggregate_reserved_bytes==source_memory.current()+atlas_memory.current()+control_current+
          private_memory[0].limit()+private_memory[1].limit()&&frozen.unchanged(source)&&eg::same(atlas_history,eg::observe(atlas_memory)));
      if(stopped){CHECK(!batch.succeeded&&!batch.failed&&batch.cancelled==2&&
          jobs[0].status==anchored_job_status::cancelled&&jobs[1].status==anchored_job_status::cancelled&&
          !jobs[0].attempted&&!jobs[1].attempted&&eg::fresh(outputs[0])&&eg::fresh(outputs[1])&&
          !private_memory[0].current()&&!private_memory[1].current());}
      else{CHECK(batch.submitted==2&&batch.succeeded==1&&batch.failed==1&&!batch.cancelled&&
          batch.workers_used==(workers<2?workers:2)&&jobs[0].status==anchored_job_status::succeeded&&
          jobs[0].attempted&&jobs[0].extracted&&jobs[0].verified&&outputs[0].finalized&&outputs[0].nodes.size()==8&&
          jobs[1].status==anchored_job_status::failed&&jobs[1].attempted&&!jobs[1].verified&&e.code==errc::resource_limit);
        // The successful sibling remains independent. A fresh follow-up on the
        // SAME executor also proves the failed siblings finished and joined.
        auto next=job(70,anchors[0],outputs[2],private_memory[2]);anchored_extraction_batch_metrics retry{};
        REQUIRE(executor.run_anchored_extraction(&next,1,retry,e));CHECK(retry.succeeded==1&&next.verified&&
          outputs[0].memory!=outputs[2].memory&&larch3_test::same_graph(outputs[0],outputs[2])&&frozen.unchanged(source));
      }
    }
    CHECK(!raw_memory.current()&&!source_memory.current()&&!atlas_memory.current()&&!controller.current());
    if(!stopped)CHECK(eg::semantic(outputs[0],scratch,e)&&eg::semantic(outputs[2],scratch,e));
  }CHECK(!private_memory[0].current()&&!private_memory[1].current()&&!private_memory[2].current()&&!scratch.current());
}
} // namespace
int main(){preflight();shared_current(0);shared_current(1);joined(1,false);joined(4,false);joined(4,true);
  if(!failures)puts("extraction-only native guards pass: raw-owner alias preflight, exact CURRENT dedup/admission, freshness, cancellation, joined failed siblings and independent owned successes");
  return failures?1:0;
}
