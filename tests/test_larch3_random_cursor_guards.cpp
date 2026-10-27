#include "collect_all_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace fc=final_context_test;
namespace ac=all_collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using operation=larch3::random_run_options;
using state=larch3::random_run_state;
using chunk=larch3::resident_merger_random_chunk_report;
using status=larch3::resident_merger_random_status_report;
int failures{};
void check(bool good,int line) { if(!good) { fprintf(stderr,"random cursor guard at %d\n",line); ++failures; } }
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
  larch3::workspace_options o{};o.storage=storage_backend::chain;o.workers=1;o.aggregate_bytes=512*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=0;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}
operation normal() {
  operation p{};p.rounds.sample_seed=p.rounds.move_seed=1979;p.rounds.source_bytes=p.rounds.tree_bytes=16*mib;
  p.rounds.max_alternatives=p.rounds.total_attempts=1;return p;
}
fc::model two_leaf() {
  fc::model m{};m.nodes=4;for(unsigned n=1;n<4;++n)m.state[n][0]=1;m.name[2]='a';m.name[3]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e) {
  larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);
}
bool same_owner(const status& a,const status& b) {
  return a.current_revision==b.current_revision&&a.status.phase==b.status.phase&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges&&
    a.status.problem==b.status.problem&&a.status.problem_offset==b.status.problem_offset&&
    a.status.retained.dirty==b.status.retained.dirty&&a.status.retained.intent_count==b.status.retained.intent_count;
}
void retired(const chunk& r) {
  const auto& x=r.work.last;CHECK(!x.source.current_bytes&&!x.tree.current_bytes&&!x.working.current_bytes&&!x.assigned.current_bytes&&
    !x.controller.current_bytes&&!x.verification.scoring.current_bytes&&!x.generation.scoring.current_bytes);
}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t start,
           const operation& p,state& cursor,chunk& r,error& e) {
  status before{},after{};REQUIRE(w.inspect_merger_random(h,before,e));const saved old{cursor};const saved owned{before.state};
  const auto memory=observe(main);const auto reserved=w.reserved_bytes(),objects=w.object_count();
  CHECK(!w.collect_merger_random_chunk(h,start,p,cursor,r,e)&&!r.admitted&&!r.work.admitted&&!r.work.public_add_attempts&&
    !r.work.last.initial.snapshot.attempted&&old.matches(cursor)&&same(memory,observe(main))&&w.reserved_bytes()==reserved&&w.object_count()==objects);
  REQUIRE(w.inspect_merger_random(h,after,e));CHECK(owned.matches(after.state)&&same_owner(before,after));retired(r);
}
void full_windows_and_binding(const char* path) {
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=normal();chunk r{};state cursor{};
    CHECK(operation{}.total_iterations==10&&!operation{}.rounds.patience&&operation{}.rounds.max_iterations==1&&
      larch3::random_round_options{}.patience==1);
    auto bad=p;bad.total_iterations=0;cheap(w,main,h,12,bad,cursor,r,e);CHECK(r.problem==errc::resource_limit);
    constexpr uint64_t invalid_caps[]{0,5};
    for(auto cap:invalid_caps) { bad=p;bad.rounds.max_iterations=cap;cheap(w,main,h,12,bad,cursor,r,e);CHECK(r.problem==errc::resource_limit); }
    bad=p;bad.total_iterations=__UINT64_MAX__/2+1;cheap(w,main,h,0,bad,cursor,r,e);CHECK(r.problem==errc::overflow);
    bad=p;bad.total_iterations=__UINT64_MAX__/100+1;bad.rounds.total_attempts=100;
    cheap(w,main,h,0,bad,cursor,r,e);CHECK(r.problem==errc::overflow); // ID stride2 fits; full attempted-pair window does not.
    bad=p;bad.total_iterations=6;cheap(w,main,h,__UINT64_MAX__-10,bad,cursor,r,e);CHECK(r.problem==errc::overflow);
    REQUIRE(w.collect_merger_random_chunk(h,__UINT64_MAX__-11,bad,cursor,r,e));
    CHECK(r.admitted&&r.after.next_iteration==1&&r.work.iterations[0].sample_id==__UINT64_MAX__-11&&!r.run_completed);retired(r);
    auto positive=p;positive.rounds.patience=__UINT64_MAX__;state patient{};
    REQUIRE(w.collect_merger_random_chunk(h,12,positive,patient,r,e));CHECK(!r.after.terminal&&!r.after.patience_triggered);retired(r);
    // A separate state starts at a new fixed logical window on the current owner.
    cursor={};p.total_iterations=10;REQUIRE(w.collect_merger_random_chunk(h,12,p,cursor,r,e));
    CHECK(r.after.next_iteration==1&&r.after.attempted_pairs==1&&r.after.public_add_attempts==1&&r.after.rng_draws==2);
    for(unsigned variant=0;variant<12;++variant) { bad=p;uint64_t start=12;
      if(variant==0)++bad.rounds.sample_seed;if(variant==1)++bad.rounds.move_seed;
      if(variant==2)bad.rounds.max_alternatives=2;if(variant==3)bad.rounds.total_attempts=2;
      if(variant==4)bad.rounds.patience=1;if(variant==5)bad.rounds.source_bytes=32*mib;if(variant==6)bad.rounds.tree_bytes=32*mib;
      if(variant==7)bad.rounds.sampling_policy=minimum_sampling_policy::full_minimum_trees;
      if(variant==8)bad.rounds.sampling_domain=tree_sampling_domain::all_local;
      if(variant==9)bad.rounds.root_policy=mutation_record_root_policy::exclude_ua;
      if(variant==10)bad.total_iterations=11;if(variant==11)start=13;
      cheap(w,main,h,start,bad,cursor,r,e);CHECK(r.problem==errc::invalid_graph);
    }
    auto corrupted=cursor;++corrupted.merger.generation;cheap(w,main,h,12,p,corrupted,r,e);CHECK(r.problem==errc::invalid_graph);
    corrupted=cursor;corrupted.progress.terminal=true;cheap(w,main,h,12,p,corrupted,r,e);CHECK(r.problem==errc::invalid_graph);
    corrupted=cursor;corrupted.progress.rejected_pairs=0;cheap(w,main,h,12,p,corrupted,r,e);CHECK(r.problem==errc::invalid_graph);
    const auto prior=cursor.progress;p.rounds.max_iterations=4;
    REQUIRE(w.collect_merger_random_chunk(h,12,p,cursor,r,e));
    CHECK(r.resumed_previous&&r.first_iteration==1&&r.work.attempted_iterations==4&&r.work.completed_iterations==4&&
      r.before.final_rng_state==prior.final_rng_state&&r.work.initial_rng_state==prior.final_rng_state&&
      r.after.next_iteration==5&&r.after.attempted_pairs==5&&r.after.rejected_pairs==4&&r.after.generated==1&&r.after.alternatives_added==1&&r.after.public_add_attempts==6&&r.after.rng_draws==10&&
      r.after.initial_rng_state==prior.initial_rng_state&&r.after.final_rng_state==r.work.final_rng_state&&r.chunk_limit_reached&&!r.run_completed);
    retired(r);
    // Even duplicate imports advance the native revision; an external one-shot invalidates the binding.
    auto one=p.rounds;one.max_iterations=one.patience=1;larch3::resident_merger_random_rounds_report external{};
    REQUIRE(w.collect_merger_random_rounds(h,99,one,external,e));cheap(w,main,h,12,p,cursor,r,e);CHECK(r.problem==errc::invalid_graph);
  }
  CHECK(!main.current());
}
void actual_rng_carry(const char* path) {
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=normal();p.total_iterations=6;
    state cursor{};chunk r{};REQUIRE(w.collect_merger_random_chunk(h,12,p,cursor,r,e));
    // Synthetic scalar boundary; the two-leaf source makes exactly two draws per T1 call.
    cursor.progress.rng_draws=__UINT64_MAX__-2;
    REQUIRE(w.collect_merger_random_chunk(h,12,p,cursor,r,e));
    CHECK(r.work.rng_draws==2&&r.after.rng_draws==__UINT64_MAX__&&!r.after.failed&&r.after.next_iteration==2);
    cursor.progress.rng_draws=__UINT64_MAX__-1;const auto before=cursor.progress;
    CHECK(!w.collect_merger_random_chunk(h,12,p,cursor,r,e)&&r.admitted&&!r.completed&&r.problem==errc::overflow&&
      r.work.completed&&r.work.rng_draws==2&&r.work.public_add_attempts==1&&r.work.baseline_added==1&&
      r.after.failed&&r.after.terminal&&r.after.rng_draws==__UINT64_MAX__&&r.after.next_iteration==3&&
      r.after.completed_iterations==3&&r.after.public_add_attempts==before.public_add_attempts+1&&
      r.work.initial_rng_state==before.final_rng_state&&r.after.final_rng_state==r.work.final_rng_state);
    retired(r);cheap(w,main,h,12,p,cursor,r,e);CHECK(r.problem==errc::invalid_graph);
  }
  CHECK(!main.current());
}
larch3::automatic_run_options automatic() {
  larch3::automatic_run_options p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=10;
  n.source_bytes=n.initial_tree_bytes=16*mib;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;
  n.selection.selection_seed=1979;n.selection.radius=2;n.selection.pair_cap=64;n.radii.max_stages=1;n.radii.refresh_whole=true;
  n.radii.scoring.delta_ceiling=-1;n.radii.scoring.max_moves=1;n.radii.scoring.query_bytes=0;return p;
}
void owned_replacement(const char* path,bool private_failure) {
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));chunk r{};
    larch3::resident_merger_auto_chunk_report ar{};const auto ap=automatic();REQUIRE(w.begin_merger_automatic(h,12,ap,ar,e));
    larch3::resident_merger_optimize_status_report old_auto{},now_auto{};status old_random{},now_random{};
    REQUIRE(w.inspect_merger_automatic(h,old_auto,e)&&w.inspect_merger_random(h,old_random,e));
    CHECK(old_auto.initialized&&!old_random.initialized&&old_auto.state.progress.next_iteration==1);
    const saved auto_cursor{old_auto.state};const saved random_cursor{old_random.state};
    auto p=normal();auto bad=p;bad.total_iterations=0;const auto before=observe(main);const auto reserved=w.reserved_bytes();
    CHECK(!w.begin_merger_random(h,12,bad,r,e)&&!r.admitted&&r.problem==errc::resource_limit&&same(before,observe(main))&&w.reserved_bytes()==reserved);
    REQUIRE(w.inspect_merger_automatic(h,now_auto,e)&&w.inspect_merger_random(h,now_random,e));
    CHECK(auto_cursor.matches(now_auto.state)&&random_cursor.matches(now_random.state)&&same_owner(old_random,now_random));
    if(private_failure)p.rounds.source_bytes=1;else p.rounds.max_iterations=2;
    CHECK(w.begin_merger_random(h,12,p,r,e)==!private_failure&&r.admitted&&r.after.initialized&&
      r.after.failed==private_failure&&r.after.terminal==private_failure);
    REQUIRE(w.inspect_merger_automatic(h,now_auto,e)&&w.inspect_merger_random(h,now_random,e));
    CHECK(!now_auto.initialized&&now_random.initialized&&!now_random.stale&&now_random.ready&&now_random.usable);
    if(private_failure)CHECK(r.after.attempted_iterations==1&&!r.after.completed_iterations&&!r.after.next_iteration&&
      !r.after.public_add_attempts&&!r.after.rng_draws&&r.work.last.initial.snapshot.attempted&&
      !r.work.last.initial.snapshot.complete&&r.problem==errc::resource_limit);
    else CHECK(r.after.next_iteration==2&&r.after.completed_iterations==2&&r.after.public_add_attempts==2&&r.after.rng_draws==4&&r.chunk_limit_reached);
    retired(r);const saved installed{now_random.state};const auto memory=observe(main);
    CHECK(!w.step_merger_automatic(h,1,ar,e)&&!ar.admitted&&e.code==errc::invalid_graph&&same(memory,observe(main)));
    auto ab=ap;ab.rounds.source_bytes=__UINT64_MAX__;
    CHECK(!w.begin_merger_automatic(h,12,ab,ar,e)&&!ar.admitted&&e.code==errc::overflow&&same(memory,observe(main)));
    REQUIRE(w.inspect_merger_random(h,old_random,e));CHECK(installed.matches(old_random.state)&&same_owner(now_random,old_random));
    if(!private_failure) {
      ab=ap;ab.rounds.source_bytes=1;
      CHECK(!w.begin_merger_automatic(h,12,ab,ar,e)&&ar.admitted&&ar.after.failed&&ar.after.terminal&&!ar.work.public_add_attempts);
      REQUIRE(w.inspect_merger_random(h,now_random,e)&&w.inspect_merger_automatic(h,now_auto,e));
      CHECK(!now_random.initialized&&now_auto.initialized&&now_auto.state.progress.failed);
    }
    REQUIRE(w.begin_merger_automatic(h,12,ap,ar,e));
    REQUIRE(w.inspect_merger_automatic(h,now_auto,e)&&w.inspect_merger_random(h,now_random,e));
    CHECK(now_auto.initialized&&!now_random.initialized&&now_auto.state.progress.next_iteration==1);
    const saved replacement{now_auto.state};const auto after=observe(main);
    CHECK(!w.step_merger_random(h,1,r,e)&&!r.admitted&&e.code==errc::invalid_graph&&same(after,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,now_auto,e));CHECK(replacement.matches(now_auto.state));
  }
  CHECK(!main.current());
}
void cancelled_replacement(const char* path,bool random_first) {
  ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));chunk r{};
    larch3::resident_merger_auto_chunk_report ar{};auto p=normal();const auto ap=automatic();
    REQUIRE(random_first?w.begin_merger_random(h,12,p,r,e):w.begin_merger_automatic(h,12,ap,ar,e));
    status before{},after{};larch3::resident_merger_optimize_status_report a{},b{};
    REQUIRE(w.inspect_merger_random(h,before,e)&&w.inspect_merger_automatic(h,a,e));const saved cursor{before.state};const saved other{a.state};
    const auto memory=observe(main);const auto reserved=w.reserved_bytes();REQUIRE(stop.request_stop());
    if(random_first)CHECK(!w.begin_merger_automatic(h,12,ap,ar,e)&&!ar.admitted&&ar.cancelled);
    else CHECK(!w.begin_merger_random(h,12,p,r,e)&&!r.admitted&&r.cancelled);
    CHECK(same(memory,observe(main))&&w.reserved_bytes()==reserved);
    REQUIRE(w.inspect_merger_random(h,after,e)&&w.inspect_merger_automatic(h,b,e));
    CHECK(cursor.matches(after.state)&&other.matches(b.state)&&same_owner(before,after));
  }
  CHECK(!main.current());
}
void terminal_prefix(const char* path,bool poison) {
  auto o=options();if(poison)o.max_nodes=24;memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=normal();p.total_iterations=6;chunk r{};
    if(poison) { p.rounds.max_alternatives=10;p.rounds.total_attempts=100; }
    else p.total_iterations=1;
    CHECK(w.begin_merger_random(h,12,p,r,e)==!poison&&r.admitted&&r.after.initialized&&r.after.terminal&&r.after.failed==poison);
    status before{},after{};REQUIRE(w.inspect_merger_random(h,before,e));const saved cursor{before.state};
    if(poison)CHECK(r.after.attempted_iterations==1&&!r.after.completed_iterations&&!r.after.next_iteration&&
      r.after.attempted_pairs==11&&r.after.rejected_pairs==5&&r.after.generated==6&&r.after.alternatives_added==5&&
      !r.after.baseline_added&&r.after.public_add_attempts==6&&r.after.rng_draws==22&&
      r.after.initial_rng_state==15525607012204094028ULL&&r.after.final_rng_state==10170139018515497426ULL&&
      !r.work.last.baseline.add_attempted&&!r.work.last.baseline.added&&r.work.last.alternatives[5].generated&&r.work.last.alternatives[5].add_attempted&&!r.work.last.alternatives[5].added&&
      before.status.phase==larch3::merger_phase::failed&&!before.usable);
    else CHECK(r.run_completed&&r.after.iteration_limit_reached&&r.after.next_iteration==1&&r.after.completed_iterations==1&&
      !r.after.patience_triggered&&r.after.public_add_attempts==1);
    CHECK(before.initialized&&!before.stale&&before.state.progress.mutation_revision==before.current_revision);retired(r);
    const auto memory=observe(main);const auto reserved=w.reserved_bytes();
    CHECK(!w.step_merger_random(h,1,r,e)&&!r.admitted&&e.code==errc::invalid_graph&&same(memory,observe(main))&&w.reserved_bytes()==reserved);
    REQUIRE(w.inspect_merger_random(h,after,e));CHECK(cursor.matches(after.state)&&same_owner(before,after));retired(r);
  }
  CHECK(!main.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-random-cursor-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  snprintf(paths[0],sizeof paths[0],"%s/two.pb",directory);snprintf(paths[1],sizeof paths[1],"%s/choice.pb",directory);
  { memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(two_leaf(),g,{.memory=&source},e)||!save_native(g,paths[0],writer,e))return 1; }
  { memory_budget source{64*mib},writer{8*mib};graph g{};error e{};
    if(!ac::ct::emit(g,{.memory=&source},e)||!save_native(g,paths[1],writer,e))return 1; }
  full_windows_and_binding(paths[0]);actual_rng_carry(paths[0]);owned_replacement(paths[0],false);owned_replacement(paths[0],true);
  cancelled_replacement(paths[0],false);cancelled_replacement(paths[0],true);terminal_prefix(paths[0],false);terminal_prefix(paths[1],true);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("random cursor guards pass: full TOTAL bounds, fixed binding and varying cap, revision/terminal guards, and admitted owned replacement/failed prefixes");
  return failures?1:0;
}
