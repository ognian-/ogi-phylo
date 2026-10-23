#include "prepared_final_fragment_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace pf=prepared_final_test;
namespace fc=final_context_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"prepared final guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
using report_type=larch3::resident_fragment_prepared_final_report;
constexpr larch3::object_handle sentinel{99,777,nullptr};
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(storage_backend storage=storage_backend::chain){
  larch3::workspace_options o{};o.storage=storage;o.workers=4;o.max_nodes=128;o.max_edges=512;
  o.aggregate_bytes=512*pf::mib;o.merge_bytes=o.output_bytes=32*pf::mib;
  o.controller_bytes=o.merge_preparation_bytes=16*pf::mib;return o;
}
struct inputs{larch3::object_handle base{},needed{},provider{};};
bool fragment(larch3::workspace& w,const char* path,const char* name,uint8_t x,uint8_t y,uint8_t z,
              larch3::object_handle& out,error& e){
  char source[32]{},tree[32]{};snprintf(source,sizeof source,"%s_source",name);snprintf(tree,sizeof tree,"%s_tree",name);
  larch3::object_handle donor{},sample{};
  if(!w.load(source,path,donor,e)||!w.sample(tree,donor,1979,12,sample,e))return false;
  const auto* g=w.graph_view(sample,e);if(!g)return false;uint64_t root=pf::none;
  for(uint64_t n=1;n<g->nodes.size();++n)if(g->nodes[n].kind==node_kind::inner&&
      fitch_test::base(*g,n,1)==x&&fitch_test::base(*g,n,2)==y&&fitch_test::base(*g,n,3)==z){root=n;break;}
  larch3::resident_extraction_report r{};
  return root!=pf::none&&w.extract_clade(name,sample,root,out,r,e)&&w.drop_graph(sample,e)&&w.drop_graph(donor,e);
}
bool setup(larch3::workspace& w,const char* const* paths,inputs& h,error& e){
  return w.load("base",paths[0],h.base,e)&&fragment(w,paths[1],"needed",0,0,3,h.needed,e)&&
    fragment(w,paths[2],"provider",3,1,0,h.provider,e);
}
void released(const report_type& r){
  CHECK(!r.common.merger.current_bytes&&!r.controller.current_bytes);
  for(const auto& job:r.preparations)CHECK(!job.memory.current_bytes);
}
void no_fragments(const report_type& r){
  CHECK(!r.fragments.common.attempted&&!r.fragments.common.stage_attempted&&!r.fragments.common.staged&&
    !r.fragments.common.attach_attempted&&!r.fragments.common.attached);
  for(size_t i=1;i<4;++i)CHECK(!r.common.inputs[i].attempted&&!r.common.inputs[i].added);
}
void cheap(larch3::workspace& w,memory_budget& main,const char* name,larch3::object_handle base,
           const larch3::object_handle* request,size_t count){
  auto out=sentinel;report_type r{};r.common.added=99;r.unique_sources=99;r.fragments.common.complete=true;
  const auto before=observe(main);const auto reserved=w.reserved_bytes(),owned=w.owned_bytes(),objects=w.object_count();error e{};
  CHECK(!w.merge_fragments_final_prepared(name,base,request,count,out,r,e)&&equal(out,sentinel)&&
    !r.common.added&&!r.common.published&&!r.batch.started&&!r.fragments.common.complete&&same(before,observe(main))&&
    reserved==w.reserved_bytes()&&owned==w.owned_bytes()&&objects==w.object_count());
  no_fragments(r);released(r);
}
void admission_and_aliases(const char* const* paths){
  memory_budget main{32*pf::mib},foreign_memory{32*pf::mib};error e{};
  {larch3::workspace w{main,options()},foreign{foreign_memory,options()};inputs h{};REQUIRE(setup(w,paths,h,e));
    larch3::object_handle outsider{};REQUIRE(foreign.load("foreign",paths[0],outsider,e));
    const larch3::object_handle request[]{h.needed,h.provider,h.needed};
    cheap(w,main,"out",h.base,request,0);cheap(w,main,"out",h.base,request,4);
    cheap(w,main,"out",h.base,nullptr,1);cheap(w,main,"bad-name",h.base,request,3);
    cheap(w,main,"base",h.base,request,3);cheap(w,main,"out",h.needed,request,3);
    const larch3::object_handle invalid[]{{},outsider,{99,1,&w},h.base};
    for(auto bad:invalid){const larch3::object_handle one[]{bad};cheap(w,main,"out",h.base,one,1);}
    larch3::object_handle stale{};REQUIRE(w.load("stale",paths[0],stale,e)&&w.drop_graph(stale,e));
    const larch3::object_handle expired[]{stale};cheap(w,main,"out",h.base,expired,1);
    report_type r{};r.preparations[0].source=h.provider;auto out=sentinel;
    unsigned char saved[sizeof r]{};memcpy(saved,&r,sizeof r);const auto history=observe(main);
    const auto* unreadable=reinterpret_cast<const larch3::object_handle*>(uintptr_t{1});
    CHECK(!w.merge_fragments_final_prepared("overlap",h.base,unreadable,1,r.common.inputs[0].source,r,e)&&
      e.code==errc::invalid_graph&&!memcmp(saved,&r,sizeof r)&&same(history,observe(main)));
    // Both name and one source live inside the report that the call resets.
    auto* aliased_name=reinterpret_cast<char*>(&r.common.merge);memcpy(aliased_name,"aliased",8);
    REQUIRE(w.merge_fragments_final_prepared(aliased_name,h.base,&r.preparations[0].source,1,out,r,e));
    CHECK(equal(r.common.inputs[1].source,h.provider)&&r.unique_sources==1&&r.preparations[0].input_index==1);
    released(r);REQUIRE(w.drop_graph(out,e));
    // BASE/result alias uses the pre-call BASE value, never the published result.
    out=h.base;REQUIRE(w.merge_fragments_final_prepared("joined",out,request,3,out,r,e));
    CHECK(equal(r.common.inputs[0].source,h.base)&&!equal(out,h.base)&&r.unique_sources==2&&
      r.input_to_preparation[0]==0&&r.input_to_preparation[1]==1&&r.input_to_preparation[2]==0);
    released(r);REQUIRE(w.drop_graph(out,e));
    while(w.object_count()<16){char name[24]{};snprintf(name,sizeof name,"held%llu",(unsigned long long)w.object_count());
      larch3::object_handle held{};REQUIRE(w.load(name,paths[0],held,e));}
    cheap(w,main,"full",h.base,request,3);
  }CHECK(!main.current()&&!foreign_memory.current());
}
void held_limits(const char* const* paths,bool enough){
  auto o=options();constexpr uint64_t inventory=96*pf::mib,exact=208*pf::mib;
  o.aggregate_bytes=exact-!enough;memory_budget main{32*pf::mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));CHECK(w.reserved_bytes()==inventory);
    const larch3::object_handle request[]{h.needed,h.provider,h.needed};auto out=sentinel;report_type r{};
    const auto before=observe(main);const auto reserved=w.reserved_bytes();
    CHECK(w.merge_fragments_final_prepared("out",h.base,request,3,out,r,e)==enough&&r.common.reserved_bytes==exact);
    released(r);
    if(!enough){CHECK(equal(out,sentinel)&&e.code==errc::resource_limit&&!r.batch.started&&!r.common.added&&
      !r.common.published&&same(before,observe(main))&&w.reserved_bytes()==reserved);no_fragments(r);}
    else{
      REQUIRE(r.common.published==1&&r.common.added==4&&r.unique_sources==2&&r.batch.succeeded==2);
      CHECK(r.batch.workers_requested==4&&r.batch.workers_used==2&&r.preparations[0].input_index==1&&
        r.preparations[1].input_index==2&&r.input_to_preparation[2]==0&&r.fragments.common.staged==3&&r.fragments.common.attached==3);
      const auto* a=w.graph_view(h.needed,e);const auto* b=w.graph_view(h.provider,e);REQUIRE(a&&b);
      CHECK(r.source_current_bytes==a->memory->current()+b->memory->current()&&
        r.batch.aggregate_reserved_bytes==r.source_current_bytes+r.controller_current_bytes+2*o.merge_preparation_bytes&&
        r.common.reserved_bytes==inventory+o.merge_bytes+o.output_bytes+o.controller_bytes+2*o.merge_preparation_bytes);
      REQUIRE(w.drop_graph(h.base,e)&&w.drop_graph(h.needed,e)&&w.drop_graph(h.provider,e));
      larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(&out,1,validation,e));
    }
  }CHECK(!main.current());
}
void private_barrier_and_stop(const char* const* paths,bool stopped){
  auto o=options(storage_backend::cdra);ogi::stop_source stop{};o.cancellation=stop.get_token();
  if(!stopped)o.merge_preparation_bytes=1;memory_budget main{32*pf::mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));if(stopped)REQUIRE(stop.request_stop());
    const larch3::object_handle request[]{h.needed,h.provider,h.needed};auto out=sentinel;report_type r{};
    const auto before=observe(main);const auto reserved=w.reserved_bytes();
    CHECK(!w.merge_fragments_final_prepared("out",h.base,request,3,out,r,e)&&equal(out,sentinel)&&
      !r.common.published&&!r.common.snapshot_attempted&&r.common.cancelled==stopped&&same(before,observe(main))&&
      reserved==w.reserved_bytes());released(r);no_fragments(r);
    if(stopped)CHECK(!r.batch.started&&!r.common.added&&!r.common.workers_used);
    else CHECK(r.batch.started&&r.batch.failed==2&&r.unique_sources==2&&r.common.added==1&&
      r.common.inputs[0].attempted&&r.common.inputs[0].added&&r.common.merge.graphs_added==1&&r.common.merge.add_calls==1);
  }CHECK(!main.current());
}
void native_and_resident_prefixes(const char* const* paths){
  auto o=options(storage_backend::cdra);memory_budget main{32*pf::mib},scratch{16*pf::mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));
    larch3::object_handle bad{},missing{};
    REQUIRE(fragment(w,paths[3],"bad",3,1,0,bad,e)&&fragment(w,paths[4],"missing",2,1,0,missing,e));
    const larch3::object_handle good[]{h.needed,h.provider,h.needed};larch3::object_handle prior{};report_type r{};
    REQUIRE(w.merge_fragments_final_prepared("prior",h.base,good,3,prior,r,e));
    const auto* owned=w.graph_view(prior,e);REQUIRE(owned);fitch_test::frozen survivor{*owned};
    for(unsigned attach=0;attach<2;++attach){
      const larch3::object_handle request[]{h.provider,attach?missing:bad,h.provider};auto out=sentinel;
      const auto current=main.current(),reserved=w.reserved_bytes(),objects=w.object_count();
      CHECK(!w.merge_fragments_final_prepared("retry",h.base,request,3,out,r,e)&&equal(out,sentinel)&&
        r.batch.succeeded==2&&r.unique_sources==2&&!r.common.published&&!r.common.snapshot_attempted&&
        main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==objects);
      const auto& b=r.fragments.common;CHECK(b.attempted&&!b.complete&&b.problem==e.code&&b.problem!=errc::none);
      if(!attach){CHECK(b.stage_attempted==2&&b.staged==1&&!b.final_prefix_nodes&&!b.attach_attempted&&!b.attached&&r.common.added==1);
        CHECK(b.inputs[0].staged&&b.inputs[1].stage_attempted&&!b.inputs[1].staged&&!b.inputs[2].stage_attempted);}
      else{CHECK(b.stage_attempted==3&&b.staged==3&&b.final_prefix_nodes&&b.attach_attempted==2&&b.attached==1&&r.common.added==2);
        CHECK(b.inputs[0].attached&&b.inputs[1].attach_attempted&&!b.inputs[1].attached&&!b.inputs[2].attach_attempted);
        for(const auto& row:b.inputs)CHECK(row.staged);}
      released(r);CHECK(survivor.unchanged(*w.graph_view(prior,e)));
      larch3::object_handle absent{};CHECK(!w.lookup("retry",absent,e));
      // One mature raw-final control pins the same local-stage failure prefix.
      if(!attach){larch3::resident_fragment_final_report old{};
        CHECK(!w.merge_fragments_final("raw",h.base,request,3,out,old,e)&&equal(out,sentinel)&&
          old.fragments.stage_attempted==2&&old.fragments.staged==1&&!old.fragments.attach_attempted&&!old.common.published);}
    }
    // Valid private preparations can still fail native destination admission;
    // the actual owner is poisoned after its honest staged prefix.
    {memory_budget a{16*pf::mib},b{16*pf::mib},merge_memory{32*pf::mib};
      {merge_preparation first{},second{};merge_preparation_report ar{},br{};
      const load_options ao{.memory=&a,.storage=o.storage,.workers=1},bo{.memory=&b,.storage=o.storage,.workers=1};
      REQUIRE(first.initialize_fragment(*w.graph_view(h.provider,e),ao,ar,e)&&second.initialize_fragment(*w.graph_view(bad,e),bo,br,e));
      merge_dag owner{};REQUIRE(owner.initialize({.memory=&merge_memory,.storage=o.storage,.workers=1},e)&&owner.add(*w.graph_view(h.base,e),e));
      const merge_preparation* request[]{&first,&second,&first};prepared_fragment_context_batch_report native{};
      CHECK(!owner.add_fragments_prepared_final_contexts(request,3,native,e)&&!owner.usable()&&native.common.stage_attempted==2&&
        native.common.staged==1&&!native.common.attach_attempted&&ar.prepared&&br.prepared);
      }CHECK(!a.current()&&!b.current()&&!merge_memory.current());}
    REQUIRE(w.drop_graph(h.base,e)&&w.drop_graph(h.needed,e)&&w.drop_graph(h.provider,e)&&w.drop_graph(bad,e)&&w.drop_graph(missing,e));
    CHECK(survivor.unchanged(*w.graph_view(prior,e))&&pf::science(*w.graph_view(prior,e),false,scratch,e));
    larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(&prior,1,validation,e));
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-final-prepared-guards-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}
  char names[5][512]{};const char* paths[5]{};
  for(unsigned i=0;i<5;++i){snprintf(names[i],sizeof names[i],"%s/input%u.pb",directory,i);paths[i]=names[i];
    const auto model=i==0?pf::base():i==1?pf::needed_tree():i==2?pf::provider_tree():i==3?fc::four(5):fc::unmatched();
    memory_budget source{32*pf::mib},writer{1*pf::mib};graph g{};error e{};
    if(!pf::emit(model,g,{.memory=&source},e)||!save_native(g,paths[i],writer,e)){fprintf(stderr,"fixture: %s\n",e.message);return 1;}}
  admission_and_aliases(paths);held_limits(paths,false);held_limits(paths,true);
  private_barrier_and_stop(paths,false);private_barrier_and_stop(paths,true);native_and_resident_prefixes(paths);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)printf("prepared final guards passed: aliases/LIMIT-CURRENT/U2-N3/barrier/poison/owned cleanup; caller=%zu bytes\n",sizeof(report_type));
  return failures?1:0;
}
