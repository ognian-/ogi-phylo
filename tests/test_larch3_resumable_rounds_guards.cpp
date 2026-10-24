#include "automatic_rounds_drift_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"resumable rounds guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
using state_type=larch3::automatic_run_state;
using report_type=larch3::resident_merger_auto_chunk_report;
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;
  o.max_nodes=128;o.max_edges=512;o.aggregate_bytes=512*mib;o.merge_bytes=32*mib;o.output_bytes=16*mib;
  o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
larch3::automatic_run_options operation(uint64_t total=9,uint64_t chunk=1){
  larch3::automatic_run_options p{};p.total_iterations=total;p.rounds.max_iterations=chunk;p.rounds.patience=total;
  p.rounds.selection.iteration=7;p.rounds.selection.switch_after=100;p.rounds.selection.min_leaves=2;
  p.rounds.selection.max_leaves=8;p.rounds.selection.selection_seed=1979;p.rounds.selection.radius=2;
  p.rounds.selection.pair_cap=16;p.rounds.radii.max_stages=1;p.rounds.radii.scoring.query_bytes=0;
  p.rounds.sample_seed=1979;p.rounds.source_bytes=p.rounds.initial_tree_bytes=16*mib;return p;
}
// Existing constant-CAA three-leaf guard fixture: no global improvement.
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;
  m.name[3]='c';m.name[4]='a';m.name[5]='b';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);
  fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){
  larch3::object_handle source{};larch3::resident_merger_begin_report began{};
  return w.load("base",path,source,e)&&w.begin_merger("builder",source,h,began,e)&&w.drop_graph(source,e);
}
void released(const report_type& r){
  const auto& n=r.work.rounds;const auto& b=n.last.last;
  CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!b.common.controller.current_bytes&&
    !r.work.objective.source.current_bytes&&!r.work.objective.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!n.initial_trees[i].current_bytes&&!b.common.extracted[i].current_bytes&&
    !b.common.working[i].current_bytes&&!b.common.assigned[i].current_bytes&&!b.query[i].current_bytes);
  CHECK(!b.parallel.working.current_bytes&&!b.parallel.scoring.current_bytes);
}
void unchanged(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t start,size_t count,
               const larch3::automatic_run_options& p,state_type& state,const char* reason=nullptr){
  error e{};uint8_t before[sizeof state]{};memcpy(before,&state,sizeof state);
  const auto saved=observe(main);const auto held=w.reserved_bytes();larch3::merger_stats old{},now{};
  REQUIRE(w.inspect_merger(h,old,e));report_type report{};
  CHECK(!w.collect_merger_auto_chunk(h,start,count,p,state,report,e)&&!report.admitted&&
    !memcmp(before,&state,sizeof state)&&same(saved,observe(main))&&w.reserved_bytes()==held);
  if(reason)CHECK(e.code==errc::invalid_graph&&!strcmp(e.message,reason));
  REQUIRE(w.inspect_merger(h,now,e));CHECK(now.nodes==old.nodes&&now.edges==old.edges&&now.phase==old.phase&&
    now.merger.allocations==old.merger.allocations&&now.merger.tracked_copy_bytes==old.merger.tracked_copy_bytes);
  released(report);
}
void chunks_and_readonly_publication(const char* path,uint32_t workers){
  auto o=options();o.workers=workers;memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    state_type state{};auto p=operation();report_type report{};const auto current=main.current(),held=w.reserved_bytes();
    constexpr uint64_t chunks[]{1,2,3,4};uint64_t next{};
    for(auto chunk:chunks){
      p.rounds.max_iterations=chunk;const auto available=p.total_iterations-next;const auto expected=chunk<available?chunk:available;
      const auto* chosen=&p;
      if(next==1){state.operation.rounds.max_iterations=chunk;chosen=&state.operation;}
      if(next==3){report.operation.rounds.max_iterations=chunk;chosen=&report.operation;}
      REQUIRE(w.collect_merger_auto_chunk(h,12,1,*chosen,state,report,e));
      CHECK(report.admitted&&report.completed&&report.first_iteration==next&&report.before.next_iteration==next&&
        report.work.rounds.completed_iterations==expected&&report.caller_report_bytes==sizeof(report)&&
        report.work.rounds.reserved_bytes==184*mib&&main.current()==current&&w.reserved_bytes()==held);
      for(uint64_t i=0;i<expected;++i)CHECK(report.work.rounds.iterations[i].iteration==next+i&&
        report.work.rounds.iterations[i].start==12+next+i&&report.work.rounds.iterations[i].reserved_bytes==184*mib);
      next+=expected;CHECK(state.progress.next_iteration==next&&state.progress.completed_iterations==next&&
        state.progress.initialized&&!state.progress.failed&&state.progress.public_add_attempts==next);
      released(report);
      if(next<9){
        larch3::object_handle snapshot{};larch3::resident_merger_prepared_publish_report publication{};
        REQUIRE(w.publish_merger_prepared("neutral",h,snapshot,publication,e));
        REQUIRE(w.drop_graph(snapshot,e)); // READY publication must not stale the cursor.
      }
    }
    CHECK(next==9&&state.progress.terminal&&report.run_completed&&state.progress.iteration_limit_reached);
    unchanged(w,main,h,12,1,p,state,"automatic run state is terminal or inconsistent; reset state to begin anew");
  }
  CHECK(!main.current());
}
void scalar_windows_and_fixed_config(const char* path){
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    state_type state{};auto p=operation();
    unchanged(w,main,h,12,0,p,state);unchanged(w,main,h,12,5,p,state);
    auto bad=p;bad.rounds.max_iterations=0;unchanged(w,main,h,12,1,bad,state);
    bad=p;bad.rounds.max_iterations=5;unchanged(w,main,h,12,1,bad,state);
    bad=p;bad.total_iterations=0;unchanged(w,main,h,12,1,bad,state);
    unchanged(w,main,h,__UINT64_MAX__-7,1,p,state); // Nine global IDs miss MAX by one.
    bad=p;bad.total_iterations=__UINT64_MAX__;unchanged(w,main,h,0,2,bad,state);
    bad=p;bad.rounds.selection.iteration=__UINT64_MAX__-7;unchanged(w,main,h,12,1,bad,state);
    bad=p;bad.drift.enabled=true;bad.drift.max_attempts=4;bad.drift.objective_source_bytes=16*mib;
    bad.drift.walk={2,16,1,2718,0,0};bad.drift.fanout={2,16,1};
    unchanged(w,main,h,__UINT64_MAX__-43,1,bad,state); // TOTAL*(STAGES+ATTEMPTS)=45.
    report_type report{};REQUIRE(w.collect_merger_auto_chunk(h,12,1,p,state,report,e));released(report);
    bad=p;++bad.rounds.sample_seed;unchanged(w,main,h,12,1,bad,state);
    bad=p;++bad.rounds.selection.selection_seed;unchanged(w,main,h,12,1,bad,state);
    bad=p;++bad.rounds.selection.iteration;unchanged(w,main,h,12,1,bad,state);
    bad=p;bad.rounds.radii.scoring.delta_ceiling=-1;unchanged(w,main,h,12,1,bad,state);
    bad=p;++bad.total_iterations;unchanged(w,main,h,12,1,bad,state);
    bad=p;--bad.rounds.patience;unchanged(w,main,h,12,1,bad,state);
    unchanged(w,main,h,13,1,p,state);unchanged(w,main,h,12,2,p,state);
    // Reject overlapping caller records before any write into their storage.
    uint8_t bytes[sizeof report]{};memcpy(bytes,&report,sizeof report);const auto saved=observe(main);
    auto& alias=*reinterpret_cast<state_type*>(&report);
    CHECK(!w.collect_merger_auto_chunk(h,12,1,p,alias,report,e)&&!memcmp(bytes,&report,sizeof report)&&same(saved,observe(main)));
  }
  CHECK(!main.current());
}
struct work_count{uint64_t reserved{},allocations{},copies{};};
void large_total_first_chunk(const char* path,uint64_t total,uint64_t start,work_count& observed){
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    state_type state{};report_type r{};auto p=operation(total);
    REQUIRE(w.collect_merger_auto_chunk(h,start,1,p,state,r,e));
    CHECK(r.completed&&r.admitted&&!r.run_completed&&state.progress.next_iteration==1&&!state.progress.terminal&&
      r.work.rounds.completed_iterations==1&&r.work.rounds.iterations[0].start==start&&
      r.work.rounds.reserved_bytes==184*mib&&sizeof(r.work.rounds.iterations)/sizeof(r.work.rounds.iterations[0])==4);
    observed={r.work.rounds.reserved_bytes,r.work.temporary_allocations,r.work.temporary_tracked_copy_bytes};released(r);
  }
  CHECK(!main.current());
}
void stale_mutation(const char* path,const char* mutation,bool lower_weight){
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    state_type state{};auto p=operation();report_type r{};
    REQUIRE(w.collect_merger_auto_chunk(h,12,1,p,state,r,e));released(r);
    larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));
    larch3::object_handle duplicate{};larch3::resident_merger_add_report added{};
    REQUIRE(w.load("duplicate",mutation,duplicate,e)&&w.add_merger(h,duplicate,added,e)&&w.drop_graph(duplicate,e));
    REQUIRE(w.inspect_merger(h,after,e));CHECK(after.nodes==before.nodes&&after.edges==before.edges);
    if(lower_weight){
      larch3::object_handle view{};larch3::resident_merger_prepared_publish_report publication{};
      REQUIRE(w.publish_merger_prepared("changed_weight",h,view,publication,e));
      const auto* g=w.graph_view(view,e);REQUIRE(g);bool found{};
      for(uint64_t i=0;i<g->edges.size();++i)found=found||g->edges[i].weight==1.0f;
      CHECK(found);REQUIRE(w.drop_graph(view,e));
    }
    // Duplicate occurrences and weight-only writes both change native revision.
    unchanged(w,main,h,12,1,p,state,"retained merger mutated outside this automatic run");
    CHECK(state.progress.initialized&&!state.progress.terminal&&!state.progress.failed);
  }
  CHECK(!main.current());
}
void stale_generation(const char* path){
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle old{},fresh{};REQUIRE(open(w,path,old,e));
    state_type state{};auto p=operation();report_type r{};
    REQUIRE(w.collect_merger_auto_chunk(old,12,1,p,state,r,e));released(r);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(old,retired,e)&&open(w,path,fresh,e));
    CHECK(fresh.owner==old.owner&&fresh.generation!=old.generation);
    unchanged(w,main,fresh,12,1,p,state,"automatic run binding or fixed configuration changed; reset state to begin anew");
    uint8_t bytes[sizeof state]{};memcpy(bytes,&state,sizeof state);
    CHECK(!w.collect_merger_auto_chunk(old,12,1,p,state,r,e)&&!r.admitted&&!memcmp(bytes,&state,sizeof state));
  }
  CHECK(!main.current());
}
void accepted_failure_terminal(const char* path,bool prefix){
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    auto p=operation(9,2);p.rounds.selection.pair_cap=64;
    if(prefix){p.rounds.radii.max_stages=2;p.rounds.radii.refresh_whole=true;p.rounds.radii.refresh_seed=1979;
      p.rounds.radii.refresh_source_bytes=1;}
    else p.rounds.source_bytes=1;
    const auto current=main.current(),held=w.reserved_bytes();state_type state{};report_type r{};
    CHECK(!w.collect_merger_auto_chunk(h,12,2,p,state,r,e)&&e.code==errc::resource_limit&&r.admitted&&
      !r.completed&&state.progress.initialized&&state.progress.terminal&&state.progress.failed&&
      state.progress.attempted_iterations==1&&!state.progress.completed_iterations&&
      state.progress.public_add_attempts==(prefix?4u:0u)&&
      r.work.rounds.status.phase==larch3::merger_phase::ready&&main.current()==current&&w.reserved_bytes()==held);
    if(prefix)CHECK(r.work.rounds.baseline_added==2&&r.work.rounds.alternatives_added==2&&
      r.work.rounds.last.last_refresh.snapshot.attempted&&!r.work.rounds.last.last_refresh.snapshot.complete);
    else CHECK(r.work.rounds.initial.snapshot.attempted&&!r.work.rounds.initial.snapshot.complete);
    released(r);unchanged(w,main,h,12,2,p,state,"automatic run state is terminal or inconsistent; reset state to begin anew");
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report publication{};
    larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("prefix",h,out,publication,e)&&w.retire_merger(h,retired,e));
    memory_budget scratch{16*mib};const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(validate_semantics(*g,{.memory=&scratch},e));
  }
  CHECK(!main.current());
}
void aggregate_and_cancel(const char* path,bool enough,bool cancelled){
  auto o=options();o.aggregate_bytes=184*mib-uint64_t(!enough);ogi::stop_source stop{};o.cancellation=stop.get_token();
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    state_type state{};auto p=operation();report_type r{};const auto saved=observe(main);const auto held=w.reserved_bytes();
    if(cancelled)REQUIRE(stop.request_stop());
    const bool good=enough&&!cancelled;
    CHECK(w.collect_merger_auto_chunk(h,12,1,p,state,r,e)==good&&r.work.rounds.reserved_bytes==184*mib&&
      main.current()==saved.current&&w.reserved_bytes()==held);
    if(good){CHECK(r.admitted&&state.progress.next_iteration==1&&!state.progress.terminal);
      REQUIRE(stop.request_stop());unchanged(w,main,h,12,1,p,state);}
    else CHECK(!r.admitted&&!state.progress.initialized&&!state.progress.terminal&&same(saved,observe(main)));
    if(cancelled)CHECK(r.cancelled);released(r);
  }
  CHECK(!main.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-resumable-rounds-guards-XXXXXX";if(!mkdtemp(directory))return 1;
  char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
    memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(i==2){if(!collect_test::emit(g,{.memory=&source},e))return 1;}
    else{auto model=constant();if(i==1)model.arcs[1].weight=1;
      if(!fc::emit(model,g,{.memory=&source},e))return 1;}
    if(!save_native(g,paths[i],writer,e))return 1;
  }
  chunks_and_readonly_publication(paths[0],1);chunks_and_readonly_publication(paths[0],4);
  scalar_windows_and_fixed_config(paths[0]);work_count small{},large{},boundary{};
  large_total_first_chunk(paths[0],9,12,small);large_total_first_chunk(paths[0],1000000,12,large);
  large_total_first_chunk(paths[0],9,__UINT64_MAX__-8,boundary);
  CHECK(small.reserved==large.reserved&&small.allocations==large.allocations&&small.copies==large.copies);
  stale_mutation(paths[0],paths[0],false);stale_mutation(paths[0],paths[1],true);stale_generation(paths[0]);
  accepted_failure_terminal(paths[0],false);accepted_failure_terminal(paths[2],true);
  aggregate_and_cancel(paths[0],false,false);aggregate_and_cancel(paths[0],true,false);aggregate_and_cancel(paths[0],true,true);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)printf("resumable guards passed: fixed global windows/configuration, stale generation/revision, neutral publication, cheap unchanged cursors, terminal prefixes and bounded owners; state=%zu report=%zu bytes\n",sizeof(state_type),sizeof(report_type));
  return failures?1:0;
}
