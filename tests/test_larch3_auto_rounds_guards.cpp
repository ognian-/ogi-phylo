#include "collect_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"automatic rounds guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&
  a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;
  o.max_nodes=128;o.max_edges=512;o.aggregate_bytes=512*mib;o.merge_bytes=32*mib;o.output_bytes=16*mib;
  o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
bool setup(larch3::workspace& w,const char* path,larch3::merger_handle& out,error& e){
  larch3::object_handle base{};larch3::resident_merger_begin_report began{};
  return w.load("base",path,base,e)&&w.begin_merger("builder",base,out,began,e)&&w.drop_graph(base,e);}
using report_type=larch3::resident_merger_auto_rounds_report;
larch3::automatic_round_options operation(){larch3::automatic_round_options p{};
  p.selection.iteration=7;p.selection.switch_after=100;p.selection.min_leaves=2;p.selection.max_leaves=8;
  p.selection.selection_seed=1979;p.selection.radius=2;p.selection.pair_cap=64;
  p.radii.max_stages=2;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=16*mib;
  p.sample_seed=1979;p.max_iterations=3;p.patience=1;p.source_bytes=p.initial_tree_bytes=16*mib;return p;}
void released(const report_type& r){CHECK(!r.initial_source.current_bytes&&!r.last.refresh_source.current_bytes&&!r.last.last.common.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.initial_trees[i].current_bytes&&!r.last.last.common.extracted[i].current_bytes&&
    !r.last.last.common.working[i].current_bytes&&!r.last.last.common.assigned[i].current_bytes&&!r.last.last.query[i].current_bytes);}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t start,size_t count,const larch3::automatic_round_options& p,bool entered=false){
  error e{};larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));const auto saved=observe(main);const auto held=w.reserved_bytes();report_type r{};
  CHECK(!w.collect_merger_auto_rounds(h,start,count,p,r,e)&&r.attempted==entered&&r.attempted_iterations==uint64_t(entered)&&!r.public_add_attempts&&
    !r.initial.snapshot.attempted&&!r.initial.preparation.attempted&&!r.objective_observed&&same(saved,observe(main))&&w.reserved_bytes()==held);
  REQUIRE(w.inspect_merger(h,after,e));CHECK(before.nodes==after.nodes&&before.edges==after.edges&&after.phase==larch3::merger_phase::ready);released(r);}
void scalar_and_stop(const char* path){memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto p=operation();
    cheap(w,main,h,0,0,p);cheap(w,main,h,0,5,p);cheap(w,main,h,__UINT64_MAX__-1,2,p);
    p.max_iterations=0;cheap(w,main,h,0,2,p);p.max_iterations=5;cheap(w,main,h,0,2,p);
    p=operation();p.patience=0;cheap(w,main,h,0,2,p);p.patience=5;cheap(w,main,h,0,2,p);
    p=operation();p.source_bytes=0;cheap(w,main,h,0,2,p);p=operation();p.initial_tree_bytes=0;cheap(w,main,h,0,2,p);
    p=operation();p.initial_tree_bytes=__UINT64_MAX__;cheap(w,main,h,0,2,p,true);
    p=operation();p.selection.iteration=__UINT64_MAX__;cheap(w,main,h,0,2,p);
    p=operation();p.selection.radius=3;cheap(w,main,h,0,2,p);p=operation();p.radii.max_stages=65;cheap(w,main,h,0,2,p);
    p=operation();p.radii.scoring.max_moves=0;cheap(w,main,h,0,2,p);
    REQUIRE(stop.request_stop());const auto saved=observe(main);report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,0,2,operation(),r,e)&&r.cancelled&&!r.initial.snapshot.attempted&&!r.attempted_iterations&&
      !r.public_add_attempts&&same(saved,observe(main)));released(r);
  }CHECK(!main.current());}
void aliases_full_slots_and_max(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));
    larch3::object_handle held[16]{};for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    report_type r{};r.before.handle=h;r.start=12;r.count=2;r.operation=operation();const auto current=main.current(),reserved=w.reserved_bytes();
    REQUIRE(w.collect_merger_auto_rounds(r.before.handle,r.start,size_t(r.count),r.operation,r,e));
    CHECK(r.completed&&r.patience_triggered&&!r.iteration_limit_reached&&r.completed_iterations==3&&r.attempted_iterations==3&&
      r.objective_observed&&r.best_observed_objective==2&&r.idle_iterations==1&&r.reserved_bytes==256*mib&&
      r.caller_report_bytes==sizeof(r)&&w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved);
    uint64_t allocations{},copies{},attempts{},baselines{},alternatives{},reservation_sum{};
    for(unsigned i=0;i<3;++i){const auto& t=r.iterations[i];CHECK(t.attempted&&t.prepared&&t.collector_entered&&t.completed&&t.objective_observed&&
        t.iteration==i&&t.start==12+4*i&&t.selection_iteration==7+i&&t.reserved_bytes==r.reserved_bytes&&
        t.observed_pre_iteration_objective==(i?2:5)&&t.idle_iterations==(i==2?1u:0u));
      allocations+=t.temporary_allocations;copies+=t.temporary_tracked_copy_bytes;attempts+=t.public_add_attempts;
      baselines+=t.baseline_added;alternatives+=t.alternatives_added;reservation_sum+=t.reserved_bytes;}
    CHECK(reservation_sum==3*r.reserved_bytes&&allocations==r.temporary_allocations&&copies==r.temporary_tracked_copy_bytes&&
      attempts==r.public_add_attempts&&baselines==r.baseline_added&&alternatives==r.alternatives_added&&
      r.merge.add_calls==1+r.public_add_attempts&&r.merge.graphs_added==1+r.baseline_added+r.alternatives_added&&
      r.initial_source.limit_bytes==16*mib&&r.initial_source.allocations&&r.initial_trees[0].limit_bytes==16*mib&&r.initial_trees[1].allocations);released(r);
    for(auto v:held)REQUIRE(w.drop_graph(v,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("owned",h,out,p,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
void held_limits(const char* path,bool enough){auto o=options();o.aggregate_bytes=256*mib-!enough;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));const auto saved=observe(main);const auto held=w.reserved_bytes();report_type r{};
    CHECK(w.collect_merger_auto_rounds(h,12,2,operation(),r,e)==enough&&r.reserved_bytes==256*mib&&main.current()==saved.current&&w.reserved_bytes()==held);released(r);
    if(!enough)CHECK(!r.initial.snapshot.attempted&&r.attempted_iterations==1&&!r.iterations[0].collector_entered&&!r.public_add_attempts&&same(saved,observe(main)));
    else CHECK(r.completed&&r.completed_iterations==3&&r.patience_triggered);
  }CHECK(!main.current());}
void initial_quota(const char* path,bool tree){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));const auto saved=observe(main);const auto held=w.reserved_bytes();
    auto p=operation();if(tree)p.initial_tree_bytes=1;else p.source_bytes=1;report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,12,2,p,r,e)&&e.code==errc::resource_limit&&r.attempted_iterations==1&&!r.completed_iterations&&
      r.initial.attempted&&!r.initial.complete&&!r.iterations[0].collector_entered&&!r.last.last.common.attempted&&
      !r.public_add_attempts&&!r.baseline_added&&!r.alternatives_added&&!r.objective_observed&&!r.best_observed_objective&&!r.idle_iterations&&
      r.status.phase==larch3::merger_phase::ready&&r.merge.graphs_added==1&&r.merge.add_calls==1&&
      main.current()==saved.current&&w.reserved_bytes()==held&&w.object_count()==0);released(r);
    if(!tree)CHECK(r.initial.snapshot.attempted&&!r.initial.snapshot.complete&&!r.initial.preparation.prepared&&!r.initial.sampling.submitted);
    else CHECK(r.initial.snapshot.complete&&r.initial.preparation.prepared&&r.initial.sampling.succeeded==2&&r.initial.assignment.started);
  }CHECK(!main.current());}
void failed_iteration_keeps_prefix(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));const auto current=main.current(),held=w.reserved_bytes();
    auto p=operation();p.radii.refresh_source_bytes=1;report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,12,2,p,r,e)&&e.code==errc::resource_limit&&r.attempted_iterations==1&&!r.completed_iterations&&
      !r.completed&&!r.objective_observed&&!r.best_observed_objective&&!r.idle_iterations&&r.initial.complete&&r.initial.preparation.minimum_mutations==5&&
      r.iterations[0].prepared&&r.iterations[0].collector_entered&&!r.iterations[0].completed&&!r.iterations[0].objective_observed&&
      r.iterations[0].initial_score[0]==4&&r.iterations[0].public_add_attempts==4&&
      r.public_add_attempts==4&&r.baseline_added==2&&r.alternatives_added==2&&r.completed_stages==1&&!r.refresh_completed&&
      r.last.refresh_attempts==1&&!r.last.refresh_completed&&r.last.last_refresh.snapshot.attempted&&!r.last.last_refresh.snapshot.complete&&
      !r.last.last.common.phase.preparation.prepared&&r.status.phase==larch3::merger_phase::ready&&
      r.merge.graphs_added==5&&r.merge.add_calls==5&&main.current()==current&&w.reserved_bytes()==held&&w.object_count()==0);released(r);
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report publication{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("prefix",h,out,publication,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(collect_test::science(*g,2,1)&&validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){
  char directory[]="/tmp/ogi-auto-rounds-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/base.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!collect_test::emit(g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  scalar_and_stop(path);aliases_full_slots_and_max(path);held_limits(path,false);held_limits(path,true);
  initial_quota(path,false);initial_quota(path,true);failed_iteration_keeps_prefix(path);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)printf("automatic rounds guards pass: scalars/window/stop/real SOURCE+TREE/MAXheld/aliases/full16/success-only patience/failed prefix; caller=%zu bytes\n",sizeof(report_type));
  return failures?1:0;
}
