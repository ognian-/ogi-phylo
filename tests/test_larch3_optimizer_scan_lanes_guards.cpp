#include "collect_all_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"optimizer scan-lane guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
using best_report=larch3::resident_merger_auto_best_report;
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(uint32_t workers=4){
  larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=workers;
  o.max_nodes=128;o.max_edges=512;o.aggregate_bytes=1024*mib;o.merge_bytes=32*mib;o.output_bytes=16*mib;
  o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}
larch3::automatic_clade_options selection(uint64_t radius=3,uint64_t cap=28){
  larch3::automatic_clade_options s{};s.switch_after=1;s.selection_seed=1979;
  s.min_leaves=2;s.max_leaves=8;s.radius=radius;s.pair_cap=cap;return s;
}
larch3::weighted_collect_options operation(uint64_t lanes){
  larch3::weighted_collect_options p{};p.scan_lanes=lanes;p.query_bytes=__UINT64_MAX__;return p;
}
struct inputs{larch3::merger_handle merger{};larch3::object_handle tree{};};
bool setup(larch3::workspace& w,const char* base,const char* tree,inputs& h,error& e){
  larch3::object_handle original{},source{},raw{},out[4]{};larch3::resident_merger_begin_report began{};
  if(!w.load("base",base,original,e)||!w.begin_merger("builder",original,h.merger,began,e)||!w.drop_graph(original,e)||
     !w.load("source",tree,source,e)||!w.sample("raw",source,1979,12,raw,e))return false;
  const larch3::resident_fitch_request request{raw,"assigned"};larch3::resident_fitch_report assigned{};
  if(!w.fitch_trees(&request,1,out,assigned,e)||!w.drop_graph(source,e)||!w.drop_graph(raw,e))return false;
  h.tree=out[0];return true;
}
void main_released(const best_report& r){
  CHECK(!r.common.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.common.extracted[i].current_bytes&&!r.common.working[i].current_bytes&&
    !r.common.assigned[i].current_bytes&&!r.query[i].current_bytes);
}
void parallel_released(const best_report& r){
  const auto& p=r.parallel;
  CHECK(!p.working.current_bytes&&!p.scoring.current_bytes);
  CHECK(p.working.current_bytes<=p.working.peak_upper_bound_bytes&&
    p.scoring.current_bytes<=p.scoring.peak_upper_bound_bytes);
}
void successful_group(const best_report& r,const larch3::workspace_options& o,uint64_t lanes,uint64_t count){
  const auto& p=r.parallel;parallel_released(r);
  if(lanes==1){CHECK(!p.lanes&&!p.lane_reserved_bytes&&!p.attempted_scans&&!p.completed_scans&&
    !p.working.owners&&!p.working.allocations&&!p.scoring.owners&&!p.scoring.allocations);return;}
  CHECK(p.lanes==lanes&&p.lane_reserved_bytes==lanes*(o.working_bytes+o.score_bytes)&&
    p.working.owners==lanes&&p.scoring.owners==lanes&&p.working.limit_bytes==lanes*o.working_bytes&&
    p.scoring.limit_bytes==lanes*o.score_bytes&&p.working.allocations&&p.scoring.allocations);
  CHECK(p.attempted_scans==count&&p.completed_scans==count&&p.pairs==28*count&&
    p.scored_pairs==20*count&&p.query_count==21*count&&p.initialized_lanes==count*(lanes<28?lanes:28)&&
    p.submitted==count*(lanes<28?lanes:28)&&p.succeeded==p.submitted&&!p.failed&&!p.cancelled);
  CHECK(p.last_row==count-1&&!p.last_stage&&!p.last_generation&&p.last.journal_complete&&
    p.last.scan.complete&&p.last.scan.pairs==28&&p.last.scan.scored_pairs==20&&p.last.scan.ranked_moves==6);
  for(uint64_t i=0;i<count;++i)CHECK(!r.common.phase.jobs[i].working.trial_committed&&
    r.common.phase.jobs[i].working.trial_started==r.evaluated[i]+r.selected_count[i]&&
    r.common.phase.jobs[i].working.trial_started==r.common.phase.jobs[i].working.trial_rolled_back);
}
void owned_after_sources(larch3::workspace& w,const inputs& h,error& e){
  REQUIRE(w.drop_graph(h.tree,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report published{};
  larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h.merger,out,published,e)&&w.retire_merger(h.merger,retired,e));
  const auto* graph=w.graph_view(out,e);REQUIRE(graph);memory_budget scratch{16*mib};
  CHECK(validate_semantics(*graph,{.memory=&scratch},e));
}
void group_admission(const char* base,const char* tree,size_t count,uint64_t lanes,bool enough){
  auto o=options();
  // Mature fixture: MAIN64 + MERGE32 + independently assigned TREE16 MiB.
  const uint64_t exact=112*mib+o.controller_bytes+count*(o.working_bytes+2*o.output_bytes)+
    (lanes>1?lanes*(o.working_bytes+o.score_bytes):0);
  o.aggregate_bytes=exact-uint64_t(!enough);memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,tree,h,e));
    const larch3::object_handle trees[]{h.tree,h.tree};const auto saved=observe(main);const auto held=w.reserved_bytes();
    const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);fitch_test::frozen frozen{*donor};best_report r{};
    CHECK(w.collect_merger_auto_best(h.merger,trees,count,12,selection(),operation(lanes),r,e)==enough&&
      r.common.reserved_bytes==exact&&main.current()==saved.current&&w.reserved_bytes()==held&&frozen.unchanged(*donor));
    main_released(r);
    if(!enough)CHECK(e.code==errc::resource_limit&&!r.common.attempted&&!r.common.baseline_added&&
      !r.evaluation_batches_attempted&&!r.common.alternatives_added&&same(saved,observe(main)));
    else {CHECK(r.common.completed&&r.evaluation_complete&&r.common.baseline_added==count&&r.common.alternatives_added==count);
      successful_group(r,o,lanes,count);}
  }
  CHECK(!main.current());
}
void scalars_default_and_cancel(const char* base,const char* tree,unsigned variant){
  auto o=options();ogi::stop_source stop{};o.cancellation=stop.get_token();
  if(variant==2||variant==6)o.score_bytes=0;
  if(variant==3||variant==5)o.score_bytes=__UINT64_MAX__;
  memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,tree,h,e));
    const larch3::object_handle trees[]{h.tree,h.tree};const auto saved=observe(main);const auto held=w.reserved_bytes();
    larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));
    auto op=operation(variant==0?0:variant==1?65:variant>=4?4:1);best_report r{};
    if(variant==7)op.scan_lanes=__UINT64_MAX__;
    if(variant==4)REQUIRE(stop.request_stop());
    if(variant==2||variant==3){
      REQUIRE(w.collect_merger_auto_best(h.merger,trees,2,12,selection(),op,r,e));
      CHECK(r.common.completed&&r.common.reserved_bytes==208*mib&&r.evaluation_complete);
      successful_group(r,o,1,2);
    }else{
      CHECK(!w.collect_merger_auto_best(h.merger,trees,2,12,selection(),op,r,e)&&
        !r.common.baseline_added&&!r.common.alternatives_added&&!r.parallel.attempted_scans&&
        !r.parallel.working.allocations&&!r.parallel.scoring.allocations&&same(saved,observe(main)));
      REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(after.nodes==before.nodes&&after.edges==before.edges&&
        after.phase==before.phase&&after.merger.allocations==before.merger.allocations);
      if(variant==4)CHECK(r.common.cancelled);
    }
    CHECK(w.reserved_bytes()==held&&main.current()==saved.current);main_released(r);parallel_released(r);
  }
  CHECK(!main.current());
}
void barrier_quota_and_alias_retry(const char* base,const char* tree,uint32_t workers,bool cap){
  auto o=options(workers);if(!cap)o.score_bytes=1;memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,tree,h,e));
    const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);fitch_test::frozen frozen{*donor};
    const larch3::object_handle trees[]{h.tree,h.tree};const auto current=main.current(),held=w.reserved_bytes();
    best_report r{};auto s=selection();if(cap)s.pair_cap=27;
    CHECK(!w.collect_merger_auto_best(h.merger,trees,2,12,s,operation(4),r,e)&&e.code==errc::resource_limit&&
      r.common.baseline_added==2&&!r.common.alternatives_added&&!r.common.completed&&!r.evaluation_complete&&
      !r.evaluation_batches_attempted&&!r.common.replay_batches_attempted&&
      r.common.merge.add_calls==3&&r.common.merge.graphs_added==3&&r.parallel.attempted_scans==1&&
      !r.parallel.completed_scans&&!r.parallel.submitted&&!r.parallel.last.scan.ranked_moves&&
      r.common.status.phase==larch3::merger_phase::ready&&main.current()==current&&w.reserved_bytes()==held);
    CHECK(r.parallel.last.initialized_lanes==1&&!r.parallel.last.journal_complete&&
      !r.parallel.last_batch.started&&frozen.unchanged(*donor));
    if(cap)CHECK(r.parallel.last.scan.incomplete&&r.parallel.last.scan.pairs==27&&
      r.parallel.last.scan.baseline_scored&&r.parallel.last.scan.query_count==1);
    else CHECK(!r.parallel.last.scan.baseline_scored&&r.parallel.last.scan.query_count==1);
    main_released(r);parallel_released(r);
    if(cap){
      // Inputs/operation may alias the prior copied report. A fresh group is used.
      r.common.sources[0]=r.common.sources[1]=h.tree;r.common.before.handle=h.merger;
      r.common.operation=selection();r.operation=operation(4);
      REQUIRE(w.collect_merger_auto_best(r.common.before.handle,r.common.sources,2,12,r.common.operation,r.operation,r,e));
      successful_group(r,o,4,2);CHECK(r.common.completed&&frozen.unchanged(*donor));
    }
    owned_after_sources(w,h,e);
  }
  CHECK(!main.current());
}
void ladder_lifetimes(const char* base,const char* tree,unsigned variant){
  auto o=options();if(variant==3)o.max_nodes=17;memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,tree,h,e));
    const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);fitch_test::frozen frozen{*donor};
    const larch3::object_handle trees[]{h.tree,h.tree};const auto current=main.current(),held=w.reserved_bytes();
    larch3::weighted_radius_options op{};op.scoring=operation(4);op.max_stages=variant==1?3:2;
    op.refresh_whole=variant==1||variant==2;op.refresh_seed=1979;op.refresh_source_bytes=variant==2?1:16*mib;
    if(variant==3)op.scoring.max_moves=2;
    larch3::resident_merger_auto_radii_report r{};
    const bool okay=w.collect_merger_auto_radii(h.merger,trees,2,12,selection(2,variant==0?20:64),op,r,e);
    CHECK(okay==(variant==1)&&main.current()==current&&w.reserved_bytes()==held&&frozen.unchanged(*donor));
    const auto& p=r.last.parallel;main_released(r.last);parallel_released(r.last);
    CHECK(p.lanes==4&&p.lane_reserved_bytes==64*mib&&p.working.owners==4&&p.scoring.owners==4&&
      p.working.limit_bytes==32*mib&&p.scoring.limit_bytes==32*mib&&!r.refresh_source.current_bytes);
    if(variant==0)CHECK(!r.completed&&r.attempted_stages==2&&r.completed_stages==1&&
      r.baseline_added==4&&r.alternatives_added==2&&r.public_add_attempts==6&&
      p.attempted_scans==3&&p.completed_scans==2&&p.last_row==0&&p.last_stage==1&&
      !p.last_generation&&p.last.scan.incomplete&&!p.last.journal_complete&&!p.last.scan.ranked_moves&&
      r.last.common.status.phase==larch3::merger_phase::ready);
    if(variant==1){
      CHECK(r.completed&&r.refresh_completed&&r.refresh_completed==r.refresh_attempts&&
        r.attempted_stages==r.completed_stages&&p.attempted_scans==2*r.attempted_stages&&
        p.completed_scans==p.attempted_scans&&p.last_row==1&&p.last_stage+1==r.attempted_stages&&
        p.last_generation==r.source_generation[1]&&p.last_generation&&!p.failed&&!p.cancelled);
      for(unsigned i=0;i<2;++i)CHECK(r.private_whole_source[i]&&r.source_generation[i]==r.refresh_completed&&
        r.retired_work[i].generations==r.refresh_completed&&r.working_initializations[i]==1+r.refresh_completed&&
        !r.retired_work[i].trial_committed&&!r.last.common.phase.jobs[i].working.trial_committed&&
        r.retired_work[i].trial_started==r.retired_work[i].trial_rolled_back);
    }
    if(variant==2)CHECK(!r.completed&&r.completed_stages==1&&r.refresh_attempts==1&&!r.refresh_completed&&
      r.baseline_added==2&&r.alternatives_added==2&&r.public_add_attempts==4&&
      r.last_refresh.snapshot.attempted&&!r.last_refresh.snapshot.complete&&p.attempted_scans==2&&
      p.completed_scans==2&&!p.failed&&!p.cancelled&&!p.last_generation&&
      r.last.common.status.phase==larch3::merger_phase::ready);
    if(variant==3){
      // R2 imports both directed winners per row; the second only lowers an
      // existing weight. R4's first selected import then exceeds17 nodes.
      CHECK(!r.completed&&p.completed_scans==4&&!p.failed&&!p.cancelled&&
        r.last.common.status.phase==larch3::merger_phase::failed&&r.last.common.merge.add_failures==1&&
        r.baseline_added==4&&r.alternatives_added==4&&r.public_add_attempts==9);
      larch3::object_handle absent{};larch3::resident_merger_prepared_publish_report denied{};
      CHECK(!w.publish_merger_prepared("denied",h.merger,absent,denied,e)&&!absent.owner);
    }else owned_after_sources(w,h,e);
  }
  CHECK(!main.current());
}
void rounds_group_once(const char* base){
  auto o=options();o.aggregate_bytes=320*mib;memory_budget main{64*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::object_handle source{};larch3::merger_handle h{};
    larch3::resident_merger_begin_report began{};
    REQUIRE(w.load("base",base,source,e)&&w.begin_merger("builder",source,h,began,e)&&w.drop_graph(source,e));
    larch3::automatic_round_options op{};op.selection.iteration=7;op.selection.switch_after=100;
    op.selection.min_leaves=2;op.selection.max_leaves=8;op.selection.selection_seed=1979;
    op.selection.radius=2;op.selection.pair_cap=64;op.radii.scoring=operation(4);
    op.radii.max_stages=2;op.radii.refresh_whole=true;op.radii.refresh_seed=1979;op.radii.refresh_source_bytes=16*mib;
    op.sample_seed=1979;op.max_iterations=3;op.patience=1;op.source_bytes=op.initial_tree_bytes=16*mib;
    const auto current=main.current(),held=w.reserved_bytes();larch3::resident_merger_auto_rounds_report r{};
    REQUIRE(w.collect_merger_auto_rounds(h,12,2,op,r,e));
    CHECK(r.completed&&r.completed_iterations==3&&r.patience_triggered&&r.reserved_bytes==320*mib&&
      main.current()==current&&w.reserved_bytes()==held&&w.object_count()==0);
    uint64_t allocations{},copies{};
    for(uint64_t i=0;i<r.attempted_iterations;++i){
      CHECK(r.iterations[i].completed&&r.iterations[i].reserved_bytes==320*mib);
      allocations+=r.iterations[i].temporary_allocations;copies+=r.iterations[i].temporary_tracked_copy_bytes;
    }
    CHECK(allocations==r.temporary_allocations&&copies==r.temporary_tracked_copy_bytes);
    // LAST request's distinct budget owners are not multiplied by iteration count.
    CHECK(r.last.last.parallel.lanes==4&&r.last.last.parallel.working.owners==4&&
      r.last.last.parallel.scoring.owners==4&&r.last.last.parallel.lane_reserved_bytes==64*mib);
    main_released(r.last.last);parallel_released(r.last.last);
    CHECK(!r.initial_source.current_bytes&&!r.last.refresh_source.current_bytes);
    for(unsigned i=0;i<4;++i)CHECK(!r.initial_trees[i].current_bytes);
  }
  CHECK(!main.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-optimizer-scan-lanes-XXXXXX";if(!mkdtemp(directory))return 1;
  char base[512]{},tree[512]{};snprintf(base,sizeof base,"%s/base.pb",directory);snprintf(tree,sizeof tree,"%s/tree.pb",directory);
  for(unsigned i=0;i<2;++i){memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?collect_test::selected_tree(g,{.memory=&memory},e):collect_test::emit(g,{.memory=&memory},e))||
      !save_native(g,i?tree:base,writer,e))return 1;}
  constexpr bool flags[]{false,true};constexpr uint64_t lanes[]{1,4};
  for(uint64_t count=1;count<=2;++count)for(auto n:lanes)for(bool enough:flags)group_admission(base,tree,size_t(count),n,enough);
  group_admission(base,tree,1,32,true); // Four inactive lanes still contribute LIMITs.
  for(unsigned i=0;i<8;++i)scalars_default_and_cancel(base,tree,i);
  constexpr uint32_t workers[]{1,4};for(auto n:workers)for(bool cap:flags)barrier_quota_and_alias_retry(base,tree,n,cap);
  for(unsigned i=0;i<4;++i)ladder_lifetimes(base,tree,i);
  rounds_group_once(base);
  CHECK(!unlink(base)&&!unlink(tree)&&!rmdir(directory));
  if(!failures)puts("optimizer scan-lane admission/default/barrier/retirement/refresh/partial-prefix guards passed");
  return failures?1:0;
}
