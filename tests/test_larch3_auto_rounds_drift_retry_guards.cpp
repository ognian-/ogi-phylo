#include "automatic_rounds_drift_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace dt=automatic_rounds_drift_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"repeated automatic drift guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
using report_type=larch3::resident_merger_auto_drift_report;
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options p{};p.storage=storage_backend::cdra;p.workers=4;
  p.max_nodes=128;p.max_edges=512;p.aggregate_bytes=512*mib;p.merge_bytes=32*mib;p.output_bytes=16*mib;
  p.controller_bytes=16*mib;p.working_bytes=p.score_bytes=p.seed_bytes=8*mib;p.max_search_nodes=64;p.max_search_leaves=8;return p;}
larch3::automatic_round_options normal(){larch3::automatic_round_options p{};
  p.selection.switch_after=100;p.selection.min_leaves=2;p.selection.max_leaves=8;p.selection.radius=2;p.selection.pair_cap=16;
  p.sample_seed=1979;p.max_iterations=3;p.patience=1;p.source_bytes=p.initial_tree_bytes=16*mib;
  p.radii.max_stages=1;p.radii.scoring.query_bytes=0;return p;}
larch3::automatic_drift_options policy(){larch3::automatic_drift_options p{};p.enabled=true;
  p.sample_seed=1979;p.objective_source_bytes=256*mib;p.walk={2,16,1,2718,0,0};p.fanout={2,16,1};return p;}
// Every real genotype is CAA, so all topologies have rawDP/Fitch1. All valid
// binary three-leaf SPR moves change topology; global improvement is impossible.
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;
  m.name[3]='c';m.name[4]='a';m.name[5]='b';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);
  fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
bool payload(const graph& g,memory_budget& scratch,error& e){uint64_t leaves{},names{};
  if(!g.finalized||g.root>=g.nodes.size())return false;
  for(uint64_t n=0;n<g.nodes.size();++n){for(int32_t p=1;p<=3;++p)
      if(fitch_test::base(g,n,p)!=(n==g.root?0:(p==1?1:0)))return false;
    if(g.nodes[n].kind==node_kind::leaf){const auto name=fc::name(g,n);if(name<'a'||name>'c'||(names&(uint64_t{1}<<(name-'a'))))return false;
      names|=uint64_t{1}<<(name-'a');++leaves;}}
  return leaves==3&&names==7&&validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
void released(const report_type& r){const auto& n=r.rounds;const auto& c=n.last.last.common;
  CHECK(!r.objective.source.current_bytes&&!r.objective.controller.current_bytes&&!n.initial_source.current_bytes&&
    !n.last.refresh_source.current_bytes&&!c.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!n.initial_trees[i].current_bytes&&!c.extracted[i].current_bytes&&!c.working[i].current_bytes&&
    !c.assigned[i].current_bytes&&!n.last.last.query[i].current_bytes);}
void sum(const report_type& r){uint64_t adds=r.rounds.public_add_attempts,allocations=r.rounds.temporary_allocations,copies=r.rounds.temporary_tracked_copy_bytes;
  for(const auto& trigger:r.attempts)for(const auto& t:trigger){adds+=t.public_add_attempts;allocations+=t.temporary_allocations;copies+=t.temporary_tracked_copy_bytes;}
  CHECK(r.public_add_attempts==adds&&r.temporary_allocations==allocations&&r.temporary_tracked_copy_bytes==copies);released(r);}
void skipped(const report_type& r){CHECK(!r.attempted_drifts&&!r.completed_drifts&&!r.escapes&&!r.resumed_iterations&&
    !r.objective.attempted&&!r.objective.source.allocations&&!r.objective.controller.allocations);
  for(unsigned i=0;i<4;++i){CHECK(!r.attempted_per_trigger[i]&&!r.completed_per_trigger[i]&&!r.attempt_limit_reached[i]&&!r.drift[i].attempted);
    for(const auto& t:r.attempts[i])CHECK(!t.attempted&&!t.public_add_attempts&&!t.temporary_allocations);}sum(r);}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t start,
           const larch3::automatic_round_options& n,const larch3::automatic_drift_options& d){error e{};report_type r{};
  const auto before=observe(main);const auto held=w.reserved_bytes();
  CHECK(!w.collect_merger_auto_rounds(h,start,2,n,d,r,e)&&!r.rounds.attempted_iterations&&!r.public_add_attempts&&
    !r.rounds.initial.snapshot.attempted&&same(before,observe(main))&&w.reserved_bytes()==held);skipped(r);}
void scalar_and_stop(const char* path){memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto n=normal();auto d=policy();CHECK(d.max_attempts==1);
    const uint64_t invalid[]{0,5,__UINT64_MAX__};for(auto a:invalid){d.max_attempts=a;cheap(w,main,h,12,n,d);}
    d.max_attempts=4;cheap(w,main,h,__UINT64_MAX__-5,n,d); // Normal six IDs fit, enabled thirty do not.
    cheap(w,main,h,__UINT64_MAX__-28,n,d); // Enabled I*(S+A)*C=30 misses the boundary by one.
    n.selection.iteration=__UINT64_MAX__-1;cheap(w,main,h,12,n,d);n=normal();
    REQUIRE(stop.request_stop());const auto before=observe(main);report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,12,2,n,d,r,e)&&r.rounds.cancelled&&!r.rounds.attempted_iterations&&
      !r.public_add_attempts&&!r.rounds.initial.snapshot.attempted&&same(before,observe(main)));skipped(r);
  }CHECK(!main.current());
}
void disabled_and_no_next(const char* path){memory_budget old_memory{64*mib},fresh_memory{64*mib},scratch{16*mib};error e{};
  {larch3::workspace old{old_memory,options()},fresh{fresh_memory,options()};larch3::merger_handle x{},y{};
    REQUIRE(open(old,path,x,e)&&open(fresh,path,y,e));larch3::resident_merger_auto_rounds_report control{};
    const auto start=__UINT64_MAX__-5;REQUIRE(old.collect_merger_auto_rounds(x,start,2,normal(),control,e));
    auto d=policy();d.enabled=false;d.objective_source_bytes=0;d.walk.radius=0;
    const uint64_t ignored[]{0,5,__UINT64_MAX__};report_type r{};
    for(auto a:ignored){d.max_attempts=a;REQUIRE(fresh.collect_merger_auto_rounds(y,start,2,normal(),d,r,e));
      CHECK(r.rounds.completed&&r.rounds.completed_iterations==control.completed_iterations&&r.public_add_attempts==4&&
        r.rounds.public_add_attempts==control.public_add_attempts&&r.reserved_bytes==control.reserved_bytes);skipped(r);}
    larch3::object_handle a{},b{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
    REQUIRE(old.publish_merger_prepared("old",x,a,p,e)&&fresh.publish_merger_prepared("fresh",y,b,p,e)&&
      old.retire_merger(x,retired,e)&&fresh.retire_merger(y,retired,e));
    CHECK(fc::science(*old.graph_view(a,e),constant(),scratch,e)&&fc::science(*fresh.graph_view(b,e),constant(),scratch,e));
  }CHECK(!old_memory.current()&&!fresh_memory.current()&&!scratch.current());
  for(uint64_t iterations=1;iterations<=2;++iterations){memory_budget main{64*mib};larch3::workspace w{main,options()};
    larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto n=normal();n.max_iterations=iterations;auto d=policy();d.max_attempts=4;d.objective_source_bytes=1;
    report_type r{};REQUIRE(w.collect_merger_auto_rounds(h,12,2,n,d,r,e));CHECK(r.rounds.completed&&
      r.rounds.completed_iterations==iterations&&r.public_add_attempts==2*iterations);skipped(r);w.clear();CHECK(!main.current());}
}
struct work{uint64_t reserved{},allocations{},copies{};};
void exhausted(const char* path,uint64_t attempts,uint64_t start,work& observed){auto o=options();o.aggregate_bytes=368*mib;
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held[16]{};
    const bool aliases=attempts==4&&start==12;
    if(aliases)for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    report_type r{};r.rounds.before.handle=h;r.rounds.start=start;r.rounds.count=2;r.rounds.operation=normal();r.operation=policy();
    // A1 uses the appended default; A4 exercises inputs borrowed from report.
    if(attempts!=1)r.operation.max_attempts=attempts;const auto current=main.current(),reserved=w.reserved_bytes();
    REQUIRE(w.collect_merger_auto_rounds(r.rounds.before.handle,r.rounds.start,size_t(r.rounds.count),r.rounds.operation,r.operation,r,e));
    const auto& n=r.rounds;CHECK(n.completed&&n.patience_triggered&&!n.iteration_limit_reached&&n.completed_iterations==2&&
      n.public_add_attempts==4&&n.best_observed_objective==1&&n.idle_iterations==1&&r.operation.max_attempts==attempts&&
      r.attempted_drifts==attempts&&r.completed_drifts==attempts&&!r.escapes&&!r.resumed_iterations&&
      r.attempted_per_trigger[1]==attempts&&r.completed_per_trigger[1]==attempts&&r.attempt_limit_reached[1]&&
      r.public_add_attempts==4+4*attempts&&n.merge.add_calls==5+4*attempts&&n.merge.graphs_added==5+4*attempts&&!n.merge.add_failures&&
      r.reserved_bytes==368*mib&&main.current()==current&&w.reserved_bytes()==reserved);
    for(unsigned outer=0;outer<4;++outer)for(unsigned a=0;a<4;++a){const auto& t=r.attempts[outer][a];
      if(outer!=1||a>=attempts){CHECK(!t.attempted&&!t.public_add_attempts);continue;}
      const auto id=start+6+(attempts+a)*2;
      CHECK(t.attempted&&t.walk_completed&&t.completed&&t.iteration==1&&t.attempt==a&&t.start==id&&t.count==2&&
        t.entry_observed&&t.post_observed&&t.entry_objective==1&&t.post_objective==1&&!t.escaped&&!t.resumed&&
        t.idle_before==1&&t.idle_after==1&&t.public_add_attempts==4&&t.baseline_added==2&&t.endpoint_added==2&&
        !t.checkpoint_added&&!t.alternatives_added&&t.source_nodes>=6&&t.post_nodes>=t.source_nodes);
      if(a){const auto& previous=r.attempts[1][a-1];CHECK(t.source_nodes==previous.post_nodes&&
          t.source_edges==previous.post_edges&&t.source_mutations==previous.post_mutations);}}
    const auto& last=r.attempts[1][attempts-1];CHECK(r.drift[1].attempt==attempts-1&&r.drift[1].start==last.start&&
      r.drift[1].public_add_attempts==4&&r.drift[1].temporary_allocations==last.temporary_allocations&&r.last[0].id==last.start&&
      r.last[1].id==last.start+1&&r.objective.completed&&r.objective.preparation.minimum_mutations==1);
    sum(r);observed={r.reserved_bytes,r.temporary_allocations,r.temporary_tracked_copy_bytes};
    if(aliases)for(auto item:held)REQUIRE(w.drop_graph(item,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("survivor",h,out,p,e)&&w.retire_merger(h,retired,e));
    CHECK(payload(*w.graph_view(out,e),scratch,e));
  }CHECK(!main.current()&&!scratch.current());
}
void held_minus_one(const char* path){auto o=options();o.aggregate_bytes=368*mib-1;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto d=policy();d.max_attempts=4;
    const auto before=observe(main);report_type r{};CHECK(!w.collect_merger_auto_rounds(h,12,2,normal(),d,r,e)&&
      e.code==errc::resource_limit&&r.reserved_bytes==368*mib&&!r.rounds.initial.snapshot.attempted&&
      !r.public_add_attempts&&same(before,observe(main)));skipped(r);
  }CHECK(!main.current());
}
void failed_probe(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto d=policy();d.max_attempts=4;d.objective_source_bytes=1;
    report_type r{};CHECK(!w.collect_merger_auto_rounds(h,12,2,normal(),d,r,e)&&e.code==errc::resource_limit&&
      r.rounds.completed_iterations==2&&!r.rounds.completed&&r.attempted_drifts==1&&!r.completed_drifts&&
      r.attempted_per_trigger[1]==1&&!r.completed_per_trigger[1]&&!r.attempt_limit_reached[1]&&
      r.attempts[1][0].walk_completed&&!r.attempts[1][0].completed&&!r.attempts[1][0].post_observed&&
      !r.attempts[1][1].attempted&&r.public_add_attempts==8&&r.rounds.merge.add_calls==9&&r.rounds.merge.graphs_added==9&&
      !r.rounds.merge.add_failures&&r.rounds.status.phase==larch3::merger_phase::ready&&
      r.rounds.best_observed_objective==1&&r.rounds.idle_iterations==1&&r.objective.attempted&&!r.objective.completed);
    sum(r);larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("prefix",h,out,p,e)&&w.retire_merger(h,retired,e));CHECK(payload(*w.graph_view(out,e),scratch,e));
  }CHECK(!main.current()&&!scratch.current());
}
void second_native_failure(const char* path){auto o=options();o.max_nodes=16;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};
    larch3::resident_merger_prepared_publish_report p{};REQUIRE(w.publish_merger_prepared("prior",h,prior,p,e));
    const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen survivor{*original};
    auto n=normal();n.max_iterations=4;n.selection.pair_cap=64;
    // Deliberate baseline-only ordinary policy, matching the independent pure
    // CT witness. IDs8/9 follow I4/S1/C1/A2/start0 at outer iteration2.
    n.radii.scoring.parsimony_coefficient=0;n.radii.scoring.novelty_coefficient=0;
    auto d=policy();d.max_attempts=2;d.walk={3,64,1,2718,0,0};d.fanout={2,64,1};report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,0,1,n,d,r,e)&&e.code==errc::resource_limit);
    const auto& first=r.attempts[2][0];const auto& failed=r.attempts[2][1];
    // The first neutral endpoint creates16N25E18M. The next baseline is already
    // canonical; its endpoint needs FOUR new nodes and cannot fit max_nodes16.
    CHECK(r.rounds.completed_iterations==3&&!r.rounds.completed&&r.rounds.public_add_attempts==3&&
      first.attempted&&first.start==8&&first.walk_completed&&first.completed&&!first.escaped&&
      first.entry_objective==4&&first.post_objective==4&&first.public_add_attempts==2&&
      first.post_nodes==16&&first.post_edges==25&&first.post_mutations==18&&
      failed.attempted&&failed.start==9&&failed.source_nodes==16&&failed.source_edges==25&&failed.source_mutations==18&&
      failed.entry_observed&&!failed.walk_completed&&!failed.completed&&!failed.post_observed&&
      failed.baseline_added==1&&!failed.endpoint_added&&failed.public_add_attempts==2&&
      r.attempted_drifts==2&&r.completed_drifts==1&&r.attempted_per_trigger[2]==2&&r.completed_per_trigger[2]==1&&
      !r.attempt_limit_reached[2]&&!r.escapes&&!r.resumed_iterations&&r.public_add_attempts==7&&
      r.rounds.merge.add_calls==8&&r.rounds.merge.graphs_added==7&&r.rounds.merge.add_failures==1&&
      r.rounds.status.phase==larch3::merger_phase::poisoned&&r.rounds.status.nodes==16&&r.rounds.status.edges==25&&
      !r.objective.attempted&&!r.objective.preparation.prepared);
    // LAST probe is now unattempted, but the earlier completed attempt and the
    // failed zero-added native import still belong to whole-call accounting.
    sum(r);CHECK(survivor.unchanged(*w.graph_view(prior,e)));larch3::resident_merger_retire_report retired{};
    REQUIRE(w.retire_merger(h,retired,e));CHECK(survivor.unchanged(*w.graph_view(prior,e))&&
      validate_semantics(*w.graph_view(prior,e),{.memory=&scratch},e)&&validate_semantics_dense(*w.graph_view(prior,e),{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-drift-retry-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?dt::ac::ct::emit(g,{.memory=&source},e):fc::emit(constant(),g,{.memory=&source},e))||!save_native(g,paths[i],writer,e))return 1;}
  scalar_and_stop(paths[0]);disabled_and_no_next(paths[0]);held_minus_one(paths[0]);work a{},b{},three{},boundary{};
  exhausted(paths[0],1,12,a);exhausted(paths[0],4,12,b);exhausted(paths[0],3,12,three);exhausted(paths[0],4,__UINT64_MAX__-29,boundary);
  CHECK(a.reserved==b.reserved&&a.reserved==368*mib&&b.allocations>a.allocations&&b.copies>a.copies);
  failed_probe(paths[0]);second_native_failure(paths[1]);for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)printf("fresh drift retries guards pass: default/disabled/windows/MAXvsSUM/aliases/exhaustion, failed probe and later zero-added native prefix; caller=%zu bytes\n",sizeof(report_type));
  return failures?1:0;
}
