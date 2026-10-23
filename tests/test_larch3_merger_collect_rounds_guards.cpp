#include "larch3_science_fixture.hpp"
#include "collect_all_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace ac = all_collect_test;
namespace ct = collect_test;
namespace {
constexpr uint64_t mib = uint64_t{1} << 20;
int failures{};
void check(bool okay, int line) {
  if (!okay) { fprintf(stderr,"ALL round guard assertion at %d\n",line); ++failures; }
}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) {
  return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};
}
bool same_ledger(ledger a, ledger b) {
  return a.current==b.current && a.peak==b.peak && a.allocations==b.allocations &&
    a.copies==b.copies && a.scratch==b.scratch && a.scratch_peak==b.scratch_peak;
}
bool same_owner(const larch3::merger_stats& a, const larch3::merger_stats& b) {
  return a.handle.owner==b.handle.owner && a.handle.generation==b.handle.generation &&
    a.phase==b.phase && a.nodes==b.nodes && a.edges==b.edges && a.problem==b.problem && a.problem_offset==b.problem_offset &&
    a.retained.intent_count==b.retained.intent_count && a.retained.matched_intents==b.retained.matched_intents &&
    a.retained.reconciled_prefix_nodes==b.retained.reconciled_prefix_nodes && a.retained.dirty==b.retained.dirty &&
    a.merger.limit_bytes==b.merger.limit_bytes && a.merger.current_bytes==b.merger.current_bytes &&
    a.merger.peak_bytes==b.merger.peak_bytes && a.merger.allocations==b.merger.allocations &&
    a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes && a.merger.scratch_peak_bytes==b.merger.scratch_peak_bytes;
}
bool open_builder(larch3::workspace& w, const char* path, larch3::merger_handle& h, error& e) {
  larch3::object_handle source{}; larch3::resident_merger_begin_report began{};
  return w.load("source",path,source,e) && w.begin_merger("builder",source,h,began,e) && w.drop_graph(source,e);
}
void released(const larch3::resident_merger_collect_all_report& r) {
  CHECK(!r.source_budget.current_bytes && !r.controller.current_bytes);
  for (size_t i=0; i<r.count && i<4; ++i) CHECK(!r.working[i].current_bytes && !r.assigned[i].current_bytes);
}
void report_totals(const larch3::resident_merger_collect_rounds_report& r) {
  CHECK(r.attempted_rounds<=4 && r.completed_rounds<=r.attempted_rounds && r.caller_report_bytes==sizeof(r));
  uint64_t attempts{},baselines{},alternatives{},allocations{},copies{},elapsed{},reservation{},completed{};
  for (uint64_t i=0; i<r.attempted_rounds && i<4; ++i) {
    const auto& t=r.rounds[i];
    CHECK(t.attempted && t.round==i && t.start==r.start+i*r.count && t.objective_observed==t.completed);
    attempts+=t.public_add_attempts; baselines+=t.baseline_added; alternatives+=t.alternatives_added;
    allocations+=t.temporary_allocations; copies+=t.temporary_tracked_copy_bytes; elapsed+=t.total_ns;
    completed+=t.completed; if (t.reserved_bytes>reservation) reservation=t.reserved_bytes;
  }
  for (uint64_t i=r.attempted_rounds; i<4; ++i)
    CHECK(!r.rounds[i].attempted && !r.rounds[i].completed && !r.rounds[i].objective_observed && !r.rounds[i].public_add_attempts);
  CHECK(r.public_add_attempts==attempts && r.baseline_added==baselines && r.alternatives_added==alternatives &&
    r.temporary_allocations==allocations && r.temporary_tracked_copy_bytes==copies &&
    r.rounds_ns==elapsed && r.total_ns>=r.rounds_ns && r.reserved_bytes==reservation && r.completed_rounds==completed);
  released(r.last);
}
bool rounds(larch3::workspace& w, larch3::merger_handle h, larch3::resident_merger_collect_rounds_report& r,
            error& e, uint64_t start=12, size_t count=2, uint64_t radius=3, uint64_t cap=28,
            uint64_t limit=4, uint64_t patience=1) {
  return w.collect_merger_all_rounds(h,1979,start,count,radius,cap,limit,patience,r,e);
}

void scalar_and_owner_guards(const char* path) {
  auto o=larch3_test::options(storage_backend::chain,1); memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open_builder(w,path,h,e));
    larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(h,before,e));
    struct bad { uint64_t start; size_t count; uint64_t radius,cap,limit,patience; errc code; };
    const bad cases[]{
      {12,0,3,28,4,1,errc::resource_limit},{12,5,3,28,4,1,errc::resource_limit},
      {12,2,0,28,4,1,errc::resource_limit},{12,2,3,0,4,1,errc::resource_limit},
      {12,2,3,28,0,1,errc::resource_limit},{12,2,3,28,5,1,errc::resource_limit},
      {12,2,3,28,4,0,errc::resource_limit},{12,2,3,28,4,5,errc::resource_limit},
      // FIRST row fits: reject the complete four-round range before ANY call.
      {__UINT64_MAX__-6,2,3,28,4,1,errc::overflow},{__UINT64_MAX__,1,3,28,2,1,errc::overflow},
      {12,2,3,__UINT64_MAX__,4,1,errc::overflow},{12,2,3,uint64_t(__INT64_MAX__)/4,4,1,errc::overflow}
    };
    for (const auto& c:cases) {
      const auto saved=observe(main); const auto held=w.reserved_bytes(); larch3::resident_merger_collect_rounds_report r{};
      CHECK(!rounds(w,h,r,e,c.start,c.count,c.radius,c.cap,c.limit,c.patience) && e.code==c.code &&
        !r.attempted && !r.completed && !r.attempted_rounds && !r.completed_rounds && !r.objective_observed &&
        !r.public_add_attempts && !r.last.attempted && !r.last.initial.attempted && same_ledger(saved,observe(main)) && w.reserved_bytes()==held);
      REQUIRE(w.inspect_merger(h,after,e)); CHECK(same_owner(before,after)); report_totals(r);
    }
    larch3::resident_merger_collect_rounds_report r{}; const auto saved=observe(main);
    CHECK(!rounds(w,{h.generation+1,h.owner},r,e) && e.code==errc::invalid_graph &&
      !r.attempted_rounds && !r.public_add_attempts && same_ledger(saved,observe(main)));
    // A real staged root, not a fabricated phase flag, is not READY.
    larch3::object_handle donor{}; larch3::resident_merger_stage_report stage{};
    REQUIRE(w.load("donor",path,donor,e) && w.stage_merger(h,donor,2,stage,e) && w.drop_graph(donor,e));
    REQUIRE(w.inspect_merger(h,before,e)); CHECK(before.retained.dirty && before.phase==larch3::merger_phase::staged);
    const auto dirty=observe(main);
    CHECK(!rounds(w,h,r,e) && e.code==errc::invalid_graph && !r.attempted_rounds && !r.public_add_attempts &&
      same_ledger(dirty,observe(main)));
    REQUIRE(w.inspect_merger(h,after,e)); CHECK(same_owner(before,after));
    larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e));
    CHECK(!rounds(w,h,r,e) && !r.attempted_rounds && !r.public_add_attempts);
    larch3::workspace_snapshot inventory{};
    REQUIRE(w.list_objects(inventory,e)); CHECK(!inventory.has_merger);
    w.clear();
  }
  CHECK(!main.current());
}

void prestop(const char* path) {
  ogi::stop_source stop{}; auto o=larch3_test::options(storage_backend::chain,1); o.cancellation=stop.get_token();
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open_builder(w,path,h,e));
    larch3::merger_stats before{},after{}; REQUIRE(w.inspect_merger(h,before,e) && stop.request_stop());
    const auto saved=observe(main); larch3::resident_merger_collect_rounds_report r{};
    CHECK(!rounds(w,h,r,e) && r.cancelled && !r.attempted && !r.attempted_rounds && !r.completed_rounds &&
      !r.objective_observed && !r.public_add_attempts && !r.last.attempted && same_ledger(saved,observe(main)));
    REQUIRE(w.inspect_merger(h,after,e)); CHECK(same_owner(before,after)); report_totals(r); w.clear();
  }
  CHECK(!main.current());
}

void scan_failure_and_retry(const char* path, uint32_t workers) {
  auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);
  memory_budget main{64*mib},scratch{16*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open_builder(w,path,h,e));
    larch3::resident_merger_collect_rounds_report r{};
    CHECK(!rounds(w,h,r,e,12,2,3,27) && r.attempted && !r.completed && r.attempted_rounds==1 && !r.completed_rounds &&
      !r.objective_observed && !r.observed_pre_round_objective && !r.best_observed_objective && !r.idle_rounds &&
      !r.patience_triggered && !r.round_limit_reached && r.baseline_added==2 && !r.alternatives_added && r.public_add_attempts==2 &&
      r.last.phase.preparation.prepared && r.last.phase.preparation.minimum_mutations==5 && r.last.phase.search.failed==2 &&
      r.status.phase==larch3::merger_phase::ready && r.status.nodes==14 && r.status.edges==19 && r.merge.graphs_added==3);
    CHECK(!r.rounds[0].completed && !r.rounds[0].objective_observed && r.rounds[0].public_add_attempts==2);
    report_totals(r);
    larch3::object_handle prefix{}; larch3::resident_merger_prepared_publish_report p{};
    REQUIRE(w.publish_merger_prepared("prefix",h,prefix,p,e)); const auto* g=w.graph_view(prefix,e); REQUIRE(g);
    CHECK(g->nodes.size()==14 && g->edges.size()==19 && g->mutations.size()==15);
    fitch_test::frozen saved{*g};
    // Failed scans left verified baselines, so retry observes CURRENT4, not the
    // failed round's unobserved5. The independently owned prefix must survive.
    REQUIRE(rounds(w,h,r,e,20,1,3,28,1,1));
    CHECK(r.completed_rounds==1 && r.objective_observed && r.observed_pre_round_objective==4 &&
      !r.idle_rounds && r.round_limit_reached && !r.patience_triggered && saved.unchanged(*g));
    report_totals(r); larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e));
    CHECK(saved.unchanged(*g) && validate_semantics(*g,{.memory=&scratch},e)); w.clear();
  }
  CHECK(!main.current());
}

void poison_zero_added(const char* path, uint32_t workers) {
  auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers); o.max_nodes=14;
  memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open_builder(w,path,h,e));
    larch3::resident_merger_collect_rounds_report r{};
    CHECK(!rounds(w,h,r,e) && r.attempted_rounds==1 && !r.completed_rounds && !r.objective_observed && !r.idle_rounds &&
      r.baseline_added==2 && !r.alternatives_added && r.public_add_attempts==3 &&
      r.last.last.rank==0 && r.last.last.batch.succeeded==2 && !r.last.last.added &&
      r.last.last.jobs[0].assignment.add_attempted && !r.last.last.jobs[0].assignment.added &&
      !r.last.last.jobs[1].assignment.add_attempted && r.replay_batches_attempted==1 && r.replay_batches_verified==1 &&
      !r.replay_batches_completed && r.merge.graphs_added==3 && r.merge.add_calls==4 && r.merge.add_failures==1 &&
      r.status.phase==larch3::merger_phase::failed);
    report_totals(r); const auto poison=r.status; const auto saved=observe(main);
    CHECK(!rounds(w,h,r,e) && !r.attempted_rounds && !r.public_add_attempts && same_owner(poison,r.status) && same_ledger(saved,observe(main)));
    larch3::object_handle out{}; larch3::resident_merger_publish_report p{};
    CHECK(!w.publish_merger("never",h,out,p,e) && !out.owner); w.clear();
  }
  CHECK(!main.current());
}

void aliases_and_last_id(const char* path) {
  auto o=larch3_test::options(storage_backend::chain,1); memory_budget main{64*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open_builder(w,path,h,e));
    larch3::resident_merger_collect_rounds_report r{}; REQUIRE(rounds(w,h,r,e,12,1,1,8,1,1));
    REQUIRE(w.collect_merger_all_rounds(r.before.handle,r.sample_seed,r.start,size_t(r.count),r.radius,r.pair_cap,r.max_rounds,r.patience,r,e));
    CHECK(r.completed && r.completed_rounds==1 && r.public_add_attempts==1 && r.baseline_added==1 &&
      !r.alternatives_added && r.before.handle.owner==h.owner && r.before.handle.generation==h.generation);
    report_totals(r);
    REQUIRE(rounds(w,h,r,e,__UINT64_MAX__-7,2,1,8,4,4));
    CHECK(r.completed_rounds==4 && r.round_limit_reached && !r.patience_triggered && r.public_add_attempts==8 &&
      r.baseline_added==8 && !r.alternatives_added && r.last.phase.jobs[1].id==__UINT64_MAX__);
    for (unsigned i=0; i<4; ++i) CHECK(r.rounds[i].start==__UINT64_MAX__-7+2*i && r.rounds[i].public_add_attempts==2);
    report_totals(r);
    larch3::resident_merger_collect_all_report old{}; REQUIRE(w.collect_merger_all(h,1979,30,1,1,8,old,e));
    CHECK(old.completed && old.baseline_added==1 && !old.alternatives_added && !old.replay_batches_attempted && old.caller_report_bytes==sizeof(old));
    released(old); w.clear();
  }
  CHECK(!main.current());
}

void quota_and_fullslots(const char* path, unsigned variant) {
  auto o=larch3_test::options(storage_backend::cdra,4); o.aggregate_bytes=272*mib-(variant==0);
  if (variant==2) o.controller_bytes=1;
  memory_budget main{64*mib},scratch{16*mib}; error e{};
  {
    larch3::workspace w{main,o}; larch3::merger_handle h{}; REQUIRE(open_builder(w,path,h,e)); larch3::object_handle held[16]{};
    if (variant==1) for (unsigned i=0; i<16; ++i) {
      char name[16]{}; snprintf(name,sizeof(name),"held%u",i); REQUIRE(w.load(name,path,held[i],e));
    }
    const auto saved=observe(main); const auto reservation=w.reserved_bytes(); larch3::resident_merger_collect_rounds_report r{};
    const bool succeeded=rounds(w,h,r,e); report_totals(r);
    CHECK(w.reserved_bytes()==reservation && main.current()==saved.current);
    if (variant==0) CHECK(!succeeded && r.attempted_rounds==1 && !r.completed_rounds && !r.last.attempted &&
      !r.last.initial.attempted && !r.public_add_attempts && !r.objective_observed && same_ledger(saved,observe(main)));
    else if (variant==2) CHECK(!succeeded && r.attempted_rounds==1 && r.last.attempted && r.last.initial.attempted &&
      !r.completed_rounds && !r.public_add_attempts && !r.objective_observed && r.status.phase==larch3::merger_phase::ready);
    else {
      CHECK(succeeded && r.completed_rounds==3 && r.patience_triggered && !r.round_limit_reached &&
        r.public_add_attempts==18 && r.baseline_added==6 && r.alternatives_added==12 && r.last.baseline_added==2 &&
        !r.last.alternatives_added && r.reserved_bytes==272*mib && r.status.nodes==25 && r.status.edges==46 &&
        r.merge.graphs_added==19 && w.object_count()==16);
      // Aggregate attempts retain earlier alternatives even though actual LAST
      // contains only two baselines; do not infer durability from LAST alone.
      CHECK(r.rounds[0].public_add_attempts==14 && r.rounds[1].public_add_attempts==2 && r.rounds[2].public_add_attempts==2);
      REQUIRE(w.drop_graph(held[0],e)); larch3::object_handle out{}; larch3::resident_merger_prepared_publish_report p{};
      REQUIRE(w.publish_merger_prepared("out",h,out,p,e)); const auto* g=w.graph_view(out,e); REQUIRE(g);
      for (unsigned i=1; i<16; ++i) REQUIRE(w.drop_graph(held[i],e));
      larch3::resident_merger_retire_report retired{}; REQUIRE(w.retire_merger(h,retired,e));
      CHECK(g->nodes.size()==25 && g->edges.size()==46 && g->mutations.size()==28 && validate_semantics(*g,{.memory=&scratch},e));
    }
    w.clear();
  }
  CHECK(!main.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-round-guards-XXXXXX"; if (!mkdtemp(directory)) return 1;
  char path[512]{}; snprintf(path,sizeof(path),"%s/source.pb",directory);
  memory_budget source_memory{32*mib},writer{8*mib}; graph source{}; error e{};
  const load_options o{.memory=&source_memory,.max_nodes=128,.max_edges=512};
  if (!ct::emit(source,o,e) || !save_native(source,path,writer,e)) return 1;
  scalar_and_owner_guards(path); prestop(path); aliases_and_last_id(path);
  constexpr uint32_t workers[]{1,4};
  for (auto count : workers) { scan_failure_and_retry(path,count); poison_zero_added(path,count); }
  for (unsigned variant=0; variant<3; ++variant) quota_and_fullslots(path,variant);
  CHECK(!unlink(path) && !rmdir(directory));
  if (!failures) puts("ALL rounds scalar/owner/alias, truthful failed-prefix reports and per-round LIMIT guards passed");
  return failures ? 1 : 0;
}
