#include "extraction_only_guard_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace eg=extraction_guard_test;
namespace {
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"resident parallel extraction guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
using report_type=larch3::resident_parallel_extraction_report;
void discarded(const report_type& r){CHECK(!r.common.published&&!r.common.controller.current_bytes);
  for(const auto& row:r.common.jobs)CHECK(!row.published&&!row.output.current_bytes&&!row.handle.owner);}
void cheap(larch3::workspace& w,memory_budget& main,const char* prefix,larch3::object_handle parent,const uint64_t* nodes,size_t count){
  larch3::object_handle out[4]{};eg::reset(out);report_type r{};r.common.published=99;r.common.atlas_prepared=true;
  const auto before=eg::observe(main);const auto reserved=w.reserved_bytes(),objects=w.object_count();error e{};
  CHECK(!w.extract_clades_parallel(prefix,parent,nodes,count,out,r,e)&&eg::untouched(out)&&!r.common.atlas_prepared&&
    !r.batch.started&&!r.common.controller.allocations&&eg::same(before,eg::observe(main))&&
    w.reserved_bytes()==reserved&&w.object_count()==objects);discarded(r);
}
void aliases_and_slots(const char* path){memory_budget main{32*eg::mib},foreign_memory{32*eg::mib};error e{};
  {larch3::workspace w{main,eg::options()},foreign{foreign_memory,eg::options()};larch3::object_handle raw{},parent{};
    REQUIRE(eg::parents(w,path,raw,parent,e));const uint64_t nodes[]{9,2};
    cheap(w,main,"bad",parent,nullptr,1);cheap(w,main,"bad",parent,nodes,0);cheap(w,main,"bad",parent,nodes,5);
    cheap(w,main,"bad",parent,nodes,__SIZE_MAX__);cheap(w,main,"bad-name",parent,nodes,2);
    const larch3::object_handle invalid[]{raw,{}, {99,1,&w},{parent.slot,parent.generation,&foreign}};
    for(auto source:invalid)cheap(w,main,"bad",source,nodes,2);
    const uint64_t late_bad[][2]{{9,0},{9,16},{9,__UINT64_MAX__}};
    for(const auto& bad:late_bad)cheap(w,main,"bad",parent,bad,2);
    larch3::object_handle collision{};REQUIRE(w.sample("collision_1",raw,1979,12,collision,e));
    cheap(w,main,"collision",parent,nodes,2);REQUIRE(w.drop_graph(collision,e));
    const auto stale=parent;REQUIRE(w.drop_graph(parent,e)&&w.sample("replacement",raw,1979,12,parent,e));
    CHECK(parent.slot==stale.slot&&parent.generation>stale.generation);cheap(w,main,"stale",stale,nodes,2);
    report_type r{};r.common.source=parent;r.common.jobs[0].source_node=9;
    unsigned char before[sizeof r]{};memcpy(before,&r,sizeof r);const auto history=eg::observe(main);
    auto& overlapping=*reinterpret_cast<larch3::object_handle(*)[4]>(&r.common.jobs[0].handle);
    const auto* unreadable=reinterpret_cast<const uint64_t*>(uintptr_t{1});
    CHECK(!w.extract_clades_parallel("overlap",parent,unreadable,1,overlapping,r,e)&&e.code==errc::invalid_graph&&
      !memcmp(before,&r,sizeof r)&&eg::same(history,eg::observe(main)));
    // Prefix and node request borrow the report being reset. The source value
    // may independently alias an output-array element.
    char* borrowed=reinterpret_cast<char*>(&r.common.atlas);memcpy(borrowed,"aliased",8);
    larch3::object_handle out[4]{};eg::reset(out);
    REQUIRE(w.extract_clades_parallel(borrowed,r.common.source,&r.common.jobs[0].source_node,1,out,r,e));
    CHECK(eg::handles_equal(r.common.source,parent)&&r.common.jobs[0].source_node==9&&r.common.published==1&&
      eg::handles_equal(out[1],eg::sentinel(1)));REQUIRE(w.drop_graph(out[0],e));
    eg::reset(out);out[0]=parent;REQUIRE(w.extract_clades_parallel("source_alias",out[0],nodes,1,out,r,e));
    CHECK(eg::handles_equal(r.common.source,parent)&&!eg::handles_equal(out[0],parent));
    cheap(w,main,"fragment",out[0],nodes,1);REQUIRE(w.drop_graph(out[0],e));
    while(w.object_count()<16){char name[24]{};snprintf(name,sizeof name,"held%llu",(unsigned long long)w.object_count());
      larch3::object_handle held{};REQUIRE(w.load(name,path,held,e));}
    cheap(w,main,"full",parent,nodes,1);
  }CHECK(!main.current()&&!foreign_memory.current());
}
void held_limit(const char* path,bool enough){auto o=eg::options();constexpr uint64_t exact=80*eg::mib;o.aggregate_bytes=exact-!enough;
  memory_budget main{32*eg::mib},scratch{16*eg::mib};error e{};
  {larch3::workspace w{main,o};larch3::object_handle raw{},parent{},out[4]{};REQUIRE(eg::parents(w,path,raw,parent,e));eg::reset(out);
    const auto* source=w.graph_view(parent,e);REQUIRE(source);fitch_test::frozen frozen{*source};const auto before=eg::observe(main);
    const auto reserved=w.reserved_bytes();const uint64_t nodes[]{9,9};report_type r{};
    CHECK(w.extract_clades_parallel("held",parent,nodes,2,out,r,e)==enough&&r.common.reserved_bytes==exact&&eg::payload(frozen,*source));
    if(!enough){CHECK(eg::untouched(out)&&e.code==errc::resource_limit&&!r.common.atlas_prepared&&!r.batch.started&&
        !r.common.controller.allocations&&eg::same(before,eg::observe(main))&&w.reserved_bytes()==reserved);discarded(r);}
    else{REQUIRE(r.common.published==2&&r.batch.succeeded==2&&!r.batch.failed);
      CHECK(r.common.atlas_prepared&&r.batch.started&&r.batch.workers_used==2&&r.attempted[0]&&r.attempted[1]&&
        r.status[0]==anchored_job_status::succeeded&&r.status[1]==anchored_job_status::succeeded&&
        !r.common.controller.current_bytes&&source->memory==&main&&r.source_current_bytes>=before.current&&
        r.batch.aggregate_reserved_bytes==r.source_current_bytes+r.controller_current_bytes+2*o.output_bytes&&
        r.batch.aggregate_reserved_bytes<r.common.reserved_bytes&&exact==reserved+o.controller_bytes+2*o.output_bytes);
      const auto* a=w.graph_view(out[0],e);const auto* b=w.graph_view(out[1],e);REQUIRE(a&&b);
      CHECK(a!=b&&a->memory!=b->memory&&a->memory!=source->memory&&larch3_test::same_graph(*a,*b));
      REQUIRE(w.drop_graph(raw,e)&&w.drop_graph(parent,e));CHECK(eg::semantic(*a,scratch,e)&&eg::semantic(*b,scratch,e));
      // This separate validation reserves MAIN32+OUTPUT16+CTRL16+SCORE8=72MiB
      // after its independent sibling retires; merge/extract admission is80.
      REQUIRE(w.drop_graph(out[0],e));larch3::resident_validation_report validation{};
      REQUIRE(w.validate_graphs(out+1,1,validation,e));CHECK(validation.reserved_bytes==72*eg::mib);
    }
  }CHECK(!main.current()&&!scratch.current());
}
uint64_t leaf_limit(const char* path){memory_budget main{32*eg::mib},atlas_memory{16*eg::mib};error e{};uint64_t peaks[2]{};
  {larch3::workspace w{main,eg::options()};larch3::object_handle raw{},parent{};
    if(!eg::parents(w,path,raw,parent,e)){CHECK(false);return 0;}const auto* source=w.graph_view(parent,e);
    anchored_source atlas{};if(!source||!atlas.initialize(*source,parent.generation,eg::load(atlas_memory),e)){CHECK(false);return 0;}
    const uint64_t nodes[]{9,1};for(unsigned i=0;i<2;++i){memory_budget memory{32*eg::mib};
      {graph out{};anchor_handle anchor{};anchored_extraction_metrics extracted{};
        if(!atlas.prepare_anchor(nodes[i],anchor,e)||!atlas.extract(anchor,out,eg::load(memory),extracted,e)||
            !atlas.verify(anchor,out,eg::load(memory),e)){CHECK(false);return 0;}peaks[i]=memory.peak();}
      CHECK(!memory.current());}
  }
  // Resource threshold only, not a scientific oracle: the bounded leaf's
  // actual complete extract+verify peak is less than the whole tree needs.
  CHECK(!main.current()&&!atlas_memory.current()&&peaks[0]&&peaks[1]>peaks[0]);return peaks[1]>peaks[0]?peaks[0]:0;
}
void failures_before_publication(const char* path,unsigned mode){auto o=eg::options();ogi::stop_source stop{};o.cancellation=stop.get_token();
  if(mode==1){o.max_search_nodes=2;o.max_search_leaves=1;}if(mode==2){o.output_bytes=leaf_limit(path);REQUIRE(o.output_bytes);}
  memory_budget main{32*eg::mib};error e{};
  {larch3::workspace w{main,o};larch3::object_handle raw{},parent{},out[4]{};REQUIRE(eg::parents(w,path,raw,parent,e));eg::reset(out);
    if(mode==0)REQUIRE(stop.request_stop());const auto* source=w.graph_view(parent,e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto before=eg::observe(main);const auto reserved=w.reserved_bytes(),objects=w.object_count();
    const uint64_t nodes[]{9,1,9};report_type r{};
    CHECK(!w.extract_clades_parallel("failed",parent,nodes,3,out,r,e)&&eg::untouched(out)&&
      r.common.cancelled==(mode==0)&&main.current()==before.current&&w.reserved_bytes()==reserved&&
      w.object_count()==objects&&eg::payload(frozen,*source));discarded(r);
    if(mode==0)CHECK(!r.common.atlas_prepared&&!r.common.controller.allocations&&!r.batch.started&&eg::same(before,eg::observe(main)));
    else if(mode==1){CHECK(r.common.atlas_prepared&&r.common.jobs[0].anchor_prepared&&r.common.jobs[1].anchor_prepared&&
        !r.batch.started&&e.code==errc::resource_limit&&eg::same(before,eg::observe(main)));
      for(unsigned i=0;i<3;++i)CHECK(!r.attempted[i]&&!r.common.jobs[i].extracted&&!r.common.jobs[i].output.allocations);}
    else{CHECK(e.code==errc::resource_limit&&r.common.atlas_prepared&&r.batch.started&&r.batch.submitted==3&&
        r.batch.succeeded==2&&r.batch.failed==1&&!r.batch.cancelled&&r.batch.workers_used==3&&
        r.status[0]==anchored_job_status::succeeded&&r.status[1]==anchored_job_status::failed&&r.status[2]==anchored_job_status::succeeded&&
        r.common.jobs[0].extracted&&r.common.jobs[0].verified&&!r.common.jobs[1].verified&&
        r.common.jobs[2].extracted&&r.common.jobs[2].verified&&r.attempted[0]&&r.attempted[1]&&r.attempted[2]&&
        r.batch.aggregate_reserved_bytes==r.source_current_bytes+r.controller_current_bytes+3*o.output_bytes);
      larch3::object_handle absent{};CHECK(!w.lookup("failed_0",absent,e)&&!w.lookup("failed_2",absent,e));}
  }CHECK(!main.current());
}
} // namespace
int main(){char path[]="/tmp/ogi-parallel-extraction-guard-XXXXXX";const auto fd=mkstemp(path);
  if(fd<0||close(fd)||unlink(path)){perror("fixture path");return 1;}
  {memory_budget memory{32*eg::mib},writer{eg::mib};graph g{};error e{};
    if(!larch3_test::fixture(g,eg::load(memory),e)||!save_native(g,path,writer,e)){fprintf(stderr,"fixture: %s\n",e.message);return 1;}}
  aliases_and_slots(path);held_limit(path,false);held_limit(path,true);
  for(unsigned mode=0;mode<3;++mode)failures_before_publication(path,mode);CHECK(!unlink(path));
  if(!failures)puts("resident extraction guards pass: aliases/ABA/roles/full16, exact held admission, joined sibling quota failure/ALLNONE, bounds/stop before owners and independent survivors");
  return failures?1:0;
}
