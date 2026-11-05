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
void check(bool good,int line){if(!good){fprintf(stderr,"weighted refresh guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_owner(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.handle.owner==b.handle.owner&&
  a.handle.generation==b.handle.generation&&a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&
  a.problem==b.problem&&a.problem_offset==b.problem_offset&&a.retained.dirty==b.retained.dirty&&
  a.retained.intent_count==b.retained.intent_count&&a.merger.current_bytes==b.merger.current_bytes&&
  a.merger.peak_bytes==b.merger.peak_bytes&&a.merger.allocations==b.merger.allocations&&a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;
  o.max_nodes=128;o.max_edges=512;o.aggregate_bytes=512*mib;o.merge_bytes=32*mib;o.output_bytes=16*mib;
  o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
larch3::automatic_clade_options selection(){larch3::automatic_clade_options o{};
  o.switch_after=1;o.selection_seed=1979;o.min_leaves=2;o.max_leaves=8;o.radius=2;o.pair_cap=64;return o;}
struct inputs{larch3::merger_handle merger{};larch3::object_handle tree{};};
bool setup(larch3::workspace& w,const char* base,const char* path,inputs& h,error& e){
  larch3::object_handle initial{},source{},raw{},out[4]{};larch3::resident_merger_begin_report began{};
  if(!w.load("base",base,initial,e)||!w.begin_merger("builder",initial,h.merger,began,e)||!w.drop_graph(initial,e)||
     !w.load("source",path,source,e)||!w.sample("raw",source,1979,12,raw,e))return false;
  const larch3::resident_fitch_request request{raw,"assigned"};larch3::resident_fitch_report assigned{};
  if(!w.fitch_trees(&request,1,out,assigned,e)||!w.drop_graph(source,e)||!w.drop_graph(raw,e))return false;
  h.tree=out[0];return true;}
using report_type=larch3::resident_merger_auto_radii_report;
void released(const report_type& r){const auto& c=r.last.common;CHECK(!c.controller.current_bytes&&!r.refresh_source.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!c.extracted[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!r.last.query[i].current_bytes);}
larch3::weighted_radius_options operation(uint64_t stages=3,bool enabled=true,uint64_t bytes=16*mib){
  larch3::weighted_radius_options o{};o.max_stages=stages;o.refresh_whole=enabled;o.refresh_seed=1979;
  o.refresh_source_bytes=bytes;o.scoring.query_bytes=__UINT64_MAX__;return o;}
void no_refresh(const report_type& r){const auto& refresh=r.last_refresh;
  CHECK(!r.refresh_attempts&&!r.refresh_completed&&!refresh.attempted&&!refresh.snapshot.attempted&&!refresh.preparation.prepared&&
    !refresh.sampling.submitted&&!refresh.assignment.started&&!refresh.control.started&&!r.refresh_source.allocations&&
    !r.refresh_source.peak_bytes&&!r.refresh_source.tracked_copy_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.source_generation[i]&&!r.private_whole_source[i]&&!r.temporary_initializations[i]&&!r.retired_work[i].generations);}
void cheap(larch3::workspace& w,memory_budget& main,const inputs& h,uint64_t start,const larch3::weighted_radius_options& op){
  error e{};larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));
  const auto saved=observe(main);const auto held=w.reserved_bytes();const larch3::object_handle trees[]{h.tree,h.tree};report_type r{};
  CHECK(!w.collect_merger_auto_radii(h.merger,trees,2,start,selection(),op,r,e)&&!r.last.common.attempted&&
    !r.attempted_stages&&!r.baseline_added&&!r.public_add_attempts&&same(saved,observe(main))&&w.reserved_bytes()==held);
  REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same_owner(before,after));released(r);no_refresh(r);}
void admission_and_stop(const char* base,const char* source){
  memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,source,h,e));
    cheap(w,main,h,12,operation(3,true,0));cheap(w,main,h,12,operation(3,true,__UINT64_MAX__));
    cheap(w,main,h,__UINT64_MAX__-2,operation(2,true));
    REQUIRE(stop.request_stop());const auto saved=observe(main);const auto held=w.reserved_bytes();const larch3::object_handle trees[]{h.tree,h.tree};report_type r{};
    CHECK(!w.collect_merger_auto_radii(h.merger,trees,2,12,selection(),operation(),r,e)&&r.cancelled&&
      !r.last.common.attempted&&!r.attempted_stages&&!r.baseline_added&&same(saved,observe(main))&&w.reserved_bytes()==held);released(r);no_refresh(r);
  }CHECK(!main.current());}
void skipped_paths(const char* base,const char* source,unsigned mode){
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));
    const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);fitch_test::frozen original{*donor};
    larch3::object_handle held[15]{};for(unsigned i=0;i<15;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,source,held[i],e));}
    report_type r{};r.last.common.before.handle=h.merger;r.last.common.sources[0]=r.last.common.sources[1]=h.tree;r.last.common.operation=selection();
    const bool enabled=mode==1||mode==2;
    r.operation=operation(mode==1?1:3,enabled,enabled?1:mode?0:__UINT64_MAX__);
    if(mode==2)r.operation.scoring.delta_ceiling=(-__INT64_MAX__-1);
    const auto current=main.current(),reserved=w.reserved_bytes();
    REQUIRE(w.collect_merger_auto_radii(r.last.common.before.handle,r.last.common.sources,2,12,r.last.common.operation,r.operation,r,e));
    CHECK(r.completed&&r.last.common.reserved_bytes==208*mib+uint64_t(enabled)&&
      w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved&&original.unchanged(*donor));released(r);no_refresh(r);
    if(!enabled){CHECK(!r.refresh_source.limit_bytes&&r.completed_stages==3&&r.radius_bound_reached);
      for(unsigned i=0;i<2;++i)CHECK(r.last.common.phase.jobs[i].working.node_slots==73&&r.last.common.phase.jobs[i].working.edge_slots==261);}
    if(mode==1)CHECK(r.completed_stages==1&&r.stage_limit_reached&&r.baseline_added==2&&r.alternatives_added==2);
    if(mode==2)CHECK(r.completed_stages==3&&r.radius_bound_reached&&r.baseline_added==6&&!r.alternatives_added);
    for(auto v:held)REQUIRE(w.drop_graph(v,e));REQUIRE(w.drop_graph(h.tree,e));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report publication{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("owned",h.merger,out,publication,e)&&w.retire_merger(h.merger,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(validate_semantics(*g,{.memory=&scratch},e));if(mode==1)CHECK(collect_test::science(*g,2,1));
    if(mode==2)CHECK(all_collect_test::science(*g,all_collect_test::prefix(0)));
    if(!enabled){auto want=all_collect_test::prefix(0);for(auto edge:all_collect_test::alternatives[0])want.add(edge);
      for(auto edge:all_collect_test::alternatives[2])want.add(edge);want.finish();CHECK(all_collect_test::science(*g,want));}
  }CHECK(!main.current()&&!scratch.current());}
void held_limits(const char* base,const char* source,bool enough){
  auto o=options();o.aggregate_bytes=224*mib-!enough;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,source,h,e));const auto saved=observe(main);const auto held=w.reserved_bytes();
    larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));const larch3::object_handle trees[]{h.tree,h.tree};report_type r{};
    CHECK(w.collect_merger_auto_radii(h.merger,trees,2,12,selection(),operation(1),r,e)==enough&&r.last.common.reserved_bytes==224*mib&&
      main.current()==saved.current&&w.reserved_bytes()==held);released(r);no_refresh(r);
    if(!enough){CHECK(!r.last.common.attempted&&!r.attempted_stages&&same(saved,observe(main)));REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same_owner(before,after));}
    else CHECK(r.completed&&r.stage_limit_reached&&r.baseline_added==2&&r.alternatives_added==2);
  }CHECK(!main.current());}
void successful_generation_accounting(const char* base,const char* source){
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));
    const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);fitch_test::frozen original{*donor};
    const auto current=main.current(),held=w.reserved_bytes();const larch3::object_handle trees[]{h.tree,h.tree};report_type r{};
    REQUIRE(w.collect_merger_auto_radii(h.merger,trees,2,12,selection(),operation(),r,e));
    CHECK(r.completed&&r.refresh_completed&&r.refresh_attempts==r.refresh_completed&&r.last_refresh.complete&&
      r.last_refresh.snapshot.complete&&r.last_refresh.snapshot.validated&&r.last_refresh.preparation.prepared&&
      r.last_refresh.sampling.succeeded==2&&r.last_refresh.assignment.succeeded==2&&r.last_refresh.control.succeeded==2&&
      r.last.common.reserved_bytes==224*mib&&r.refresh_source.limit_bytes==16*mib&&r.refresh_source.allocations&&
      r.refresh_source.peak_bytes&&main.current()==current&&w.reserved_bytes()==held&&original.unchanged(*donor));released(r);
    uint64_t owned_trials{},described_trials{};
    for(unsigned i=0;i<2;++i){const auto& row=r.last_refresh.rows[i];const auto& work=r.last.common.phase.jobs[i].working;
      CHECK(r.private_whole_source[i]&&r.source_generation[i]==r.refresh_completed&&
        r.working_initializations[i]==1+r.refresh_completed&&r.temporary_initializations[i]==r.refresh_completed&&
        r.retired_work[i].generations==r.refresh_completed&&row.active&&row.temporary_initialized&&row.assigned&&row.initialized&&row.controlled&&
        row.generation==r.source_generation[i]&&r.last.common.extracted[i].allocations&&
        !row.temporary_working.trial_started&&!work.trial_committed&&!r.retired_work[i].trial_committed);
      owned_trials+=r.retired_work[i].trial_started+work.trial_started;
      CHECK(work.trial_started==work.trial_rolled_back&&r.retired_work[i].trial_started==r.retired_work[i].trial_rolled_back);
      CHECK(!r.stages[0].source_generation[i]&&r.stages[1].source_generation[i]==1);
    }
    // NC0 cost decisions reuse native scores and create no physical WORK trial.
    for(uint64_t i=0;i<r.attempted_stages;++i)described_trials+=r.stages[i].scored_pairs+r.stages[i].selected;
    CHECK(owned_trials==described_trials);
    REQUIRE(w.drop_graph(h.tree,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("owned",h.merger,out,p,e)&&w.retire_merger(h.merger,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
void tiny_source_prefix(const char* base,const char* source,bool rejected_cost=false){
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));
    const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);fitch_test::frozen original{*donor};
    const auto current=main.current(),held=w.reserved_bytes();const larch3::object_handle trees[]{h.tree,h.tree};report_type r{};
    auto op=operation(3,true,1);if(rejected_cost){op.scoring.parsimony_coefficient=0;op.scoring.delta_ceiling=-1;}
    const uint64_t alternatives=rejected_cost?0:2;
    CHECK(!w.collect_merger_auto_radii(h.merger,trees,2,12,selection(),op,r,e)&&e.code==errc::resource_limit&&
      r.attempted_stages==1&&r.completed_stages==1&&r.stages[0].completed&&!r.stages[1].attempted&&
      r.baseline_added==2&&r.alternatives_added==alternatives&&r.public_add_attempts==2+alternatives&&r.refresh_attempts==1&&!r.refresh_completed&&
      r.last_refresh.attempted&&!r.last_refresh.complete&&r.last_refresh.snapshot.attempted&&!r.last_refresh.snapshot.complete&&
      !r.last_refresh.preparation.prepared&&!r.last_refresh.sampling.submitted&&!r.last_refresh.assignment.started&&
      !r.last_refresh.control.started&&r.refresh_source.limit_bytes==1&&r.last.common.status.phase==larch3::merger_phase::ready&&
      r.last.common.merge.graphs_added==3+alternatives&&r.last.common.merge.add_calls==3+alternatives&&main.current()==current&&w.reserved_bytes()==held&&original.unchanged(*donor));released(r);
    if(rejected_cost){CHECK(r.stages[0].evaluated==4&&!r.stages[0].negative&&!r.stages[0].selected&&r.last.evaluation_complete);
      for(unsigned i=0;i<2;++i)CHECK(r.last.evaluated[i]==2&&!r.last.negative[i]&&!r.last.selected_count[i]&&
        !r.last.query[i].limit_bytes&&!r.last.query[i].allocations);}
    for(unsigned i=0;i<2;++i)CHECK(!r.source_generation[i]&&!r.temporary_initializations[i]&&!r.private_whole_source[i]);
    REQUIRE(w.drop_graph(h.tree,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("prefix",h.merger,out,p,e)&&w.retire_merger(h.merger,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK((rejected_cost?all_collect_test::science(*g,all_collect_test::prefix(0)):collect_test::science(*g,2,1))&&
      validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
void native_poison_after_refresh(const char* base,const char* source){
  auto o=options();o.max_nodes=17;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,source,h,e));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report p{};REQUIRE(w.publish_merger_prepared("prior",h.merger,prior,p,e));
    const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen original{*old};
    const auto current=main.current(),held=w.reserved_bytes();const larch3::object_handle trees[]{h.tree,h.tree};report_type r{};
    CHECK(!w.collect_merger_auto_radii(h.merger,trees,2,12,selection(),operation(),r,e)&&
      r.refresh_completed==1&&r.refresh_attempts==1&&r.attempted_stages==2&&r.completed_stages==1&&
      r.stages[0].completed&&!r.stages[1].completed&&r.last.evaluation_complete&&r.baseline_added==4&&r.alternatives_added==2&&
      r.public_add_attempts==7&&r.last.common.status.phase==larch3::merger_phase::failed&&
      r.last.common.merge.graphs_added==7&&r.last.common.merge.add_calls==8&&r.last.common.merge.add_failures==1&&
      r.last.common.last.jobs[0].assignment.add_attempted&&!r.last.common.last.jobs[0].assignment.added&&
      !r.last.common.last.jobs[1].assignment.add_attempted&&main.current()==current&&w.reserved_bytes()==held&&original.unchanged(*old));released(r);
    for(unsigned i=0;i<2;++i)CHECK(r.source_generation[i]==1&&r.private_whole_source[i]&&
      r.last.common.last.jobs[i].begun&&r.last.common.last.jobs[i].rolled_back&&r.last.common.last.jobs[i].assignment.verified);
    const auto poisoned=r.last.common.status;const auto saved=observe(main);
    CHECK(!w.collect_merger_auto_radii(h.merger,trees,2,12,selection(),operation(),r,e)&&!r.last.common.attempted&&
      !r.refresh_attempts&&same_owner(poisoned,r.last.common.status)&&same(saved,observe(main)));
    larch3::object_handle absent{};larch3::resident_merger_publish_report denied{};CHECK(!w.publish_merger("never",h.merger,absent,denied,e)&&!absent.owner);
    REQUIRE(w.drop_graph(h.tree,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h.merger,retired,e));
    CHECK(!retired.released.current_bytes&&original.unchanged(*old)&&validate_semantics(*old,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){
  CHECK(!larch3::weighted_radius_options{}.refresh_whole);
  char directory[]="/tmp/ogi-weighted-refresh-guards-XXXXXX";if(!mkdtemp(directory))return 1;
  char base[512]{},tree[512]{};snprintf(base,sizeof base,"%s/base.pb",directory);snprintf(tree,sizeof tree,"%s/tree.pb",directory);
  for(unsigned i=0;i<2;++i){memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?collect_test::selected_tree(g,{.memory=&memory},e):collect_test::emit(g,{.memory=&memory},e))||!save_native(g,i?tree:base,writer,e))return 1;}
  admission_and_stop(base,tree);for(unsigned i=0;i<4;++i)skipped_paths(base,tree,i);
  held_limits(base,tree,false);held_limits(base,tree,true);successful_generation_accounting(base,tree);
  tiny_source_prefix(base,tree);tiny_source_prefix(base,tree,true);native_poison_after_refresh(base,tree);
  CHECK(!unlink(base)&&!unlink(tree)&&!rmdir(directory));
  if(!failures)printf("weighted refresh guards pass: skipped0/SOURCE held+1B/aliases/full16/stop/generation vs budget/prefix poison/source-free; caller=%zu bytes\n",sizeof(report_type));
  return failures?1:0;
}
