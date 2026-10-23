#include "collect_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace aa=all_collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"weighted radii guard assertion at %d\n",line);++failures;}}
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
  a.merger.peak_bytes==b.merger.peak_bytes&&a.merger.allocations==b.merger.allocations&&
  a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes;}
larch3::workspace_options options(uint32_t workers=4){
  larch3::workspace_options o{};o.storage=workers==1?storage_backend::chain:storage_backend::cdra;o.workers=workers;
  o.max_nodes=128;o.max_edges=512;o.aggregate_bytes=512*mib;o.merge_bytes=32*mib;o.output_bytes=16*mib;
  o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}
larch3::automatic_clade_options selection(){
  larch3::automatic_clade_options o{};o.switch_after=1;o.selection_seed=1979;o.min_leaves=2;o.max_leaves=8;
  o.radius=2;o.pair_cap=28;return o;
}
larch3::weighted_collect_options operation(int32_t node=0,uint64_t query=16*mib){
  larch3::weighted_collect_options o{};o.novelty_coefficient=node;o.query_bytes=query;return o;
}
struct inputs{larch3::merger_handle merger{};larch3::object_handle tree{};};
bool setup(larch3::workspace& w,const char* base,const char* path,inputs& h,error& e){
  larch3::object_handle initial{},source{},raw{},out[4]{};larch3::resident_merger_begin_report began{};
  if(!w.load("base",base,initial,e)||!w.begin_merger("builder",initial,h.merger,began,e)||!w.drop_graph(initial,e)||
     !w.load("source",path,source,e)||!w.sample("raw",source,1979,12,raw,e))return false;
  const larch3::resident_fitch_request request{raw,"assigned"};larch3::resident_fitch_report assigned{};
  if(!w.fitch_trees(&request,1,out,assigned,e)||!w.drop_graph(source,e)||!w.drop_graph(raw,e))return false;
  h.tree=out[0];return true;
}
using report_type=larch3::resident_merger_auto_radii_report;
larch3::weighted_radius_options ladder(uint64_t stages=1){larch3::weighted_radius_options o{};o.scoring=operation();o.max_stages=stages;return o;}
void released(const report_type& r){const auto& c=r.last.common;CHECK(!c.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!c.extracted[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!r.last.query[i].current_bytes);}
void no_query(const report_type& r){CHECK(!r.last.captured&&!r.last.queries);
  for(unsigned i=0;i<4;++i)CHECK(!r.last.query[i].limit_bytes&&!r.last.query[i].allocations&&!r.last.query[i].peak_bytes);}
void cheap(larch3::workspace& w,memory_budget& main,const inputs& h,size_t count,uint64_t start,
           const larch3::automatic_clade_options& select,const larch3::weighted_radius_options& op){
  error e{};larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));
  const auto saved=observe(main);const auto held=w.reserved_bytes(),objects=w.object_count();report_type r{};
  const larch3::object_handle trees[]{h.tree,h.tree,h.tree,h.tree};
  CHECK(!w.collect_merger_auto_radii(h.merger,trees,count,start,select,op,r,e)&&!r.last.common.attempted&&
    !r.attempted_stages&&!r.completed_stages&&!r.baseline_added&&!r.alternatives_added&&
    same(saved,observe(main))&&w.reserved_bytes()==held&&w.object_count()==objects);
  REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same_owner(before,after));released(r);
}
void scalar_and_stop(const char* base,const char* source){
  memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,source,h,e));auto s=selection();auto op=ladder();
    cheap(w,main,h,0,12,s,op);cheap(w,main,h,5,12,s,op);cheap(w,main,h,2,__UINT64_MAX__,s,op);
    op.max_stages=0;cheap(w,main,h,2,12,s,op);op.max_stages=65;cheap(w,main,h,2,12,s,op);
    op=ladder();s.radius=1;cheap(w,main,h,2,12,s,op);s.radius=3;cheap(w,main,h,2,12,s,op);
    s=selection();s.pair_cap=__UINT64_MAX__/128;op.max_stages=64;cheap(w,main,h,2,12,s,op);
    s=selection();op=ladder();op.scoring.max_moves=0;cheap(w,main,h,2,12,s,op);
    op=ladder();op.scoring=operation(1,0);cheap(w,main,h,2,12,s,op);
    REQUIRE(stop.request_stop());const auto saved=observe(main);const auto held=w.reserved_bytes();const larch3::object_handle trees[]{h.tree,h.tree};report_type r{};
    CHECK(!w.collect_merger_auto_radii(h.merger,trees,2,12,s,ladder(4),r,e)&&r.cancelled&&
      !r.last.common.attempted&&!r.attempted_stages&&!r.baseline_added&&same(saved,observe(main))&&w.reserved_bytes()==held);released(r);
  }CHECK(!main.current());
}
void one_stage_compatibility(const char* base,const char* source){
  memory_budget a{64*mib},b{64*mib},scratch{16*mib};error e{};
  {larch3::workspace old{a,options(1)},current{b,options(1)};inputs x{},y{};
    REQUIRE(setup(old,base,source,x,e)&&setup(current,base,source,y,e));
    const larch3::object_handle tx[]{x.tree,x.tree},ty[]{y.tree,y.tree};auto s=selection();s.pair_cap=64;
    larch3::resident_merger_auto_best_report reference{};report_type r{};
    REQUIRE(old.collect_merger_auto_best(x.merger,tx,2,12,s,operation(),reference,e)&&
      current.collect_merger_auto_radii(y.merger,ty,2,12,s,ladder(),r,e));
    CHECK(r.completed&&r.stage_limit_reached&&!r.radius_bound_reached&&r.attempted_stages==1&&r.completed_stages==1&&
      r.stages[0].radius==2&&r.stages[0].active_count==2&&r.baseline_added==reference.common.baseline_added&&
      r.alternatives_added==reference.common.alternatives_added&&r.last.evaluated[0]==reference.evaluated[0]&&
      r.last.selected[0][0].move.src==reference.selected[0][0].move.src&&r.last.selected[0][0].move.dst==reference.selected[0][0].move.dst);
    CHECK(r.last.common.phase.jobs[0].working.planned_additional_node_slots==129);released(r);no_query(r);
    REQUIRE(old.drop_graph(x.tree,e)&&current.drop_graph(y.tree,e));larch3::object_handle u{},v{};
    larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
    REQUIRE(old.publish_merger_prepared("old",x.merger,u,p,e)&&current.publish_merger_prepared("new",y.merger,v,p,e)&&
      old.retire_merger(x.merger,retired,e)&&current.retire_merger(y.merger,retired,e));
    const auto* gu=old.graph_view(u,e);const auto* gv=current.graph_view(v,e);REQUIRE(gu&&gv);
    CHECK(larch3_test::same_graph(*gu,*gv)&&validate_semantics(*gu,{.memory=&scratch},e)&&validate_semantics(*gv,{.memory=&scratch},e));
  }CHECK(!a.current()&&!b.current()&&!scratch.current());
}
void bound_aliases_and_full_slots(const char* base,const char* source){
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));
    const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);fitch_test::frozen original{*donor};
    larch3::object_handle held[15]{};for(unsigned i=0;i<15;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,source,held[i],e));}
    report_type r{};r.last.common.before.handle=h.merger;r.last.common.sources[0]=r.last.common.sources[1]=h.tree;
    r.last.common.operation=selection();r.last.common.operation.pair_cap=64;
    r.operation=ladder(64);r.operation.scoring.delta_ceiling=(-__INT64_MAX__-1);r.operation.scoring.query_bytes=__UINT64_MAX__;
    const auto current=main.current(),reserved=w.reserved_bytes();
    REQUIRE(w.collect_merger_auto_radii(r.last.common.before.handle,r.last.common.sources,2,12,r.last.common.operation,r.operation,r,e));
    CHECK(r.completed&&r.radius_bound_reached&&!r.stage_limit_reached&&r.attempted_stages==3&&r.completed_stages==3&&
      r.depth[0]==4&&r.depth[1]==4&&r.radius_bound[0]==8&&r.radius_bound[1]==8&&r.row_complete[0]&&r.row_complete[1]&&
      r.completed_per_row[0]==3&&r.completed_per_row[1]==3&&r.baseline_added==6&&!r.alternatives_added&&r.public_add_attempts==6&&
      r.last.common.reserved_bytes==208*mib&&w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved&&original.unchanged(*donor));
    for(unsigned row=0;row<2;++row){uint64_t growth{},scored{};
      for(unsigned i=0;i<3;++i){const auto& stage=r.stages[i];CHECK(stage.index==i&&stage.radius==(uint64_t{2}<<i)&&stage.active_count==2&&
          stage.active[row]&&stage.attempted&&stage.completed&&stage.baseline_added==2&&!stage.alternatives_added&&
          stage.public_add_attempts==2&&!stage.evaluated&&!stage.selected&&stage.final_node_slots[row]>=stage.initial_node_slots[row]);
        if(i)CHECK(stage.initial_node_slots[row]==r.stages[i-1].final_node_slots[row]);
        growth+=stage.final_node_slots[row]-stage.initial_node_slots[row];if(!row)scored+=stage.scored_pairs;}
      const auto& work=r.last.common.phase.jobs[row].working;
      CHECK(work.planned_additional_node_slots==64*129&&work.node_slots==work.initial_nodes+growth&&
        work.edge_slots<=work.initial_edges+4*64*129&&work.trial_started==work.trial_rolled_back&&!work.trial_committed);
      if(!row)CHECK(work.trial_started*2==scored);
    }
    released(r);no_query(r);CHECK(r.last.common.merge.graphs_added==7&&r.last.common.merge.add_calls==7);
    for(auto v:held)REQUIRE(w.drop_graph(v,e));REQUIRE(w.drop_graph(h.tree,e));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report publication{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("owned",h.merger,out,publication,e)&&w.retire_merger(h.merger,retired,e));
    const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(aa::science(*g,aa::prefix(0))&&validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
void held_limits(const char* base,const char* source,bool enabled,bool enough){
  auto o=options();const uint64_t exact=(enabled?240:208)*mib;o.aggregate_bytes=exact-!enough;
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,source,h,e));const larch3::object_handle trees[]{h.tree,h.tree};
    larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));const auto saved=observe(main);const auto held=w.reserved_bytes();
    auto s=selection();s.pair_cap=64;auto op=ladder(64);op.scoring=operation(enabled?-1:0,enabled?16*mib:__UINT64_MAX__);
    op.scoring.delta_ceiling=(-__INT64_MAX__-1);report_type r{};
    CHECK(w.collect_merger_auto_radii(h.merger,trees,2,12,s,op,r,e)==enough&&r.last.common.reserved_bytes==exact&&
      main.current()==saved.current&&w.reserved_bytes()==held);released(r);
    if(!enough){CHECK(!r.last.common.attempted&&!r.attempted_stages&&!r.baseline_added&&same(saved,observe(main)));
      REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same_owner(before,after));}
    else CHECK(r.completed&&r.radius_bound_reached&&r.completed_stages==3&&r.baseline_added==6&&
      r.last.common.phase.jobs[0].working.planned_additional_node_slots==64*129);
    if(!enabled)no_query(r);
    else if(enough)CHECK(r.last.captured&&r.last.query[0].limit_bytes==16*mib&&r.last.query[1].limit_bytes==16*mib&&!r.last.queries);
  }CHECK(!main.current());
}
void query_barrier(const char* base,const char* source){
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));
    const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);fitch_test::frozen original{*donor};
    const auto current=main.current(),held=w.reserved_bytes();const larch3::object_handle trees[]{h.tree,h.tree};
    auto s=selection();s.pair_cap=64;auto op=ladder(2);op.scoring=operation(1,1);report_type r{};
    CHECK(!w.collect_merger_auto_radii(h.merger,trees,2,12,s,op,r,e)&&e.code==errc::resource_limit&&
      !r.completed&&r.attempted_stages==1&&!r.completed_stages&&r.stages[0].attempted&&!r.stages[0].completed&&
      r.baseline_added==2&&!r.alternatives_added&&r.public_add_attempts==2&&!r.last.evaluation_complete&&
      r.last.evaluation_batches_attempted==1&&r.last.evaluation_batches_verified==1&&!r.last.evaluation_batches_completed&&
      r.last.common.status.phase==larch3::merger_phase::ready&&main.current()==current&&w.reserved_bytes()==held&&original.unchanged(*donor));
    for(unsigned i=0;i<2;++i)CHECK(r.last.evaluation_last.jobs[i].begun&&r.last.evaluation_last.jobs[i].rolled_back&&
      r.last.evaluation_last.jobs[i].assignment.verified&&!r.last.evaluation_last.jobs[i].assignment.add_attempted&&
      r.last.common.phase.jobs[i].working.planned_additional_node_slots==258);
    CHECK(r.last.cost_last[0].attempted&&!r.last.cost_last[0].query.complete&&!r.last.common.replay_batches_attempted);released(r);
    REQUIRE(w.drop_graph(h.tree,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("baseline",h.merger,out,p,e)&&w.retire_merger(h.merger,retired,e));
    const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(aa::science(*g,aa::prefix(0))&&validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
void later_cap_prefix(const char* base,const char* source){
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));
    const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);fitch_test::frozen original{*donor};
    const larch3::object_handle trees[]{h.tree,h.tree};auto s=selection();s.pair_cap=20;report_type r{};
    // Literal CT traversal has R2=20 pairs/best4->7 and R4=32/best4->9.
    CHECK(!w.collect_merger_auto_radii(h.merger,trees,2,12,s,ladder(2),r,e)&&!r.completed&&
      r.attempted_stages==2&&r.completed_stages==1&&r.stages[0].completed&&!r.stages[1].completed&&
      r.stages[0].radius==2&&r.stages[1].radius==4&&r.baseline_added==4&&r.alternatives_added==2&&
      r.public_add_attempts==6&&r.stages[0].alternatives_added==2&&!r.stages[1].alternatives_added&&
      r.last.common.baseline_added==2&&!r.last.evaluation_complete&&!r.last.evaluation_batches_attempted&&
      r.last.common.phase.search.failed==2&&r.last.common.status.phase==larch3::merger_phase::ready&&
      r.last.common.merge.graphs_added==7&&r.last.common.merge.add_calls==7&&original.unchanged(*donor));
    for(unsigned i=0;i<2;++i)CHECK(r.last.common.phase.jobs[i].working.planned_additional_node_slots==82&&
      !r.last.common.phase.jobs[i].working.trial_committed&&
      r.stages[1].initial_node_slots[i]==r.stages[0].final_node_slots[i]);released(r);no_query(r);
    REQUIRE(w.drop_graph(h.tree,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("prefix",h.merger,out,p,e)&&w.retire_merger(h.merger,retired,e));
    const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(collect_test::science(*g,2,1)&&validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
void later_native_poison(const char* base,const char* source){
  auto o=options();o.max_nodes=17;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,source,h,e));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.publish_merger_prepared("prior",h.merger,prior,publication,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};
    const auto current=main.current(),held=w.reserved_bytes();const larch3::object_handle trees[]{h.tree,h.tree};
    auto s=selection();s.pair_cap=64;report_type r{};
    // BASE+baseline14N; R2best adds3->17, R4best needs two more->19.
    CHECK(!w.collect_merger_auto_radii(h.merger,trees,2,12,s,ladder(2),r,e)&&r.attempted_stages==2&&r.completed_stages==1&&
      r.stages[0].completed&&!r.stages[1].completed&&r.baseline_added==4&&r.alternatives_added==2&&r.public_add_attempts==7&&
      r.stages[0].public_add_attempts==4&&r.stages[1].public_add_attempts==3&&r.last.evaluation_complete&&
      r.last.common.status.phase==larch3::merger_phase::failed&&r.last.common.status.nodes<=17&&
      r.last.common.merge.graphs_added==7&&r.last.common.merge.add_calls==8&&r.last.common.merge.add_failures==1&&
      r.last.common.replay_batches_attempted==1&&r.last.common.replay_batches_verified==1&&!r.last.common.replay_batches_completed&&
      !r.last.common.last.rank&&!r.last.common.last.added&&main.current()==current&&w.reserved_bytes()==held);released(r);no_query(r);
    for(unsigned i=0;i<2;++i)CHECK(r.last.selected[i][0].move.candidate_index==12&&r.last.selected[i][0].move.src==4&&
      r.last.selected[i][0].move.dst==9&&r.last.common.phase.jobs[i].working.planned_additional_node_slots==258&&
      r.last.common.last.jobs[i].begun&&r.last.common.last.jobs[i].rolled_back&&r.last.common.last.jobs[i].assignment.verified&&
      !r.last.common.last.jobs[i].assignment.added&&r.last.common.last.jobs[i].assignment.add_attempted==(i==0));
    CHECK(frozen.unchanged(*old));const auto poison=r.last.common.status;const auto saved=observe(main);
    CHECK(!w.collect_merger_auto_radii(h.merger,trees,2,12,s,ladder(),r,e)&&!r.last.common.attempted&&
      !r.attempted_stages&&same_owner(poison,r.last.common.status)&&same(saved,observe(main)));
    larch3::object_handle absent{};larch3::resident_merger_publish_report denied{};CHECK(!w.publish_merger("never",h.merger,absent,denied,e)&&!absent.owner);
    REQUIRE(w.drop_graph(h.tree,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h.merger,retired,e));
    CHECK(!retired.released.current_bytes&&frozen.unchanged(*old)&&validate_semantics(*old,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-weighted-radii-guards-XXXXXX";if(!mkdtemp(directory))return 1;
  char base[512]{},tree[512]{};snprintf(base,sizeof base,"%s/base.pb",directory);snprintf(tree,sizeof tree,"%s/tree.pb",directory);
  for(unsigned i=0;i<2;++i){memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?collect_test::selected_tree(g,{.memory=&memory},e):collect_test::emit(g,{.memory=&memory},e))||!save_native(g,i?tree:base,writer,e))return 1;}
  scalar_and_stop(base,tree);one_stage_compatibility(base,tree);bound_aliases_and_full_slots(base,tree);
  constexpr bool flags[]{false,true};for(bool enabled:flags)for(bool enough:flags)held_limits(base,tree,enabled,enough);
  query_barrier(base,tree);later_cap_prefix(base,tree);later_native_poison(base,tree);
  CHECK(!unlink(base)&&!unlink(tree)&&!rmdir(directory));
  if(!failures)printf("weighted radius guards pass: S1/64 aliases/full16/held/history/stop/query/later CAP/chosen-prefix poison/source-free; caller=%zu bytes\n",sizeof(report_type));
  return failures?1:0;
}
