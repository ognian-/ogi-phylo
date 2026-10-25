#include "automatic_rounds_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace dt=automatic_rounds_drift_test;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using mode=larch3::automatic_drift_mode;
using run=larch3::automatic_run_options;
using state=larch3::automatic_run_state;
using chunk=larch3::resident_merger_auto_chunk_report;
using report=larch3::resident_merger_auto_drift_report;
using status=larch3::resident_merger_optimize_status_report;
int failures{};
void check(bool good,int line) { if(!good) { fprintf(stderr,"walk-only drift guard at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if(!(v)) { check(false,__LINE__); return; } } while(false)
template<class T> struct saved {
  unsigned char bytes[sizeof(T)]{};explicit saved(const T& value) { memcpy(bytes,&value,sizeof value); }
  bool matches(const T& value) const { return !memcmp(bytes,&value,sizeof value); }
};
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
bool same(ledger a,ledger b) { return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak; }
larch3::workspace_options options() {
  larch3::workspace_options o{};o.storage=storage_backend::chain;o.workers=1;o.max_nodes=128;o.max_edges=512;
  o.aggregate_bytes=512*mib;o.merge_bytes=32*mib;o.output_bytes=o.controller_bytes=16*mib;
  o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=0;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}
larch3::automatic_round_options normal(uint64_t iterations=3) {
  larch3::automatic_round_options n{};n.selection={.iteration=7,.switch_after=100,.min_leaves=2,.max_leaves=8,
    .selection_seed=1979,.radius=2,.pair_cap=64};n.sample_seed=1979;n.max_iterations=iterations;n.patience=1;
  n.source_bytes=n.initial_tree_bytes=16*mib;n.radii.max_stages=1;
  n.radii.scoring.parsimony_coefficient=0;n.radii.scoring.query_bytes=0;return n;
}
larch3::automatic_drift_options policy(bool every=false) {
  larch3::automatic_drift_options d{};d.enabled=true;d.every_step=every;d.mode=mode::walk_only;
  d.sample_seed=1979;d.objective_source_bytes=16*mib;d.walk={2,16,every?2u:1u,2718,0,0};
  // Every field here is inactive in walk_only, including indexed SCORE admission.
  d.fanout={0,__UINT64_MAX__,0,radius_spr_collect_acceptance(255),radius_spr_collect_mode(255),working_fitch_scoring(255)};
  d.fanout_radius=larch3::fanout_radius_policy(255);return d;
}
run operation(bool every=false) { run p{};p.total_iterations=3;p.rounds=normal(1);p.drift=policy(every);return p; }
fc::model constant() {
  fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e) {
  larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);
}
void no_fanout(const report& r) {
  for(const auto& row:r.last)CHECK(!row.fanout_ranked&&!row.fanout_added&&row.fanout_status==sampling_job_status::pending&&
    row.fanout_problem==errc::none&&!row.fanout_problem_offset&&!row.fanout_depth_known&&!row.fanout_endpoint_depth&&!row.fanout_effective_radius);
  const auto& n=r.rounds;const auto& c=n.last.last.common;
  CHECK(!r.objective.source.current_bytes&&!r.objective.controller.current_bytes&&!n.initial_source.current_bytes&&
    !n.last.refresh_source.current_bytes&&!c.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!n.initial_trees[i].current_bytes&&!c.extracted[i].current_bytes&&!c.working[i].current_bytes&&
    !c.assigned[i].current_bytes&&!n.last.last.query[i].current_bytes);
}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t start,
           const run& p,state& cursor,chunk& r,error& e) {
  status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const saved old{cursor},owned{before.state};
  const auto memory=observe(main);const auto held=w.reserved_bytes();
  CHECK(!w.collect_merger_auto_chunk(h,start,1,p,cursor,r,e)&&!r.admitted&&!r.work.rounds.initial.snapshot.attempted&&
    !r.work.public_add_attempts&&old.matches(cursor)&&same(memory,observe(main))&&w.reserved_bytes()==held);
  REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(owned.matches(after.state)&&before.current_revision==after.current_revision&&
    before.status.nodes==after.status.nodes&&before.status.edges==after.status.edges);no_fanout(r.work);
}

void binding_and_counter(const char* path,bool every) {
  memory_budget main{64*mib};error e{};
  {
    auto o=options();o.aggregate_bytes=184*mib;larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    CHECK(larch3::automatic_drift_options{}.mode==mode::walk_fanout);auto p=operation(every);state cursor{};chunk r{};
    auto invalid=p;invalid.drift.mode=mode(255);cheap(w,main,h,12,invalid,cursor,r,e);CHECK(r.problem==errc::invalid_graph);
    // Drift does not relax the canonical ALL K0 profile.
    invalid=p;invalid.rounds.move_policy=larch3::automatic_move_policy::all_profitable;
    invalid.rounds.radii.scoring.parsimony_coefficient=1;invalid.rounds.radii.scoring.delta_ceiling=-1;
    invalid.rounds.radii.scoring.max_moves=1;cheap(w,main,h,12,invalid,cursor,r,e);CHECK(r.problem==errc::invalid_graph);
    REQUIRE(w.collect_merger_auto_chunk(h,12,1,p,cursor,r,e));CHECK(cursor.progress.next_iteration==1);no_fanout(r.work);
    // Isolate mode equality; changing active walk fields too could mask its omission.
    auto corrupted=cursor;corrupted.operation.drift.mode=mode::walk_fanout;cheap(w,main,h,12,p,corrupted,r,e);
    CHECK(r.problem==errc::invalid_graph);
    const uint64_t emitted=every?2:1,bound=2+emitted;
    auto near=cursor;near.progress.public_add_attempts=__UINT64_MAX__-(bound-1);
    cheap(w,main,h,12,p,near,r,e);CHECK(r.problem==errc::overflow);
    near=cursor;near.progress.public_add_attempts=__UINT64_MAX__-bound;
    // Inactive fanout values may change on resume; they neither bind nor reserve.
    p.drift.fanout={0,0,__UINT64_MAX__,radius_spr_collect_acceptance::nonworsening,
      radius_spr_collect_mode::all_profitable,working_fitch_scoring::affected_ancestors};
    p.drift.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;
    REQUIRE(w.collect_merger_auto_chunk(h,12,1,p,near,r,e));const auto& t=r.work.attempts[0][0];
    CHECK(r.admitted&&r.completed&&r.run_completed&&r.after.patience_triggered&&r.after.next_iteration==2&&
      r.after.public_add_attempts==__UINT64_MAX__-1&&t.completed&&t.public_add_attempts==emitted&&
      !t.baseline_added&&!t.alternatives_added&&t.endpoint_added==uint64_t(!every)&&t.checkpoint_added==(every?2u:0u));
    no_fanout(r.work);
  }
  CHECK(!main.current());
}

void all_counter_boundary(const char* path) {
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();
    auto& n=p.rounds;n.move_policy=larch3::automatic_move_policy::all_profitable;n.selection.pair_cap=16;
    n.radii.scoring.parsimony_coefficient=1;n.radii.scoring.delta_ceiling=-1;n.radii.scoring.max_moves=0;
    state cursor{};chunk r{};REQUIRE(w.collect_merger_auto_chunk(h,12,1,p,cursor,r,e));
    // Synthetic counter boundary: normal (CAP16+1) plus one pure endpoint, without a baseline or K.
    auto near=cursor;near.progress.public_add_attempts=__UINT64_MAX__-17;
    cheap(w,main,h,12,p,near,r,e);CHECK(r.problem==errc::overflow);
    near=cursor;near.progress.public_add_attempts=__UINT64_MAX__-18;
    REQUIRE(w.collect_merger_auto_chunk(h,12,1,p,near,r,e));const auto& t=r.work.attempts[0][0];
    CHECK(r.admitted&&r.completed&&r.after.patience_triggered&&r.after.next_iteration==2&&
      r.after.public_add_attempts==__UINT64_MAX__-16&&r.work.public_add_attempts==2&&
      !r.work.rounds.last.last.common.phase.max_moves&&t.completed&&t.endpoint_added==1&&
      t.public_add_attempts==1&&!t.baseline_added&&!t.alternatives_added);no_fanout(r.work);
  }
  CHECK(!main.current());
}

void admission(const char* path,unsigned variant) {
  auto o=options();o.score_bytes=64*mib;o.aggregate_bytes=184*mib-uint64_t(variant==0);
  auto n=normal();auto d=policy();d.fanout={2,16,1};d.fanout.scoring=working_fitch_scoring::affected_ancestors;
  d.fanout_radius=larch3::fanout_radius_policy::fixed;if(variant==2)d.mode=mode::walk_fanout;
  const uint64_t expected=(variant==2?216u:184u)*mib;memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));const auto before=observe(main);
    report r{};const bool good=variant==1;
    CHECK(w.collect_merger_auto_rounds(h,12,1,n,d,r,e)==good&&r.reserved_bytes==expected&&main.current()==before.current);
    if(!good)CHECK(e.code==errc::resource_limit&&!r.rounds.initial.snapshot.attempted&&!r.public_add_attempts&&same(before,observe(main)));
    else {
      const auto& t=r.attempts[1][0];CHECK(r.completed_drifts==1&&t.completed&&t.reserved_bytes==152*mib&&
        t.public_add_attempts==1&&!t.baseline_added&&t.endpoint_added==1&&!t.alternatives_added&&r.public_add_attempts==3);
      no_fanout(r);
    }
  }
  CHECK(!main.current());
}
void active_walk_score(const char* path) {
  auto o=options();o.radius_scoring=working_fitch_scoring::affected_ancestors;memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));state cursor{};chunk r{};
    cheap(w,main,h,12,operation(),cursor,r,e);CHECK(r.problem==errc::resource_limit);
  }
  CHECK(!main.current());
}

void full_window(const char* path) {
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();
    p.drift.max_attempts=2;p.rounds.max_iterations=3;state cursor{};chunk r{};
    // TOTAL3*(STAGES1+ATTEMPTS2)*COUNT1 reserves nine IDs, even without fanout.
    cheap(w,main,h,__UINT64_MAX__-7,p,cursor,r,e);CHECK(r.problem==errc::overflow);
    REQUIRE(w.collect_merger_auto_chunk(h,__UINT64_MAX__-8,1,p,cursor,r,e));
    CHECK(r.work.attempted_drifts==2&&r.work.completed_drifts==2&&r.work.attempted_per_trigger[1]==2&&
      r.work.attempts[1][0].start==__UINT64_MAX__-3&&r.work.attempts[1][1].start==__UINT64_MAX__-2&&
      cursor.progress.patience_triggered&&cursor.progress.next_iteration==2);no_fanout(r.work);
  }
  CHECK(!main.current());
}

void blocked_no_add(const char* path) {
  memory_budget control_memory{64*mib},main{64*mib},scratch{16*mib};error e{};
  {
    larch3::workspace control{control_memory,options()},pure{main,options()};larch3::merger_handle x{},h{};
    REQUIRE(open(control,path,x,e)&&open(pure,path,h,e));larch3::resident_merger_auto_rounds_report baseline{};
    REQUIRE(control.collect_merger_auto_rounds(x,8,1,normal(2),baseline,e));
    auto d=policy();d.walk={3,64,1,2718,1,0};report r{};
    REQUIRE(pure.collect_merger_auto_rounds(h,8,1,normal(),d,r,e));const auto& t=r.attempts[1][0];const auto& row=r.last[0];
    CHECK(r.rounds.completed_iterations==2&&r.rounds.public_add_attempts==2&&r.public_add_attempts==2&&
      r.attempted_drifts==1&&r.completed_drifts==1&&t.start==12&&t.completed&&t.entry_observed&&t.post_observed&&
      t.entry_objective==2&&t.post_objective==2&&!t.public_add_attempts&&!t.baseline_added&&!t.endpoint_added&&
      !t.checkpoint_added&&!t.alternatives_added&&!t.escaped&&row.id==12&&row.status==sampling_job_status::succeeded&&
      row.score_known&&row.initial_score==2&&row.score==2&&row.ua_score==1&&!row.accepted_steps&&row.budget_blocked&&
      row.rng_draws==1&&row.final_rng_state==5102300842184318010ULL&&row.last.chosen_index==17&&row.last.src==5&&row.last.dst==7);
    CHECK(r.rounds.merge.graphs_added==3&&r.rounds.merge.add_calls==3&&!r.rounds.merge.add_failures&&
      r.rounds.merge.source_nodes==30&&r.rounds.merge.source_edges==27&&r.rounds.status.nodes==10&&r.rounds.status.edges==9&&
      r.rounds.merge.graphs_added==baseline.merge.graphs_added&&r.rounds.merge.add_calls==baseline.merge.add_calls&&
      r.rounds.merge.source_nodes==baseline.merge.source_nodes&&r.rounds.merge.source_edges==baseline.merge.source_edges);
    no_fanout(r);status before{},after{};REQUIRE(control.inspect_merger_automatic(x,before,e)&&pure.inspect_merger_automatic(h,after,e));
    CHECK(before.current_revision==after.current_revision);
    larch3::object_handle a{},b{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(control.publish_merger_prepared("control",x,a,pub,e)&&pure.publish_merger_prepared("pure",h,b,pub,e));
    const auto* ga=control.graph_view(a,e);const auto* gb=pure.graph_view(b,e);REQUIRE(ga&&gb);
    CHECK(larch3_test::same_graph(*ga,*gb)&&ga->mutations.size()==2&&gb->mutations.size()==2&&
      validate_semantics(*gb,{.memory=&scratch},e)&&validate_semantics_dense(*gb,{.memory=&scratch},e));
    fitch_test::frozen frozen{*gb};larch3::resident_merger_retire_report retired{};
    REQUIRE(pure.retire_merger(h,retired,e));CHECK(frozen.unchanged(*gb));
  }
  CHECK(!control_memory.current()&&!main.current()&&!scratch.current());
}

bool constant_payload(const graph& g,memory_budget& scratch,error& e) {
  uint64_t leaves{},names{};
  for(uint64_t n=0;n<g.nodes.size();++n) {
    for(int32_t site=1;site<=3;++site)if(fitch_test::base(g,n,site)!=(n==g.root?0:(site==1?1:0)))return false;
    if(g.nodes[n].kind==node_kind::leaf) { const auto name=fc::name(g,n);if(name<'a'||name>'c'||(names&(uint64_t{1}<<(name-'a'))))return false;
      names|=uint64_t{1}<<(name-'a');++leaves; }
  }
  return leaves==3&&names==7&&validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);
}
void late_probe_prefix(const char* path,bool every) {
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation(every);
    p.drift.objective_source_bytes=1;chunk r{};REQUIRE(w.begin_merger_automatic(h,12,p,r,e));
    const auto live=main.current(),held=w.reserved_bytes();const uint64_t emitted=every?2:1;
    CHECK(!w.step_merger_automatic(h,1,r,e)&&r.admitted&&e.code==errc::resource_limit&&
      r.after.failed&&r.after.terminal&&r.after.next_iteration==2&&r.after.public_add_attempts==2+emitted&&
      r.work.public_add_attempts==1+emitted&&r.work.rounds.completed_iterations==1&&main.current()==live&&w.reserved_bytes()==held);
    const auto& t=r.work.attempts[0][0];const auto& row=r.work.last[0];
    CHECK(t.attempted&&t.iteration==1&&t.start==16&&t.walk_completed&&!t.completed&&t.entry_observed&&!t.post_observed&&
      t.entry_objective==1&&!t.baseline_added&&!t.alternatives_added&&t.public_add_attempts==emitted&&
      t.endpoint_added==uint64_t(!every)&&t.checkpoint_added==(every?2u:0u)&&row.accepted_steps==emitted&&
      row.endpoint_added==uint64_t(!every)&&row.checkpoint_added==(every?2u:0u)&&
      r.work.objective.snapshot.attempted&&!r.work.objective.snapshot.complete&&
      r.work.rounds.merge.graphs_added==3+emitted&&r.work.rounds.merge.add_calls==3+emitted&&
      !r.work.rounds.merge.add_failures&&r.work.rounds.status.phase==larch3::merger_phase::ready);no_fanout(r.work);
    status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.state.progress.failed);
    larch3::object_handle prefix{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prefix",h,prefix,pub,e));const auto* g=w.graph_view(prefix,e);REQUIRE(g);
    CHECK(constant_payload(*g,scratch,e));fitch_test::frozen frozen{*g};
    p.drift.objective_source_bytes=16*mib;REQUIRE(w.begin_merger_automatic(h,12,p,r,e));
    CHECK(r.after.next_iteration==1&&!r.after.failed&&frozen.unchanged(*g));no_fanout(r.work);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(frozen.unchanged(*g));
  }
  CHECK(!main.current()&&!scratch.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-walk-only-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i) {
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(i?dt::six():constant(),g,{.memory=&source},e)||!save_native(g,paths[i],writer,e))return 1;
  }
  binding_and_counter(paths[0],false);binding_and_counter(paths[0],true);all_counter_boundary(paths[0]);
  for(unsigned variant=0;variant<3;++variant)admission(paths[0],variant);
  active_walk_score(paths[0]);full_window(paths[0]);blocked_no_add(paths[1]);
  late_probe_prefix(paths[0],false);late_probe_prefix(paths[0],true);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("walk-only drift guards pass: mode binding, inactive fanout, exact admission/counter windows, zero native drift additions and accepted-only durable prefixes");
  return failures?1:0;
}
