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
using operation=larch3::random_round_options;
using report=larch3::resident_merger_random_rounds_report;
int failures{};
void check(bool good,int line) { if(!good) { fprintf(stderr,"random outer guard at %d\n",line); ++failures; } }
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
  larch3::workspace_options o{};o.storage=storage_backend::chain;o.workers=1;o.aggregate_bytes=512*mib;
  o.max_nodes=128;o.max_edges=512;o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;
  o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=0;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}
operation normal() { operation p{};p.sample_seed=p.move_seed=1979;p.source_bytes=p.tree_bytes=16*mib;return p; }
fc::model two_leaf() {
  fc::model m{};m.nodes=4;for(unsigned i=1;i<4;++i)m.state[i][0]=1;m.name[2]='a';m.name[3]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e) {
  larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);
}
uint64_t reservation(uint64_t held,const larch3::workspace_options& o,const operation& p) {
  return held+o.controller_bytes+p.source_bytes+p.tree_bytes+o.working_bytes+o.output_bytes;
}
void retired(const report& r) {
  const auto& x=r.last;
  CHECK(!x.source.current_bytes&&!x.tree.current_bytes&&!x.working.current_bytes&&!x.assigned.current_bytes&&!x.controller.current_bytes&&
    !x.verification.scoring.current_bytes&&!x.generation.scoring.current_bytes);
}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t start,const operation& p,report& r,error& e) {
  larch3::resident_merger_optimize_status_report before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const saved cursor{before.state};
  const auto memory=observe(main);const auto held=w.reserved_bytes(),objects=w.object_count();
  CHECK(!w.collect_merger_random_rounds(h,start,p,r,e)&&!r.admitted&&!r.attempted_iterations&&
    !r.last.initial.snapshot.attempted&&!r.public_add_attempts&&same(memory,observe(main))&&w.reserved_bytes()==held&&w.object_count()==objects);
  REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(cursor.matches(after.state)&&before.current_revision==after.current_revision&&
    before.status.phase==after.status.phase&&before.status.nodes==after.status.nodes&&before.status.edges==after.status.edges);retired(r);
}
void invalid_plans(const char* path) {
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));report r{};
    for(unsigned variant=0;variant<10;++variant) { auto p=normal();
      if(variant==0)p.max_iterations=0;if(variant==1)p.max_iterations=5;
      if(variant==2)p.patience=0;if(variant==3)p.patience=5;
      if(variant==4)p.max_alternatives=0;if(variant==5)p.max_alternatives=11;
      if(variant==6)p.total_attempts=0;if(variant==7)p.total_attempts=101;
      if(variant==8)p.source_bytes=0;if(variant==9)p.tree_bytes=0;
      cheap(w,main,h,12,p,r,e);CHECK(r.problem==errc::resource_limit);
    }
    auto p=normal();p.max_iterations=4;p.patience=4;
    cheap(w,main,h,__UINT64_MAX__-42,p,r,e);CHECK(r.problem==errc::overflow); // Four (A10+baseline) ID blocks need44 IDs.
  }
  CHECK(!main.current());
}
void sibling_alternatives(const report& r,uint64_t expected) {
  const auto& x=r.last;
  const auto one=r.operation.max_alternatives==1;const uint64_t count=one?1:10,pairs=one?5:64;
  CHECK(r.count==1&&r.caller_report_bytes==sizeof(r)&&r.admitted&&r.attempted&&r.completed&&r.completed_iterations==1&&r.attempted_iterations==1&&
    r.attempted_pairs==pairs&&r.rejected_pairs==pairs-count&&r.generated==count&&r.alternatives_added==count&&r.baseline_added==1&&r.public_add_attempts==count+1&&
    r.initial_rng_state==15525607012204094028ULL&&r.final_rng_state==(one?3180121072283806342ULL:5516841673101089582ULL)&&r.rng_draws==2*pairs&&
    r.reserved_bytes==expected&&x.completed&&x.prepared&&!x.source_too_small&&!x.attempt_limit_reached&&x.alternative_limit_reached&&
    x.attempted_pairs==pairs&&x.rejected_pairs==pairs-count&&x.generated==count&&x.alternatives_added==count&&x.baseline_added==1&&
    x.baseline.add_attempted&&x.baseline.added&&x.initial.complete&&x.initial.preparation.minimum_mutations==1&&
    x.assigned.allocations&&x.assigned.peak_bytes&&!x.verification.scoring.allocations&&!x.generation.scoring.allocations);
  constexpr uint64_t attempts[]{5,12,29,38,40,44,52,55,58,64};
  for(unsigned i=0;i<10;++i){const auto& a=x.alternatives[i];if(i<count)CHECK(a.generated&&a.add_attempted&&a.added&&a.attempt==attempts[i]&&a.metrics.move.removed_count==3&&a.metrics.move.new_count==3);else CHECK(!a.generated&&!a.add_attempted&&!a.added);}
  retired(r);
}
void streamed_admission(const char* path,unsigned variant) {
  auto o=options();auto p=normal();p.max_alternatives=variant==1?1:10;
  if(variant==3)o.output_bytes=1;
  const auto expected=(152*mib)+o.output_bytes;o.aggregate_bytes=expected-uint64_t(variant==0);
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held[16]{};
    if(variant==2)for(unsigned i=0;i<16;++i) { char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e)); }
    report r{};const auto memory=observe(main);const auto limits=w.reserved_bytes();
    CHECK(reservation(limits,o,p)==expected&&w.collect_merger_random_rounds(h,12,p,r,e)==(variant==1||variant==2)&&r.reserved_bytes==expected);
    if(!variant)CHECK(!r.admitted&&e.code==errc::resource_limit&&!r.last.initial.snapshot.attempted&&!r.public_add_attempts&&same(memory,observe(main)));
    else if(variant!=3) { sibling_alternatives(r,expected);CHECK(main.current()==memory.current&&w.reserved_bytes()==limits&&
        w.object_count()==uint64_t(variant==2?16:0)&&r.last.assigned.limit_bytes==o.output_bytes&&
        r.last.source.limit_bytes==16*mib&&r.last.tree.limit_bytes==16*mib&&r.last.working.limit_bytes==8*mib); }
    else CHECK(r.admitted&&!r.completed&&r.problem==errc::resource_limit&&r.attempted_pairs==5&&r.rejected_pairs==4&&!r.generated&&!r.baseline_added&&!r.public_add_attempts&&
      r.last.alternatives[0].attempt==5&&r.last.alternatives[0].metrics.accepted==1&&r.merge.graphs_added==1&&r.status.phase==larch3::merger_phase::ready&&main.current()==memory.current&&w.reserved_bytes()==limits);
    if(variant==1) { REQUIRE(w.collect_merger_random_rounds(r.before.handle,r.start,r.operation,r,e));sibling_alternatives(r,expected);CHECK(r.merge.graphs_added==5); }
    retired(r);
  }
  CHECK(!main.current());
}

void continuous_window(const char* path) {
  memory_budget main{64*mib};error e{};
  {
    auto o=options();o.aggregate_bytes=168*mib;larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    auto p=normal();p.max_iterations=p.patience=4;report r{};const auto start=__UINT64_MAX__-43;
    REQUIRE(w.collect_merger_random_rounds(h,start,p,r,e));
    CHECK(r.admitted&&r.completed&&r.iteration_limit_reached&&!r.patience_triggered&&r.completed_iterations==4&&
      r.attempted_pairs==257&&r.rejected_pairs==217&&r.generated==40&&r.alternatives_added==40&&r.baseline_added==4&&r.public_add_attempts==44&&
      r.rng_draws==514&&r.reserved_bytes==168*mib&&r.objective_observed&&r.best_observed_objective==1&&r.idle_iterations==3&&
      r.merge.graphs_added==45&&r.merge.add_calls==45&&!r.merge.add_failures&&r.merge.source_nodes==180&&r.merge.source_edges==135&&!w.object_count());
    constexpr uint64_t pairs[]{62,82,50,63},states[]{3657696881602910475ULL,9926801758029309642ULL,2808201875205552594ULL,1781291489523744902ULL};
    for(unsigned i=0;i<4;++i) { const auto& t=r.iterations[i];
      CHECK(t.attempted&&t.prepared&&t.completed&&t.objective_observed&&t.iteration==i&&t.sample_id==start+11*i&&
        t.attempted_pairs==pairs[i]&&t.rejected_pairs==pairs[i]-10&&t.generated==10&&t.alternatives_added==10&&t.baseline_added==1&&t.public_add_attempts==11&&
        t.rng_draws==2*pairs[i]&&t.final_rng_state==states[i]&&t.initial_rng_state==(i?r.iterations[i-1].final_rng_state:r.initial_rng_state)&&
        t.observed_pre_iteration_objective==1&&t.best_observed_objective==1&&t.idle_iterations==i);
    }
    CHECK(r.iterations[3].sample_id==__UINT64_MAX__-10&&r.last.sample_id==r.iterations[3].sample_id&&
      r.final_rng_state==r.iterations[3].final_rng_state&&r.last.final_rng_state==r.final_rng_state);retired(r);
  }
  CHECK(!main.current());
}

void first_output_failure(const char* path) {
  auto o=options();o.output_bytes=1;memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=normal();report r{};
    larch3::resident_merger_optimize_status_report before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
    const auto live=main.current(),held=w.reserved_bytes();
    CHECK(!w.collect_merger_random_rounds(h,12,p,r,e)&&r.admitted&&r.attempted&&!r.completed&&e.code==errc::resource_limit&&
      r.attempted_iterations==1&&!r.completed_iterations&&r.attempted_pairs==2&&r.rejected_pairs==1&&!r.generated&&
      !r.alternatives_added&&!r.baseline_added&&!r.public_add_attempts&&!r.objective_observed&&r.last.prepared&&
      r.last.initial.complete&&!r.last.baseline.add_attempted&&!r.last.baseline.added&&
      r.merge.graphs_added==1&&r.merge.add_calls==1&&!r.merge.add_failures&&r.status.phase==larch3::merger_phase::ready&&
      r.reserved_bytes==reservation(held,o,p)&&main.current()==live&&w.reserved_bytes()==held);
    const auto& a=r.last.alternatives[0];
    CHECK(a.id==13&&!a.ordinal&&a.attempt==2&&a.src==6&&a.dst==9&&a.status==scored_spr_status::failed&&
      !a.generated&&!a.add_attempted&&!a.added&&a.metrics.accepted==1&&a.metrics.attempted==1&&a.problem==errc::resource_limit);
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(before.current_revision==after.current_revision&&
      before.status.nodes==after.status.nodes&&before.status.edges==after.status.edges);retired(r);
    larch3::resident_merger_retire_report retired_owner{};REQUIRE(w.retire_merger(h,retired_owner,e));
  }
  CHECK(!main.current());
}

void alternative_poison(const char* path) {
  auto o=options();o.max_nodes=24;memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);
    fitch_test::frozen frozen{*old};auto p=normal();report r{};const auto live=main.current(),held=w.reserved_bytes();
    CHECK(!w.collect_merger_random_rounds(h,12,p,r,e)&&r.admitted&&!r.completed&&r.attempted_iterations==1&&!r.completed_iterations&&
      r.attempted_pairs==11&&r.rejected_pairs==5&&r.generated==6&&r.alternatives_added==5&&!r.baseline_added&&r.public_add_attempts==6&&
      !r.objective_observed&&!r.last.alternative_limit_reached&&!r.last.attempt_limit_reached&&
      r.last.baseline.verified&&!r.last.baseline.add_attempted&&!r.last.baseline.added&&
      r.merge.graphs_added==6&&r.merge.add_calls==7&&r.merge.add_failures==1&&r.merge.source_nodes==61&&r.merge.source_edges==57&&r.status.phase==larch3::merger_phase::failed&&
      r.status.nodes<=24&&main.current()==live&&w.reserved_bytes()==held&&frozen.unchanged(*old));
    for(unsigned i=0;i<5;++i) { const auto& a=r.last.alternatives[i];
      CHECK(a.generated&&a.add_attempted&&a.added&&a.status==scored_spr_status::scored&&a.id==13+i&&a.ordinal==i);
    }
    const auto& failed=r.last.alternatives[5];CHECK(failed.generated&&failed.add_attempted&&!failed.added&&failed.attempt==11&&failed.src==7&&failed.dst==4&&failed.status==scored_spr_status::scored);
    retired(r);const auto failure=r.status;
    cheap(w,main,h,12,p,r,e);CHECK(r.problem==errc::invalid_graph&&r.status.problem==failure.problem&&r.status.phase==larch3::merger_phase::failed);
    larch3::resident_merger_retire_report retired_owner{};REQUIRE(w.retire_merger(h,retired_owner,e));CHECK(frozen.unchanged(*old));
  }
  CHECK(!main.current());
}
} // namespace

int main() {
  char directory[]="/tmp/ogi-random-outer-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i) {
    snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?ac::ct::emit(g,{.memory=&source},e):fc::emit(two_leaf(),g,{.memory=&source},e))||!save_native(g,paths[i],writer,e))return 1;
  }
  invalid_plans(paths[0]);for(unsigned variant=0;variant<4;++variant)streamed_admission(paths[0],variant);
  continuous_window(paths[0]);first_output_failure(paths[1]);alternative_poison(paths[1]);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("random outer guards pass: one global pair cap, streamed LIMITs/retirement, full ID windows, no public slots, and alternatives-before-baseline failure prefixes");
  return failures?1:0;
}
