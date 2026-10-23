#include "subdags_final_context_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace sf=subdags_test;
namespace sd=subdag_test;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident prepared selected-DAG guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
using report_type=larch3::resident_subdag_prepared_final_report;
constexpr larch3::object_handle sentinel{99,777,nullptr};
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;
  o.max_nodes=128;o.max_edges=512;o.max_search_nodes=64;o.max_search_leaves=8;
  o.aggregate_bytes=512*mib;o.merge_bytes=o.output_bytes=32*mib;o.controller_bytes=o.merge_preparation_bytes=16*mib;o.score_bytes=16*mib;return o;}
struct inputs{larch3::object_handle base{},a{},b{};uint64_t ae{},be{};};
uint64_t selection(larch3::workspace& w,larch3::object_handle h,int32_t x,int32_t y,int32_t z,error& e){
  const auto* g=w.graph_view(h,e);if(!g)return __UINT64_MAX__;
  for(uint64_t i=0;i<g->edges.size();++i){const auto n=g->edges[i].child;
    if(fitch_test::base(*g,n,1)==x&&fitch_test::base(*g,n,2)==y&&fitch_test::base(*g,n,3)==z)return i;}
  return __UINT64_MAX__;
}
bool setup(larch3::workspace& w,const char* const* paths,inputs& h,error& e){
  if(!w.load("base",paths[0],h.base,e)||!w.load("a",paths[1],h.a,e)||!w.load("b",paths[2],h.b,e))return false;
  h.ae=selection(w,h.a,0,0,3,e);h.be=selection(w,h.b,0,1,0,e);return h.ae!=__UINT64_MAX__&&h.be!=__UINT64_MAX__;
}
// RAW graphs share MAIN. Freeze payload/graph metrics, not that budget's global
// allocation history, which legitimately includes resident wrapper creation.
bool payload(const fitch_test::frozen& saved,const graph& g){bool okay=saved.count==fitch_test::frozen::size(g);
  if(okay)saved.transfer(g,nullptr,okay);return okay&&!memcmp(&saved.metrics,&g.metrics,sizeof g.metrics)&&
    !memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof saved.genomes);}
void released(const report_type& r){CHECK(!r.common.merger.current_bytes&&!r.controller.current_bytes);
  for(const auto& job:r.preparations)CHECK(!job.memory.current_bytes);}
void no_selected(const report_type& r){const auto& b=r.subdags.common;
  CHECK(!b.attempted&&!b.stage_attempted&&!b.staged&&!b.attach_attempted&&!b.attached);
  for(size_t i=1;i<4;++i)CHECK(!r.common.inputs[i].attempted&&!r.common.inputs[i].added);}
void cheap(larch3::workspace& w,memory_budget& main,const char* name,larch3::object_handle base,
           const larch3::resident_subdag_request* requests,size_t count){
  auto out=sentinel;report_type r{};const auto before=observe(main);
  const auto reserved=w.reserved_bytes(),owned=w.owned_bytes(),objects=w.object_count();error e{};
  CHECK(!w.merge_subdags_final_prepared(name,base,requests,count,out,r,e)&&equal(out,sentinel)&&
    !r.common.added&&!r.common.published&&!r.batch.started&&same(before,observe(main))&&
    reserved==w.reserved_bytes()&&owned==w.owned_bytes()&&objects==w.object_count());no_selected(r);released(r);
}
void preflight_and_aliases(const char* const* paths){memory_budget main{32*mib},foreign_memory{32*mib};error e{};
  {larch3::workspace w{main,options()},foreign{foreign_memory,options()};inputs h{};REQUIRE(setup(w,paths,h,e));
    larch3::object_handle outsider{};REQUIRE(foreign.load("foreign",paths[0],outsider,e));
    const larch3::resident_subdag_request request[]{{h.a,h.ae},{h.b,h.be},{h.a,h.ae}};
    cheap(w,main,"out",h.base,request,0);cheap(w,main,"out",h.base,request,4);
    cheap(w,main,"out",h.base,request,__SIZE_MAX__);cheap(w,main,"out",h.base,nullptr,1);
    cheap(w,main,"bad-name",h.base,request,3);cheap(w,main,"base",h.base,request,3);
    const larch3::object_handle invalid[]{{},outsider,{99,1,&w}};
    for(auto bad:invalid){const larch3::resident_subdag_request one[]{{bad,h.ae}};
      cheap(w,main,"out",h.base,one,1);cheap(w,main,"out",bad,request,3);}
    larch3::object_handle stale{};REQUIRE(w.load("stale",paths[0],stale,e)&&w.drop_graph(stale,e));
    const larch3::resident_subdag_request expired[]{{stale,h.ae}};cheap(w,main,"out",h.base,expired,1);
    const uint64_t invalid_edges[]{0,__UINT64_MAX__};for(auto edge:invalid_edges){
      const larch3::resident_subdag_request one[]{{h.b,edge}};cheap(w,main,"out",h.base,one,1);}
    larch3::object_handle tree{},fragment{};larch3::resident_extraction_report extraction{};
    REQUIRE(w.sample("tree",h.base,1979,12,tree,e)&&w.extract_clade("fragment",tree,1,fragment,extraction,e));
    const larch3::resident_subdag_request anchored[]{{fragment,0}};
    cheap(w,main,"out",h.base,anchored,1);cheap(w,main,"out",fragment,request,3);
    REQUIRE(w.drop_graph(fragment,e)&&w.drop_graph(tree,e));
    report_type r{};r.preparations[0].request={h.b,h.be};unsigned char saved[sizeof r]{};memcpy(saved,&r,sizeof r);
    const auto before=observe(main);const auto* unreadable=reinterpret_cast<const larch3::resident_subdag_request*>(uintptr_t{1});
    CHECK(!w.merge_subdags_final_prepared("overlap",h.base,unreadable,1,r.common.inputs[0].source,r,e)&&
      e.code==errc::invalid_graph&&!memcmp(saved,&r,sizeof r)&&same(before,observe(main)));
    // Both name and typed request are copied before resetting their report.
    auto* name=reinterpret_cast<char*>(&r.common.merge);memcpy(name,"aliased",8);auto out=sentinel;
    REQUIRE(w.merge_subdags_final_prepared(name,h.base,&r.preparations[0].request,1,out,r,e));
    CHECK(r.unique_preparations==1&&r.preparations[0].input_index==1&&
      equal(r.preparations[0].request.donor,h.b)&&r.preparations[0].request.source_edge==h.be);
    released(r);REQUIRE(w.drop_graph(out,e));
    out=h.base;REQUIRE(w.merge_subdags_final_prepared("joined",out,request,3,out,r,e));
    CHECK(equal(r.common.inputs[0].source,h.base)&&!equal(out,h.base)&&r.unique_preparations==2&&
      r.input_to_preparation[0]==0&&r.input_to_preparation[1]==1&&r.input_to_preparation[2]==0);
    released(r);REQUIRE(w.drop_graph(out,e));
    while(w.object_count()<16){char held_name[24]{};snprintf(held_name,sizeof held_name,"held%llu",(unsigned long long)w.object_count());
      larch3::object_handle held{};REQUIRE(w.load(held_name,paths[0],held,e));}
    cheap(w,main,"full",h.base,request,3);
  }CHECK(!main.current()&&!foreign_memory.current());
}
void held_limits(const char* const* paths,bool enough){auto o=options();constexpr uint64_t exact=144*mib;
  o.aggregate_bytes=exact-!enough;memory_budget main{32*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));CHECK(w.reserved_bytes()==32*mib);
    const auto* a=w.graph_view(h.a,e);const auto* b=w.graph_view(h.b,e);REQUIRE(a&&b);
    fitch_test::frozen fa{*a},fb{*b};const auto before=observe(main);const auto reserved=w.reserved_bytes();
    const larch3::resident_subdag_request request[]{{h.a,h.ae},{h.b,h.be},{h.a,h.ae}};auto out=sentinel;report_type r{};
    CHECK(w.merge_subdags_final_prepared("out",h.base,request,3,out,r,e)==enough&&
      r.common.reserved_bytes==exact&&r.unique_preparations==2);released(r);CHECK(payload(fa,*a)&&payload(fb,*b));
    if(!enough){CHECK(e.code==errc::resource_limit&&equal(out,sentinel)&&!r.batch.started&&!r.common.added&&
      !r.common.published&&same(before,observe(main))&&w.reserved_bytes()==reserved);no_selected(r);}
    else{REQUIRE(r.common.published==1&&r.common.added==4&&r.batch.succeeded==2);
      CHECK(r.common.count==4&&r.common.workers_used==1&&r.batch.workers_requested==4&&r.batch.workers_used==2&&
        r.input_to_preparation[2]==0&&r.subdags.common.complete&&r.subdags.common.staged==3&&r.subdags.common.attached==3);
      CHECK(a->memory==&main&&b->memory==&main&&r.source_current_bytes<main.limit()&&
        r.batch.aggregate_reserved_bytes==r.source_current_bytes+r.controller_current_bytes+2*o.merge_preparation_bytes&&
        r.batch.aggregate_reserved_bytes<r.common.reserved_bytes&&
        exact==32*mib+o.merge_bytes+o.output_bytes+o.controller_bytes+2*o.merge_preparation_bytes);
      REQUIRE(w.drop_graph(h.base,e)&&w.drop_graph(h.a,e)&&w.drop_graph(h.b,e));
      const auto* owned=w.graph_view(out,e);REQUIRE(owned);CHECK(sd::science(*owned,sf::expected(),scratch,e));
      larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(&out,1,validation,e));}
  }CHECK(!main.current()&&!scratch.current());
}
void private_barrier_and_stop(const char* const* paths,unsigned fault){
  auto o=options();ogi::stop_source stop{};o.cancellation=stop.get_token();if(fault==1)o.merge_preparation_bytes=1;
  memory_budget main{32*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));
    if(fault==0)REQUIRE(stop.request_stop());
    if(fault==2){auto* g=const_cast<graph*>(w.graph_view(h.b,e));REQUIRE(g&&g->nodes.size()==12);
      // Selected ACA4 reaches a,b,c. NONselected e11 has TWO incoming edges;
      // corrupt the second Q2->e edge5, not a cached first-parent genome.
      const auto& outside=g->nodes[11];REQUIRE(outside.incoming_count==2&&
        g->incoming[outside.incoming_begin]==2&&g->incoming[outside.incoming_begin+1]==5);
      const auto& edge=g->edges[5];REQUIRE(edge.child==11&&edge.parent==2&&edge.mutation_count);
      g->alleles[g->mutations[edge.mutation_begin].alleles_begin]=2;
    }
    const auto* a=w.graph_view(h.a,e);const auto* b=w.graph_view(h.b,e);REQUIRE(a&&b);fitch_test::frozen fa{*a},fb{*b};
    const auto before=observe(main);const auto reserved=w.reserved_bytes(),objects=w.object_count();
    const larch3::resident_subdag_request request[]{{h.a,h.ae},{h.b,h.be},{h.a,h.ae}};auto out=sentinel;report_type r{};
    CHECK(!w.merge_subdags_final_prepared("out",h.base,request,3,out,r,e)&&equal(out,sentinel)&&
      !r.common.published&&!r.common.snapshot_attempted&&r.common.cancelled==(fault==0)&&
      main.current()==before.current&&reserved==w.reserved_bytes()&&objects==w.object_count()&&payload(fa,*a)&&payload(fb,*b));
    released(r);no_selected(r);
    if(fault==0)CHECK(!r.batch.started&&!r.common.added&&!r.common.workers_used&&same(before,observe(main)));
    else{CHECK(r.batch.started&&r.batch.submitted==2&&r.batch.failed==(fault==1?2u:1u)&&
        r.batch.succeeded==(fault==1?0u:1u)&&r.unique_preparations==2&&r.common.added==1&&
        r.common.inputs[0].attempted&&r.common.inputs[0].added&&r.common.merge.graphs_added==1&&r.common.merge.add_calls==1);
      // No MAIN descriptors are created on this pre-output path. Both donor
      // graphs borrow the SAME owner, so captured CURRENT is charged ONCE.
      CHECK(a->memory==&main&&b->memory==&main&&r.source_current_bytes==main.current()&&
        r.batch.aggregate_reserved_bytes==r.source_current_bytes+r.controller_current_bytes+2*o.merge_preparation_bytes);
      for(unsigned i=0;i<2;++i)CHECK(r.preparations[i].status==
        (fault==2&&i==0?merge_preparation_status::succeeded:merge_preparation_status::failed));
    }
  }CHECK(!main.current());
}
void native_prefixes(const char* const* paths){auto o=options();memory_budget main{32*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));
    larch3::object_handle changed{},normal{},missing{};REQUIRE(w.load("changed",paths[3],changed,e)&&
      w.load("normal",paths[4],normal,e)&&w.load("missing",paths[5],missing,e));
    const auto changed_edge=selection(w,changed,3,1,0,e),normal_edge=selection(w,normal,3,1,0,e),missing_edge=selection(w,missing,3,1,0,e);
    REQUIRE(changed_edge!=__UINT64_MAX__&&normal_edge!=__UINT64_MAX__&&missing_edge!=__UINT64_MAX__);
    const larch3::resident_subdag_request good[]{{h.a,h.ae},{h.b,h.be},{h.a,h.ae}};
    larch3::object_handle prior{};report_type r{};REQUIRE(w.merge_subdags_final_prepared("prior",h.base,good,3,prior,r,e));
    const auto* owned=w.graph_view(prior,e);REQUIRE(owned);fitch_test::frozen survivor{*owned};
    for(unsigned attach=0;attach<2;++attach){
      const larch3::resident_subdag_request request[]{attach?larch3::resident_subdag_request{normal,normal_edge}:
          larch3::resident_subdag_request{h.b,h.be},attach?larch3::resident_subdag_request{missing,missing_edge}:
          larch3::resident_subdag_request{changed,changed_edge},attach?larch3::resident_subdag_request{normal,normal_edge}:
          larch3::resident_subdag_request{h.b,h.be}};
      const auto* a=w.graph_view(request[0].donor,e);const auto* b=w.graph_view(request[1].donor,e);REQUIRE(a&&b);
      fitch_test::frozen fa{*a},fb{*b};const auto current=main.current(),reserved=w.reserved_bytes(),objects=w.object_count();auto out=sentinel;
      CHECK(!w.merge_subdags_final_prepared("retry",h.base,request,3,out,r,e)&&equal(out,sentinel)&&
        r.batch.succeeded==2&&!r.batch.failed&&r.unique_preparations==2&&!r.common.published&&!r.common.snapshot_attempted&&
        !r.common.output.current_bytes&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==objects);
      const auto& f=r.subdags.common;CHECK(f.attempted&&!f.complete&&f.problem==e.code&&f.problem!=errc::none);
      if(!attach){CHECK(f.stage_attempted==2&&f.staged==1&&!f.final_prefix_nodes&&!f.attach_attempted&&!f.attached&&r.common.added==1);
        CHECK(f.inputs[0].staged&&f.inputs[1].stage_attempted&&!f.inputs[1].staged&&!f.inputs[2].stage_attempted);}
      else{CHECK(f.stage_attempted==3&&f.staged==3&&f.final_prefix_nodes&&f.attach_attempted==2&&f.attached==1&&r.common.added==2);
        CHECK(f.inputs[0].attached&&f.inputs[1].attach_attempted&&!f.inputs[1].attached&&!f.inputs[2].attach_attempted);}
      CHECK(payload(fa,*a)&&payload(fb,*b)&&survivor.unchanged(*w.graph_view(prior,e)));released(r);
      larch3::object_handle absent{};CHECK(!w.lookup("retry",absent,e));
    }
    REQUIRE(w.drop_graph(h.base,e)&&w.drop_graph(h.a,e)&&w.drop_graph(h.b,e)&&w.drop_graph(changed,e)&&
      w.drop_graph(normal,e)&&w.drop_graph(missing,e));
    CHECK(survivor.unchanged(*w.graph_view(prior,e))&&sd::science(*w.graph_view(prior,e),sf::expected(),scratch,e));
    larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(&prior,1,validation,e));
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-resident-selected-prepared-guards-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}
  char names[6][512]{};const char* paths[6]{};
  for(unsigned i=0;i<6;++i){snprintf(names[i],sizeof names[i],"%s/input%u.pb",directory,i);paths[i]=names[i];
    const auto model=i==0?sd::base():i==1?sf::first():i==2?sf::second():sd::donor(i==3?1:i==5?8:0);
    memory_budget source{32*mib},writer{mib};graph g{};error e{};
    if(!fc::emit(model,g,{.memory=&source},e)||!save_native(g,paths[i],writer,e)){fprintf(stderr,"fixture: %s\n",e.message);return 1;}}
  preflight_and_aliases(paths);held_limits(paths,false);held_limits(paths,true);
  for(unsigned fault=0;fault<3;++fault)private_barrier_and_stop(paths,fault);native_prefixes(paths);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)printf("resident selected-DAG guards pass: exact144MiB U2/N3, shared-owner CURRENT, aliases/roles/full16/stop, joined preparation barrier, actual native prefixes and independent output; caller=%zu bytes\n",sizeof(report_type));
  return failures?1:0;
}
