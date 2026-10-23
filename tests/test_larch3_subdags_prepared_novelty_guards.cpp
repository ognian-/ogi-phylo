#include "subdags_final_context_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace sf=subdags_test;namespace sd=subdag_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr larch3::object_handle sentinel{99,777,nullptr};
using report_type=larch3::resident_subdag_prepared_final_report;
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"prepared subdag novelty guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.max_nodes=128;o.max_edges=512;
  o.max_search_nodes=64;o.max_search_leaves=8;o.aggregate_bytes=512*mib;o.merge_bytes=o.output_bytes=32*mib;
  o.controller_bytes=o.merge_preparation_bytes=o.score_bytes=16*mib;return o;}
struct inputs{larch3::object_handle base{},a{},b{};uint64_t ae{},be{};};
uint64_t selection(larch3::workspace& w,larch3::object_handle h,int32_t x,int32_t y,int32_t z,error& e){const auto* g=w.graph_view(h,e);if(!g)return __UINT64_MAX__;
  for(uint64_t i=0;i<g->edges.size();++i){const auto n=g->edges[i].child;if(fitch_test::base(*g,n,1)==x&&fitch_test::base(*g,n,2)==y&&fitch_test::base(*g,n,3)==z)return i;}return __UINT64_MAX__;}
bool setup(larch3::workspace& w,const char* const* paths,inputs& h,error& e){if(!w.load("base",paths[0],h.base,e)||!w.load("a",paths[1],h.a,e)||!w.load("b",paths[2],h.b,e))return false;
  h.ae=selection(w,h.a,0,0,3,e);h.be=selection(w,h.b,0,1,0,e);return h.ae!=__UINT64_MAX__&&h.be!=__UINT64_MAX__;}
// Loaded RAW wrappers legitimately share MAIN allocation history; query paths
// must preserve graph payload and metrics, not freeze unrelated MAIN growth.
bool payload(const fitch_test::frozen& saved,const graph& g){bool okay=saved.count==fitch_test::frozen::size(g);if(okay)saved.transfer(g,nullptr,okay);
  return okay&&!memcmp(&saved.metrics,&g.metrics,sizeof g.metrics)&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof saved.genomes);}
void released(const report_type& r){CHECK(!r.common.merger.current_bytes&&!r.controller.current_bytes);
  for(const auto& job:r.preparations)CHECK(!job.memory.current_bytes);CHECK(!r.novelty.query.current_bytes);}
void no_stages(const report_type& r){const auto& b=r.subdags.common;CHECK(!b.attempted&&!b.stage_attempted&&!b.staged&&!b.attach_attempted&&!b.attached);
  for(unsigned i=1;i<4;++i)CHECK(!r.common.inputs[i].attempted&&!r.common.inputs[i].added);}
void no_queries(const report_type& r){const auto& n=r.novelty;const larch3::resident_merge_budget zero{};
  CHECK(!n.attempted&&!n.captured&&!n.complete&&!n.attempted_queries&&!n.completed_queries&&!n.unique_novel_labels&&!n.logical_novel_labels&&
    !memcmp(&n.query,&zero,sizeof zero));for(const auto& q:n.queries)CHECK(!q.attempted&&!q.complete&&!q.payload_bytes&&!q.transfer_roots&&!q.lookup_roots);}
using novelty_options=larch3::subdag_novelty_options;
void default_and_held(const char* const* paths,unsigned mode){auto o=options();const bool enabled=mode>=3,enough=mode!=3;
  const uint64_t exact=(enabled?160u:144u)*mib;o.aggregate_bytes=exact-!enough;memory_budget main{32*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));const auto* a=w.graph_view(h.a,e);const auto* b=w.graph_view(h.b,e);REQUIRE(a&&b);
    fitch_test::frozen fa{*a},fb{*b};const auto before=observe(main);const auto reserved=w.reserved_bytes(),objects=w.object_count();
    const larch3::resident_subdag_request requests[]{{h.a,h.ae},{h.b,h.be},{h.a,h.ae}};novelty_options n{enabled,mode==2?__UINT64_MAX__:enabled?16*mib:0};
    auto out=sentinel;report_type r{};const bool okay=mode==0?w.merge_subdags_final_prepared("out",h.base,requests,3,out,r,e):
      w.merge_subdags_final_prepared("out",h.base,requests,3,n,out,r,e);
    CHECK(okay==enough&&r.caller_report_bytes==sizeof r&&r.common.reserved_bytes==exact&&r.unique_preparations==2&&
      r.input_to_preparation[0]==0&&r.input_to_preparation[1]==1&&r.input_to_preparation[2]==0&&payload(fa,*a)&&payload(fb,*b));released(r);
    if(!enough){CHECK(e.code==errc::resource_limit&&equal(out,sentinel)&&!r.batch.started&&!r.common.added&&!r.common.published&&
      !r.novelty.attempted&&r.novelty.query.limit_bytes==16*mib&&same(before,observe(main))&&reserved==w.reserved_bytes()&&objects==w.object_count());no_stages(r);}
    else{REQUIRE(r.common.published==1&&r.common.added==4&&r.batch.succeeded==2&&r.subdags.common.attached==3);
      CHECK(r.batch.aggregate_reserved_bytes==r.source_current_bytes+r.controller_current_bytes+2*o.merge_preparation_bytes&&
        exact==32*mib+o.merge_bytes+o.output_bytes+o.controller_bytes+2*o.merge_preparation_bytes+(enabled?16*mib:0));
      if(enabled)CHECK(r.novelty.attempted&&r.novelty.captured&&r.novelty.complete&&r.novelty.attempted_queries==2&&r.novelty.completed_queries==2&&
        r.novelty.unique_novel_labels==4&&r.novelty.logical_novel_labels==5&&r.novelty.query.limit_bytes==16*mib&&r.novelty.query.peak_bytes&&r.novelty.query.allocations);
      else no_queries(r);
      REQUIRE(w.drop_graph(h.base,e)&&w.drop_graph(h.a,e)&&w.drop_graph(h.b,e));const auto* owned=w.graph_view(out,e);REQUIRE(owned);
      CHECK(sd::science(*owned,sf::expected(),scratch,e));larch3::resident_validation_report validation{};CHECK(w.validate_graphs(&out,1,validation,e));}
  }CHECK(!main.current()&&!scratch.current());
}
void cheap_and_aliases(const char* const* paths){auto o=options();memory_budget main{32*mib};error e{};ogi::stop_source stop{};o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));const larch3::resident_subdag_request requests[]{{h.a,h.ae},{h.b,h.be},{h.a,h.ae}};
    const auto cheap=[&](const novelty_options& n,const larch3::resident_subdag_request* input,size_t count){const auto before=observe(main);const auto reserved=w.reserved_bytes(),objects=w.object_count();
      auto out=sentinel;report_type r{};CHECK(!w.merge_subdags_final_prepared("fail",h.base,input,count,n,out,r,e)&&equal(out,sentinel)&&!r.common.published&&
        !r.common.added&&!r.batch.started&&!r.novelty.attempted&&same(before,observe(main))&&reserved==w.reserved_bytes()&&objects==w.object_count());no_stages(r);released(r);};
    cheap({true,0},requests,3);cheap({true,__UINT64_MAX__},requests,3);cheap({true,16*mib},nullptr,1);cheap({true,16*mib},requests,4);
    report_type r{};r.novelty.operation={true,16*mib};r.preparations[0].request={h.b,h.be};
    auto* name=reinterpret_cast<char*>(&r.common.merge);memcpy(name,"alias",6);auto out=sentinel;
    REQUIRE(w.merge_subdags_final_prepared(name,h.base,&r.preparations[0].request,1,r.novelty.operation,out,r,e));
    CHECK(r.novelty.operation.enabled&&r.novelty.operation.query_bytes==16*mib&&r.unique_preparations==1&&r.novelty.completed_queries==1&&
      equal(r.preparations[0].request.donor,h.b)&&r.preparations[0].request.source_edge==h.be);released(r);REQUIRE(w.drop_graph(out,e));
    unsigned char saved[sizeof r]{};memcpy(saved,&r,sizeof r);const auto before=observe(main);
    const auto* unreadable=reinterpret_cast<const larch3::resident_subdag_request*>(uintptr_t{1});
    CHECK(!w.merge_subdags_final_prepared("overlap",h.base,unreadable,1,r.novelty.operation,r.common.inputs[0].source,r,e)&&
      e.code==errc::invalid_graph&&!memcmp(saved,&r,sizeof r)&&same(before,observe(main)));
    REQUIRE(stop.request_stop());cheap({true,16*mib},requests,3);
  }CHECK(!main.current());
  memory_budget full_memory{32*mib};{larch3::workspace w{full_memory,options()};inputs h{};REQUIRE(setup(w,paths,h,e));
    while(w.object_count()<16){char name[24]{};snprintf(name,sizeof name,"held%llu",(unsigned long long)w.object_count());larch3::object_handle held{};REQUIRE(w.load(name,paths[0],held,e));}
    const auto before=observe(full_memory);const larch3::resident_subdag_request one[]{{h.a,h.ae}};auto out=sentinel;report_type r{};
    CHECK(!w.merge_subdags_final_prepared("full",h.base,one,1,{true,16*mib},out,r,e)&&equal(out,sentinel)&&!r.common.added&&!r.batch.started&&
      !r.novelty.attempted&&w.object_count()==16&&same(before,observe(full_memory)));released(r);
  }CHECK(!full_memory.current());
}
void query_failure(const char* const* paths){memory_budget main{32*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,paths,h,e));const auto* a=w.graph_view(h.a,e);const auto* b=w.graph_view(h.b,e);REQUIRE(a&&b);
    fitch_test::frozen fa{*a},fb{*b};const auto current=main.current(),reserved=w.reserved_bytes(),objects=w.object_count();
    const larch3::resident_subdag_request requests[]{{h.a,h.ae},{h.b,h.be},{h.a,h.ae}};auto out=sentinel;report_type r{};
    CHECK(!w.merge_subdags_final_prepared("fail",h.base,requests,3,{true,1},out,r,e)&&e.code==errc::resource_limit&&equal(out,sentinel)&&
      r.batch.succeeded==2&&r.novelty.attempted&&r.novelty.captured&&!r.novelty.complete&&r.novelty.attempted_queries==1&&!r.novelty.completed_queries&&
      r.novelty.queries[0].attempted&&!r.novelty.queries[0].complete&&!r.novelty.queries[1].attempted&&r.novelty.problem==errc::resource_limit&&
      r.novelty.query.limit_bytes==1&&r.common.added==1&&r.common.merge.graphs_added==1&&r.common.merge.add_calls==1&&
      !r.common.published&&!r.common.snapshot_attempted&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==objects&&payload(fa,*a)&&payload(fb,*b));
    no_stages(r);released(r);larch3::object_handle absent{};CHECK(!w.lookup("fail",absent,e));
    REQUIRE(w.merge_subdags_final_prepared("recovered",h.base,requests,3,{true,16*mib},out,r,e));CHECK(r.novelty.complete&&r.common.published==1);released(r);
  }CHECK(!main.current());
}
void native_prefixes(const char* const* paths){memory_budget main{32*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,paths,h,e));larch3::object_handle changed{},normal{},missing{};
    REQUIRE(w.load("changed",paths[3],changed,e)&&w.load("normal",paths[4],normal,e)&&w.load("missing",paths[5],missing,e));
    const auto ce=selection(w,changed,3,1,0,e),ne=selection(w,normal,3,1,0,e),me=selection(w,missing,3,1,0,e);REQUIRE(ce!=__UINT64_MAX__&&ne!=__UINT64_MAX__&&me!=__UINT64_MAX__);
    const larch3::resident_subdag_request good[]{{h.a,h.ae},{h.b,h.be},{h.a,h.ae}};larch3::object_handle prior{};report_type r{};
    REQUIRE(w.merge_subdags_final_prepared("prior",h.base,good,3,{true,16*mib},prior,r,e));const auto* owned=w.graph_view(prior,e);REQUIRE(owned);fitch_test::frozen survivor{*owned};
    for(unsigned attach=0;attach<2;++attach){const larch3::resident_subdag_request requests[]{attach?larch3::resident_subdag_request{normal,ne}:larch3::resident_subdag_request{h.b,h.be},
        attach?larch3::resident_subdag_request{missing,me}:larch3::resident_subdag_request{changed,ce},attach?larch3::resident_subdag_request{normal,ne}:larch3::resident_subdag_request{h.b,h.be}};
      const auto current=main.current(),reserved=w.reserved_bytes(),objects=w.object_count();auto out=sentinel;
      CHECK(!w.merge_subdags_final_prepared("fail",h.base,requests,3,{true,16*mib},out,r,e)&&equal(out,sentinel)&&r.batch.succeeded==2&&r.novelty.complete&&
        r.novelty.attempted_queries==2&&r.novelty.completed_queries==2&&r.novelty.queries[0].complete&&r.novelty.queries[1].complete&&
        !r.common.published&&!r.common.snapshot_attempted&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==objects);
      const auto& b=r.subdags.common;CHECK(b.attempted&&!b.complete&&b.problem!=errc::none);
      if(!attach)CHECK(b.stage_attempted==2&&b.staged==1&&!b.attach_attempted&&!b.attached&&r.common.added==1);
      else CHECK(b.stage_attempted==3&&b.staged==3&&b.attach_attempted==2&&b.attached==1&&r.common.added==2);
      CHECK(survivor.unchanged(*w.graph_view(prior,e)));released(r);
    }
    REQUIRE(w.drop_graph(h.base,e)&&w.drop_graph(h.a,e)&&w.drop_graph(h.b,e)&&w.drop_graph(changed,e)&&w.drop_graph(normal,e)&&w.drop_graph(missing,e));
    CHECK(survivor.unchanged(*w.graph_view(prior,e))&&sd::science(*w.graph_view(prior,e),sf::expected(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-prepared-novelty-guards-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}
  char names[6][512]{};const char* paths[6]{};for(unsigned i=0;i<6;++i){snprintf(names[i],sizeof names[i],"%s/input%u.pb",directory,i);paths[i]=names[i];
    const auto model=i==0?sd::base():i==1?sf::first():i==2?sf::second():sd::donor(i==3?1:i==5?8:0);memory_budget source{32*mib},writer{mib};graph g{};error e{};
    if(!fc::emit(model,g,{.memory=&source},e)||!save_native(g,paths[i],writer,e)){fprintf(stderr,"fixture: %s\n",e.message);return 1;}}
  for(unsigned mode=0;mode<5;++mode)default_and_held(paths,mode);cheap_and_aliases(paths);query_failure(paths);native_prefixes(paths);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)printf("prepared subdag novelty guards pass: disabled144/enabled160MiB, one QUERY, aliases/full16/stop, BASE-only query failure and honest native prefixes; caller=%zu\n",sizeof(report_type));
  return failures?1:0;}
