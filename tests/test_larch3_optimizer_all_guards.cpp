#include "collect_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace ac = all_collect_test;
namespace fc = final_context_test;
namespace {
constexpr uint64_t mib = uint64_t{1} << 20;
using move_policy = larch3::automatic_move_policy;
using chunk = larch3::resident_merger_auto_chunk_report;
using state = larch3::automatic_run_state;
using status = larch3::resident_merger_optimize_status_report;
int failures{};
void check(bool value, int line) {
  if (!value) { fprintf(stderr,"automatic ALL guard at %d\n",line); ++failures; }
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
template<class T> struct saved {
  unsigned char bytes[sizeof(T)]{};
  explicit saved(const T& value) { memcpy(bytes,&value,sizeof value); }
  bool matches(const T& value) const { return !memcmp(bytes,&value,sizeof value); }
};
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) {
  return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};
}
bool same(ledger a, ledger b) {
  return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations &&
    a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak;
}
bool same_owner(const status& a, const status& b) {
  return a.current_revision==b.current_revision && a.status.phase==b.status.phase &&
    a.status.nodes==b.status.nodes && a.status.edges==b.status.edges &&
    a.status.problem==b.status.problem && a.status.problem_offset==b.status.problem_offset &&
    a.status.retained.dirty==b.status.retained.dirty &&
    a.status.retained.intent_count==b.status.retained.intent_count;
}
larch3::workspace_options options(uint32_t workers=1) {
  larch3::workspace_options o{}; o.storage=workers==1 ? storage_backend::chain : storage_backend::cdra;
  o.workers=workers; o.max_nodes=128; o.max_edges=512; o.aggregate_bytes=512*mib;
  o.merge_bytes=32*mib; o.controller_bytes=o.output_bytes=16*mib;
  o.working_bytes=o.score_bytes=o.seed_bytes=8*mib; o.max_search_nodes=64; o.max_search_leaves=8; o.tile_sites=2;
  return o;
}
larch3::automatic_run_options operation() {
  larch3::automatic_run_options p{}; p.total_iterations=6;
  auto& n=p.rounds; n.move_policy=move_policy::all_profitable;
  n.max_iterations=1; n.patience=10; n.sample_seed=1979; n.source_bytes=n.initial_tree_bytes=16*mib;
  n.selection.iteration=7; n.selection.switch_after=100; n.selection.min_leaves=2; n.selection.max_leaves=8;
  n.selection.selection_seed=1979; n.selection.radius=2; n.selection.pair_cap=64;
  n.radii.max_stages=1; n.radii.scoring.delta_ceiling=-1; n.radii.scoring.max_moves=0;
  n.radii.scoring.query_bytes=__UINT64_MAX__; // Disabled coefficient: no QUERY owner or charge.
  return p;
}
fc::model constant() {
  fc::model m{}; m.nodes=6; for (unsigned n=1;n<6;++n) m.state[n][0]=1;
  m.name[3]='c'; m.name[4]='a'; m.name[5]='b';
  fc::add(m,0,1,0,-0.0f); fc::add(m,1,2,0,2); fc::add(m,1,3,1,3);
  fc::add(m,2,4,0,4); fc::add(m,2,5,1,5); return m;
}
bool open(larch3::workspace& w, const char* path, larch3::merger_handle& h, error& e) {
  larch3::object_handle source{}; larch3::resident_merger_begin_report began{};
  return w.load("source",path,source,e) && w.begin_merger("builder",source,h,began,e) && w.drop_graph(source,e);
}
void released(const chunk& r) {
  const auto& n=r.work.rounds; const auto& b=n.last.last; const auto& c=b.common;
  CHECK(!n.initial_source.current_bytes && !n.last.refresh_source.current_bytes && !c.controller.current_bytes &&
    !b.parallel.working.current_bytes && !b.parallel.scoring.current_bytes &&
    !b.generation.scoring.current_bytes && !b.verification.scoring.current_bytes &&
    !r.work.objective.source.current_bytes && !r.work.objective.controller.current_bytes);
  for (unsigned i=0;i<4;++i) CHECK(!n.initial_trees[i].current_bytes && !c.extracted[i].current_bytes &&
    !c.working[i].current_bytes && !c.assigned[i].current_bytes && !c.phase.jobs[i].scoring_budget.current_bytes &&
    !b.query[i].current_bytes && !b.query[i].limit_bytes && !b.query[i].allocations);
}
void unweighted(const chunk& r) {
  const auto& n=r.work.rounds; const auto& b=n.last.last;
  CHECK(!b.evaluation_complete && !b.captured && !b.partition_prefix && !b.evaluation_batches_attempted &&
    !b.evaluation_batches_verified && !b.evaluation_batches_completed && !b.queries && !b.evaluation_ns && !b.import_ns &&
    !b.evaluation_last.eligible && !b.evaluation_last.added && !b.evaluation_last.batch.started);
  for (unsigned i=0;i<4;++i) {
    CHECK(!b.evaluated[i] && !b.negative[i] && !b.selected_count[i] && !b.cost_last[i].attempted);
    for (const auto& recipe:b.selected[i]) CHECK(recipe.move.candidate_index==spr_no_id && recipe.move.src==spr_no_id &&
      recipe.move.dst==spr_no_id && recipe.move.lca==spr_no_id && !recipe.move.score && !recipe.move.ua_score &&
      !recipe.parsimony_delta && !recipe.cost && !recipe.novel_partitions);
  }
  for (uint64_t s=0;s<n.last.attempted_stages && s<64;++s) {
    const auto& t=n.last.stages[s];
    CHECK(!t.evaluated && !t.negative && !t.selected && !t.evaluation_batches && !t.novelty_queries && !t.partition_prefix);
  }
  released(r);
}
void cheap(larch3::workspace& w, memory_budget& main, larch3::merger_handle h, uint64_t start,
           uint64_t count, const larch3::automatic_run_options& p, state& cursor, chunk& r, error& e) {
  status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e));
  const saved old_cursor{cursor}; const saved old_owned{before.state};
  const auto memory=observe(main); const auto reservation=w.reserved_bytes(),objects=w.object_count();
  CHECK(!w.collect_merger_auto_chunk(h,start,count,p,cursor,r,e) && e.code!=errc::none && !r.admitted &&
    !r.work.rounds.initial.snapshot.attempted && !r.work.public_add_attempts && old_cursor.matches(cursor) &&
    same(memory,observe(main)) && w.reserved_bytes()==reservation && w.object_count()==objects);
  REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(old_owned.matches(after.state) && same_owner(before,after)); unweighted(r);
}

void validation_and_binding(const char* path) {
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    CHECK(larch3::automatic_round_options{}.move_policy==move_policy::weighted_best);
    auto p=operation(); chunk r{}; REQUIRE(w.begin_merger_automatic(h,12,p,r,e)); unweighted(r);
    for (unsigned variant=0;variant<15;++variant) {
      auto bad=p; uint64_t count=1;
      if (variant==0) count=0;
      if (variant==1) count=5;
      if (variant==2) bad.rounds.move_policy=move_policy(255);
      if (variant==3) bad.rounds.radii.scoring.parsimony_coefficient=2;
      if (variant==4) bad.rounds.radii.scoring.novelty_coefficient=1;
      if (variant==5) bad.rounds.radii.scoring.delta_ceiling=0;
      if (variant==6) bad.rounds.radii.scoring.all_scored=true;
      if (variant==7) bad.rounds.radii.scoring.max_moves=1;
      if (variant==8) bad.rounds.selection.novelty.novelty_penalty=1;
      if (variant==9) { bad.drift.enabled=true; bad.drift.max_attempts=0; }
      if (variant==10) bad.rounds.radii.scoring.scan_lanes=0;
      if (variant==11) bad.rounds.radii.scoring.scan_lanes=65;
      if (variant==12) bad.rounds.radii.max_stages=0;
      if (variant==13) bad.rounds.source_bytes=0;
      if (variant==14) bad.rounds.initial_tree_bytes=0;
      state fresh{}; cheap(w,main,h,12,count,bad,fresh,r,e);
    }
    state cursor{}; REQUIRE(w.collect_merger_auto_chunk(h,30,1,p,cursor,r,e)); unweighted(r);
    // Isolate this field: changing K too would mask an omitted policy comparison.
    auto corrupted=cursor; corrupted.operation.rounds.move_policy=move_policy::weighted_best;
    cheap(w,main,h,30,1,p,corrupted,r,e);
    // Synthetic scalar counter controls, independent of the graph science.
    auto near=cursor; near.progress.public_add_attempts=__UINT64_MAX__-64;
    cheap(w,main,h,30,1,p,near,r,e); CHECK(r.problem==errc::overflow);
    near=cursor; near.progress.public_add_attempts=__UINT64_MAX__-65;
    REQUIRE(w.collect_merger_auto_chunk(h,30,1,p,near,r,e));
    CHECK(r.admitted && r.after.public_add_attempts==__UINT64_MAX__-64 && r.after.next_iteration==2); unweighted(r);
    auto huge=p; huge.total_iterations=2; huge.rounds.radii.max_stages=2;
    state fresh{}; cheap(w,main,h,__UINT64_MAX__-6,2,huge,fresh,r,e); CHECK(r.problem==errc::overflow);
    huge=operation(); huge.rounds.selection.pair_cap=__UINT64_MAX__;
    cheap(w,main,h,12,1,huge,fresh,r,e); CHECK(r.problem==errc::overflow);
    huge=operation(); huge.total_iterations=2; huge.rounds.max_iterations=2;
    REQUIRE(w.collect_merger_auto_chunk(h,__UINT64_MAX__-7,4,huge,fresh,r,e));
    CHECK(r.after.next_iteration==2 && r.run_completed && r.work.rounds.iterations[1].start==__UINT64_MAX__-3 &&
      r.work.rounds.initial.rows[3].id==__UINT64_MAX__ &&
      r.work.rounds.last.last.common.phase.jobs[3].id==__UINT64_MAX__); unweighted(r);
  }
  CHECK(!main.current());
}

void boundary(const char* path, uint64_t count, uint64_t lanes, bool enough) {
  auto o=options(4); const auto expected=(128+56*count+(lanes>1?16*lanes:0))*mib;
  o.aggregate_bytes=expected-uint64_t(!enough); memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation();
    p.rounds.radii.scoring.scan_lanes=lanes; const auto memory=observe(main); const auto held=w.reserved_bytes();
    state cursor{}; const saved old_cursor{cursor}; chunk r{};
    CHECK(w.collect_merger_auto_chunk(h,12,count,p,cursor,r,e)==enough && r.work.reserved_bytes==expected &&
      r.work.rounds.reserved_bytes==expected && w.reserved_bytes()==held && !w.object_count());
    if (!enough) CHECK(!r.admitted && e.code==errc::resource_limit && old_cursor.matches(cursor) &&
      !r.work.rounds.initial.snapshot.attempted && !r.work.public_add_attempts && same(memory,observe(main)));
    else {
      const auto& n=r.work.rounds; const auto& b=n.last.last; const auto& c=b.common;
      CHECK(r.admitted && r.completed && n.completed_iterations==1 && n.baseline_added==count && !n.alternatives_added &&
        r.after.next_iteration==1 && r.after.public_add_attempts==count && n.initial.sampling.succeeded==count &&
        n.initial.assignment.succeeded==count && c.phase.search.started && c.phase.search.submitted==count*lanes &&
        c.phase.search.succeeded==count*lanes && !c.phase.search.failed && !c.phase.search.cancelled && main.current()==memory.current &&
        c.reserved_bytes==expected && b.parallel.lanes==(lanes>1?lanes:0));
      for (uint64_t i=0;i<count;++i) CHECK(c.phase.jobs[i].working.planned_additional_node_slots==128 &&
        c.phase.jobs[i].search_status==sampling_job_status::succeeded && !c.phase.jobs[i].search.ranked_moves &&
        c.phase.jobs[i].search.complete && !c.phase.jobs[i].search.incomplete);
      if (lanes>1) CHECK(b.parallel.attempted_scans==count && b.parallel.completed_scans==count &&
        b.parallel.submitted==count*lanes && b.parallel.succeeded==count*lanes && !b.parallel.failed && !b.parallel.cancelled &&
        b.parallel.last_batch.started && b.parallel.last_batch.submitted==lanes && b.parallel.last_batch.succeeded==lanes &&
        !b.parallel.last_batch.failed && !b.parallel.last_batch.cancelled);
      const saved old_state{cursor}; const saved old_report{r}; auto& alias=*reinterpret_cast<error*>(&cursor);
      CHECK(!w.collect_merger_auto_chunk(h,12,count,p,cursor,r,alias) && old_state.matches(cursor) && old_report.matches(r));
    }
    unweighted(r);
  }
  CHECK(!main.current());
}

void private_failure(const char* path, unsigned which) {
  auto o=options(); if (which==2) o.controller_bytes=1; memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation();
    if (which==0) p.rounds.source_bytes=1;
    if (which==1) p.rounds.initial_tree_bytes=1;
    const auto live=main.current(),held=w.reserved_bytes(); chunk r{};
    CHECK(!w.begin_merger_automatic(h,12,p,r,e) && r.admitted && !r.completed && e.code==errc::resource_limit &&
      !r.work.public_add_attempts && !r.work.rounds.completed_iterations && !r.work.rounds.objective_observed &&
      main.current()==live && w.reserved_bytes()==held);
    status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e));
    CHECK(before.initialized && before.ready && before.usable && !before.stale && before.state.progress.failed &&
      before.state.progress.terminal && !before.state.progress.next_iteration && before.state.progress.attempted_iterations==1);
    if (which==0) CHECK(r.work.rounds.initial.snapshot.attempted && !r.work.rounds.initial.snapshot.complete);
    if (which==1) CHECK(r.work.rounds.initial.snapshot.complete && r.work.rounds.initial.preparation.prepared &&
      r.work.rounds.initial.sampling.submitted==1 && !r.work.rounds.initial.complete);
    unweighted(r); const saved cursor{before.state}; const auto memory=observe(main);
    CHECK(!w.step_merger_automatic(h,1,r,e) && !r.admitted && same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(cursor.matches(after.state) && same_owner(before,after));
    if (which<2) { p=operation(); REQUIRE(w.begin_merger_automatic(h,12,p,r,e)); CHECK(r.after.next_iteration==1 && !r.after.failed); unweighted(r); }
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e));
  }
  CHECK(!main.current());
}

void cancellation(const char* path, bool begun) {
  ogi::stop_source stop{}; auto o=options(4); o.cancellation=stop.get_token(); memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation(); chunk r{};
    if (begun) REQUIRE(w.begin_merger_automatic(h,12,p,r,e));
    status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e)); const saved cursor{before.state};
    const auto memory=observe(main); const auto held=w.reserved_bytes(); REQUIRE(stop.request_stop());
    CHECK(!(begun?w.step_merger_automatic(h,2,r,e):w.begin_merger_automatic(h,12,p,r,e)) &&
      !r.admitted && r.cancelled && !r.work.rounds.initial.snapshot.attempted && !r.work.public_add_attempts &&
      same(memory,observe(main)) && w.reserved_bytes()==held);
    REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(cursor.matches(after.state) && same_owner(before,after)); unweighted(r);
  }
  CHECK(!main.current());
}

void lifecycle_and_aliases(const char* path) {
  memory_budget main{64*mib},scratch{16*mib}; error e{};
  {
    larch3::workspace w{main,options(4)}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e)); auto p=operation();
    p.total_iterations=4; p.rounds.max_iterations=0; p.rounds.radii.scoring.scan_lanes=0; chunk r{};
    larch3::object_handle held[16]{};
    for (unsigned i=0;i<16;++i) { char name[24]{}; snprintf(name,sizeof name,"held%u",i); REQUIRE(w.load(name,path,held[i],e)); }
    const auto live=main.current(),reservation=w.reserved_bytes();
    REQUIRE(w.begin_merger_automatic(h,12,p,r,e));
    CHECK(r.operation.rounds.move_policy==move_policy::all_profitable && r.operation.rounds.max_iterations==1 &&
      r.operation.rounds.radii.scoring.scan_lanes==4 && r.after.next_iteration==1 && w.object_count()==16 &&
      main.current()==live && w.reserved_bytes()==reservation); unweighted(r);
    REQUIRE(w.begin_merger_automatic(h,12,r.operation,r,e)); CHECK(r.first_iteration==0 && r.after.next_iteration==1); unweighted(r);
    const saved report_before{r}; auto& alias=*reinterpret_cast<error*>(&r);
    CHECK(!w.begin_merger_automatic(h,12,p,r,alias) && report_before.matches(r));
    CHECK(!w.step_merger_automatic(h,1,r,alias) && report_before.matches(r));
    for (auto x:held) REQUIRE(w.drop_graph(x,e));
    larch3::object_handle publication{}; larch3::resident_merger_prepared_publish_report pub{};
    status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e)); const saved cursor{before.state};
    const saved status_before{before}; auto& status_alias=*reinterpret_cast<error*>(&before);
    CHECK(!w.inspect_merger_automatic(h,before,status_alias) && status_before.matches(before));
    REQUIRE(w.publish_merger_prepared("survivor",h,publication,pub,e) && w.inspect_merger_automatic(h,after,e));
    CHECK(cursor.matches(after.state) && same_owner(before,after) && !after.stale);
    const auto* g=w.graph_view(publication,e); REQUIRE(g); fitch_test::frozen frozen{*g};
    REQUIRE(w.step_merger_automatic(h,3,r,e)); CHECK(r.after.next_iteration==4 && r.run_completed &&
      r.after.iteration_limit_reached && !r.after.failed && r.after.public_add_attempts==4); unweighted(r);
    REQUIRE(w.inspect_merger_automatic(h,before,e)); const saved terminal{before.state}; const auto memory=observe(main);
    CHECK(!w.step_merger_automatic(h,1,r,e) && !r.admitted && same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(terminal.matches(after.state));
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e));
    larch3::merger_handle fresh{}; REQUIRE(open(w,path,fresh,e));
    CHECK(fresh.owner==h.owner && fresh.generation!=h.generation && frozen.unchanged(*g));
    REQUIRE(w.inspect_merger_automatic(fresh,after,e)); CHECK(!after.initialized && after.ready && after.usable);
    CHECK(!w.inspect_merger_automatic(h,before,e));
    REQUIRE(w.begin_merger_automatic(fresh,12,r.operation,r,e)); CHECK(r.after.next_iteration==1); unweighted(r);
    CHECK(frozen.unchanged(*g) && validate_semantics(*g,{.memory=&scratch},e));
  }
  CHECK(!main.current() && !scratch.current());
}

ac::projection r2_prefix() {
  auto p=ac::prefix(0); for (auto a:ac::alternatives[0]) p.add(a);
  for (auto a:ac::alternatives[4]) p.add(a); p.finish(); return p;
}
void scan_prefix_and_restart(const char* path, uint32_t workers, bool later) {
  memory_budget main{64*mib},scratch{16*mib}; error e{};
  {
    larch3::workspace w{main,options(workers)}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{}; larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e)); const auto* old=w.graph_view(prior,e); REQUIRE(old);
    fitch_test::frozen frozen{*old}; auto p=operation(); p.rounds.radii.scoring.scan_lanes=workers;
    p.rounds.selection.pair_cap=later?20:19; p.rounds.radii.max_stages=later?2:1; chunk r{}; state cursor{};
    const auto live=main.current(),held=w.reserved_bytes();
    CHECK(!w.collect_merger_auto_chunk(h,12,1,p,cursor,r,e) && r.admitted && !r.completed &&
      cursor.progress.failed && cursor.progress.terminal && !cursor.progress.next_iteration &&
      !r.work.rounds.objective_observed && !r.work.rounds.completed_iterations &&
      r.work.rounds.initial.complete && r.work.rounds.iterations[0].collector_entered &&
      r.work.rounds.last.completed_stages==uint64_t(later) && r.work.rounds.last.attempted_stages==1+uint64_t(later) &&
      r.work.rounds.baseline_added==uint64_t(later) && r.work.rounds.alternatives_added==(later?2u:0u) &&
      r.work.public_add_attempts==(later?3u:0u) &&
      !r.work.rounds.last.last.common.replay_batches_attempted &&
      r.work.rounds.status.phase==larch3::merger_phase::ready && frozen.unchanged(*old) &&
      main.current()==live && w.reserved_bytes()==held); unweighted(r);
    const auto& details=r.work.rounds.last.last; const auto& c=details.common; const auto& row=c.phase.jobs[0];
    CHECK(row.status==sampling_job_status::failed && row.search_status==sampling_job_status::failed &&
      row.search.incomplete && !row.search.complete && !row.search.ranked_moves && !c.phase.search.succeeded &&
      !c.phase.search.cancelled && c.phase.search.started==(workers==1) &&
      c.phase.search.submitted==uint64_t(workers==1) && c.phase.search.failed==uint64_t(workers==1));
    // A parallel cap failure exits during coordinator enumeration, before any lane task is submitted.
    if (workers>1) CHECK(details.parallel.attempted_scans==1+uint64_t(later) &&
      details.parallel.completed_scans==uint64_t(later) && details.parallel.submitted==workers*uint64_t(later) &&
      details.parallel.succeeded==workers*uint64_t(later) && !details.parallel.failed && !details.parallel.cancelled &&
      !details.parallel.last_batch.started && !details.parallel.last_batch.submitted && !details.parallel.last_batch.succeeded &&
      !details.parallel.last_batch.failed && !details.parallel.last_batch.cancelled && details.parallel.last.scan.incomplete);
    auto wanted=later?r2_prefix():ac::projection{};
    if(!later){for(auto edge:ac::base)wanted.add(edge);wanted.finish();}
    CHECK(wanted.nodes==(later?17u:11u) && wanted.count==(later?26u:12u) && wanted.mutations==(later?18u:11u));
    larch3::object_handle prefix{}; REQUIRE(w.publish_merger_prepared("prefix",h,prefix,pub,e));
    const auto* g=w.graph_view(prefix,e); REQUIRE(g); CHECK(ac::science(*g,wanted)); fitch_test::frozen accepted{*g};
    // A failed scan leaves READY. A new run samples its durable CURRENT prefix.
    p=operation(); REQUIRE(w.begin_merger_automatic(h,30,p,r,e));
    CHECK(r.after.next_iteration==1 && !r.after.failed && r.work.rounds.initial.preparation.minimum_mutations==(later?3u:5u));
    unweighted(r); CHECK(frozen.unchanged(*old) && accepted.unchanged(*g));
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e));
    CHECK(frozen.unchanged(*old) && accepted.unchanged(*g) && validate_semantics(*g,{.memory=&scratch},e));
  }
  CHECK(!main.current() && !scratch.current());
}

void refresh_prefix(const char* path) {
  memory_budget main{64*mib},scratch{16*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    auto p=operation(); p.rounds.radii.max_stages=2; p.rounds.radii.refresh_whole=true;
    p.rounds.radii.refresh_seed=1979; p.rounds.radii.refresh_source_bytes=1; chunk r{};
    CHECK(!w.begin_merger_automatic(h,12,p,r,e) && r.admitted && e.code==errc::resource_limit &&
      r.after.failed && r.after.terminal && !r.after.next_iteration && !r.after.objective_observed &&
      r.work.rounds.last.completed_stages==1 && r.work.rounds.baseline_added==1 && r.work.rounds.alternatives_added==2 &&
      r.work.public_add_attempts==3 && r.work.rounds.last.refresh_attempts==1 && !r.work.rounds.last.refresh_completed &&
      r.work.rounds.last.last_refresh.snapshot.attempted && !r.work.rounds.last.last_refresh.snapshot.complete &&
      r.work.rounds.status.phase==larch3::merger_phase::ready); unweighted(r);
    larch3::object_handle output{}; larch3::resident_merger_prepared_publish_report pub{};
    larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("prefix",h,output,pub,e) && w.retire_merger(h,retired,e));
    const auto* g=w.graph_view(output,e); REQUIRE(g);
    CHECK(ac::science(*g,r2_prefix()) && validate_semantics(*g,{.memory=&scratch},e));
  }
  CHECK(!main.current() && !scratch.current());
}

void native_poison(const char* path, uint32_t workers) {
  auto o=options(workers); o.max_nodes=14; memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{}; larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e)); const auto* old=w.graph_view(prior,e); REQUIRE(old);
    fitch_test::frozen frozen{*old}; auto p=operation(); chunk r{};
    CHECK(!w.begin_merger_automatic(h,12,p,r,e) && r.admitted && !r.completed && r.after.failed && r.after.terminal &&
      !r.after.next_iteration && !r.after.objective_observed && !r.work.rounds.baseline_added &&
      r.work.rounds.alternatives_added==2 && r.work.public_add_attempts==3 &&
      r.work.rounds.status.phase==larch3::merger_phase::failed && r.work.rounds.merge.graphs_added==3 &&
      r.work.rounds.merge.add_calls==4 && r.work.rounds.merge.add_failures==1);
    const auto& c=r.work.rounds.last.last.common; const auto& row=c.last.jobs[0];
    CHECK(c.phase.search.started && c.phase.search.submitted==workers && c.phase.search.succeeded==workers &&
      !c.phase.search.failed && !c.phase.search.cancelled && c.phase.jobs[0].search_status==sampling_job_status::succeeded &&
      c.phase.jobs[0].search.complete && !c.phase.jobs[0].search.incomplete && c.phase.jobs[0].search.ranked_moves==2 &&
      c.replay_batches_attempted==2 && c.replay_batches_verified==2 && c.replay_batches_completed==2 &&
      c.last.rank==1 && c.last.added==1 && row.begun && row.rolled_back && row.selected.candidate_index==15 &&
      row.assignment.verified && row.assignment.add_attempted && row.assignment.added &&
      c.baseline[0].verified && c.baseline[0].add_attempted && !c.baseline[0].added && c.baseline[0].problem==errc::resource_limit && frozen.unchanged(*old)); unweighted(r);
    status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e)); const saved cursor{before.state};
    const auto memory=observe(main);
    CHECK(!w.begin_merger_automatic(h,12,p,r,e) && !r.admitted && same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(cursor.matches(after.state) && same_owner(before,after));
    larch3::object_handle absent{}; larch3::resident_merger_publish_report denied{};
    CHECK(!w.publish_merger("never",h,absent,denied,e) && !absent.owner);
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e)); CHECK(frozen.unchanged(*old));
    larch3::merger_handle fresh{}; REQUIRE(open(w,path,fresh,e)); CHECK(fresh.generation!=h.generation && frozen.unchanged(*old));
  }
  CHECK(!main.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-optimizer-all-guards-XXXXXX"; if (!mkdtemp(directory)) return 1;
  char paths[2][512]{};
  for (unsigned i=0;i<2;++i) {
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);
    memory_budget source{32*mib},writer{8*mib}; graph g{}; error e{};
    if (!(i?ac::ct::emit(g,{.memory=&source},e):fc::emit(constant(),g,{.memory=&source},e)) ||
        !save_native(g,paths[i],writer,e)) { fprintf(stderr,"ALL guard fixture: %s\n",e.message); return 1; }
  }
  validation_and_binding(paths[0]);
  constexpr uint64_t counts[]{1,4},lanes[]{1,4};
  for (auto count:counts) for (auto lane:lanes) {
    boundary(paths[0],count,lane,false); boundary(paths[0],count,lane,true);
  }
  for (unsigned which=0;which<3;++which) private_failure(paths[0],which);
  cancellation(paths[0],false); cancellation(paths[0],true); lifecycle_and_aliases(paths[0]);
  constexpr uint32_t workers[]{1,4};
  for (auto worker:workers) {
    scan_prefix_and_restart(paths[1],worker,false); scan_prefix_and_restart(paths[1],worker,true); native_poison(paths[1],worker);
  }
  refresh_prefix(paths[1]);
  for (auto path:paths) CHECK(!unlink(path)); CHECK(!rmdir(directory));
  if (!failures) puts("automatic ALL guards pass: canonical policy/binding, cap-sized admission, exact budgets, cancellation, retired owners, durable scan/refresh prefixes and native poison");
  return failures?1:0;
}
