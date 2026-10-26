#include "collect_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace aa=all_collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"weighted best guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
using report_type=larch3::resident_merger_auto_best_report;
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
  o.radius=3;o.pair_cap=28;return o;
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
void released(const report_type& r){
  CHECK(!r.common.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.common.extracted[i].current_bytes&&!r.common.working[i].current_bytes&&
    !r.common.assigned[i].current_bytes&&!r.query[i].current_bytes);
}
void no_query(const report_type& r){
  CHECK(!r.captured&&!r.queries);
  for(unsigned i=0;i<4;++i)CHECK(!r.query[i].limit_bytes&&!r.query[i].allocations&&!r.query[i].peak_bytes&&
    !r.query[i].tracked_copy_bytes&&!r.cost_last[i].query.attempted);
}
void cost_boundaries(){
  using larch3::weighted_collect_detail::cost;error e{};int64_t delta=91,combined=92;
  CHECK(cost(__UINT64_MAX__,__UINT64_MAX__-1,0,1,0,delta,combined,e)&&delta==-1&&combined==-1);
  CHECK(cost(__UINT64_MAX__-1,__UINT64_MAX__,0,1,0,delta,combined,e)&&delta==1&&combined==1);
  CHECK(cost(1,0,1,1,1,delta,combined,e)&&delta==-1&&!combined);
  CHECK(cost(0,0,__UINT64_MAX__,0,0,delta,combined,e)&&!delta&&!combined);
  CHECK(cost(uint64_t{1}<<63,0,0,1,0,delta,combined,e)&&delta==(-__INT64_MAX__-1)&&combined==delta);
  // Synthetic arithmetic boundaries, not a claim about graph-scale novelty.
  CHECK(cost(0,0,uint64_t{1}<<63,0,-1,delta,combined,e)&&!delta&&combined==(-__INT64_MAX__-1));
  struct overflow{uint64_t baseline,candidate,novel;int32_t parsimony,node;};
  const overflow cases[]{{0,uint64_t(__INT64_MAX__),0,2,0},{uint64_t(__INT64_MAX__),0,0,(-__INT32_MAX__-1),0},
    {0,0,__UINT64_MAX__,0,1},{0,1,uint64_t(__INT64_MAX__),1,1},{0,0,uint64_t{1}<<33,0,__INT32_MAX__},
    {0,0,uint64_t{1}<<63,0,1},{0,0,(uint64_t{1}<<63)+1,0,-1}};
  for(const auto& c:cases){delta=91;combined=92;CHECK(!cost(c.baseline,c.candidate,c.novel,c.parsimony,c.node,delta,combined,e)&&
    e.code==errc::overflow&&delta==91&&combined==92);}
}
void cheap(larch3::workspace& w,memory_budget& main,const inputs& h,size_t count,uint64_t start,
           const larch3::automatic_clade_options& select,const larch3::weighted_collect_options& op){
  error e{};larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));
  const auto saved=observe(main);const auto held=w.reserved_bytes(),objects=w.object_count();report_type r{};
  const larch3::object_handle trees[]{h.tree,h.tree,h.tree,h.tree};
  CHECK(!w.collect_merger_auto_best(h.merger,trees,count,start,select,op,r,e)&&!r.common.attempted&&
    !r.common.baseline_added&&!r.common.alternatives_added&&!r.evaluation_complete&&!r.evaluation_batches_attempted&&
    same(saved,observe(main))&&w.reserved_bytes()==held&&w.object_count()==objects);
  REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same_owner(before,after));released(r);
}
void scalar_admission(const char* base,const char* source){
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));auto s=selection(),bad_s=s;auto o=operation();
    cheap(w,main,h,0,12,s,o);cheap(w,main,h,5,12,s,o);cheap(w,main,h,2,__UINT64_MAX__,s,o);
    o.max_moves=0;cheap(w,main,h,2,12,s,o);o.max_moves=51;cheap(w,main,h,2,12,s,o);
    o=operation();bad_s.novelty.novelty_penalty=1;cheap(w,main,h,2,12,bad_s,o);
    bad_s=s;bad_s.radius=0;cheap(w,main,h,2,12,bad_s,o);
    bad_s=s;bad_s.pair_cap=uint64_t(__INT64_MAX__)/8;o.max_moves=4;cheap(w,main,h,2,12,bad_s,o);
    o=operation(1,0);cheap(w,main,h,2,12,s,o);o=operation(-1,__UINT64_MAX__);cheap(w,main,h,2,12,s,o);
  }CHECK(!main.current());
}
void aliases_domain_and_full_slots(const char* base,const char* source){
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);
    fitch_test::frozen original{*donor};report_type r{};r.common.sources[0]=r.common.sources[1]=h.tree;
    r.common.operation=selection();r.common.operation.novelty={0,__UINT64_MAX__};
    r.operation=operation(0,__UINT64_MAX__);r.common.before.handle=h.merger;
    REQUIRE(w.collect_merger_auto_best(r.common.before.handle,r.common.sources,2,12,r.common.operation,r.operation,r,e));
    CHECK(r.evaluation_complete&&r.common.completed&&r.common.baseline_added==2&&r.common.alternatives_added==2&&
      r.selected_count[0]==1&&r.selected_count[1]==1&&r.common.replay_batches_completed==1&&r.operation.query_bytes==__UINT64_MAX__);
    for(unsigned i=0;i<2;++i){const auto& work=r.common.phase.jobs[i].working;
      CHECK(work.planned_additional_node_slots==57&&work.node_slots<=work.initial_nodes+57&&work.edge_slots<=work.initial_edges+4*57);}
    released(r);no_query(r);CHECK(original.unchanged(*donor));
    const larch3::object_handle trees[]{h.tree,h.tree};auto restrictive=operation();restrictive.delta_ceiling=(-__INT64_MAX__-1);
    REQUIRE(w.collect_merger_auto_best(h.merger,trees,2,12,selection(),restrictive,r,e));
    CHECK(r.common.completed&&r.evaluation_complete&&!r.evaluation_batches_attempted&&!r.evaluated[0]&&!r.evaluated[1]&&
      !r.selected_count[0]&&!r.selected_count[1]&&!r.common.alternatives_added);released(r);no_query(r);
    larch3::object_handle held[15]{};
    for(unsigned i=0;i<15;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,source,held[i],e));}
    auto all=restrictive;all.all_scored=true;all.max_moves=4;const auto current=main.current(),reserved=w.reserved_bytes();
    REQUIRE(w.collect_merger_auto_best(h.merger,trees,2,12,selection(),all,r,e));
    CHECK(r.evaluation_complete&&r.common.completed&&r.evaluated[0]>0&&r.evaluated[1]>0&&
      r.selected_count[0]==4&&r.selected_count[1]==4&&r.common.alternatives_added==8&&w.object_count()==16&&
      main.current()==current&&w.reserved_bytes()==reserved);
    for(unsigned i=0;i<2;++i)CHECK(r.common.phase.jobs[i].working.planned_additional_node_slots==60);
    released(r);no_query(r);CHECK(original.unchanged(*donor));
    for(auto handle:held)REQUIRE(w.drop_graph(handle,e));REQUIRE(w.drop_graph(h.tree,e));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};REQUIRE(w.publish_merger_prepared("owned",h.merger,out,p,e));
    const auto* g=w.graph_view(out,e);REQUIRE(g);larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h.merger,retired,e));
    CHECK(validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
void held_query_limits(const char* base,const char* source,bool enabled,bool enough){
  auto o=options();const uint64_t exact=(enabled?240:208)*mib;o.aggregate_bytes=exact-!enough;
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,source,h,e));
    const larch3::object_handle trees[]{h.tree,h.tree};larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));
    const auto saved=observe(main);const auto held=w.reserved_bytes();report_type r{};
    const auto op=operation(enabled?-1:0,enabled?16*mib:__UINT64_MAX__);
    CHECK(w.collect_merger_auto_best(h.merger,trees,2,12,selection(),op,r,e)==enough&&r.common.reserved_bytes==exact&&
      w.reserved_bytes()==held&&main.current()==saved.current);released(r);
    if(!enough){CHECK(!r.common.attempted&&!r.common.baseline_added&&!r.evaluation_batches_attempted&&same(saved,observe(main)));
      REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same_owner(before,after));}
    else{
      CHECK(r.common.completed&&r.evaluation_complete&&r.common.baseline_added==2);
      if(enabled)CHECK(r.captured&&r.queries>0&&r.query[0].limit_bytes==16*mib&&r.query[1].limit_bytes==16*mib&&r.query[0].allocations);
    }
    if(!enabled)no_query(r);
  }CHECK(!main.current());
}
void evaluation_barrier(const char* base,const char* source,bool incomplete){
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);
    fitch_test::frozen original{*donor};const auto current=main.current(),held=w.reserved_bytes();const larch3::object_handle trees[]{h.tree,h.tree};
    auto select=selection();if(incomplete)select.pair_cap=27;report_type r{};
    CHECK(!w.collect_merger_auto_best(h.merger,trees,2,12,select,operation(1,incomplete?16*mib:1),r,e)&&
      r.common.attempted&&!r.common.completed&&!r.evaluation_complete&&r.common.baseline_added==2&&
      !r.common.alternatives_added&&!r.common.replay_batches_attempted&&r.common.status.phase==larch3::merger_phase::ready&&
      main.current()==current&&w.reserved_bytes()==held&&original.unchanged(*donor));released(r);
    if(incomplete)CHECK(r.common.phase.search.failed==2&&!r.evaluation_batches_attempted&&!r.queries);
    else{
      CHECK(e.code==errc::resource_limit&&r.evaluation_batches_attempted==1&&r.evaluation_batches_verified==1&&
        !r.evaluation_batches_completed&&r.evaluation_last.batch.succeeded==2&&r.cost_last[0].attempted&&!r.cost_last[0].query.complete);
      for(unsigned i=0;i<2;++i)CHECK(r.evaluation_last.jobs[i].begun&&r.evaluation_last.jobs[i].rolled_back&&
        r.evaluation_last.jobs[i].assignment.verified&&!r.evaluation_last.jobs[i].assignment.add_attempted);
    }
    REQUIRE(w.drop_graph(h.tree,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
    REQUIRE(w.publish_merger_prepared("prefix",h.merger,out,p,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h.merger,retired,e));
    CHECK(aa::science(*g,aa::prefix(0))&&validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
void chosen_prefix_and_poison(const char* base,const char* source){
  auto o=options();o.max_nodes=17;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,source,h,e));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.publish_merger_prepared("prior",h.merger,prior,publication,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);
    fitch_test::frozen frozen{*old};const auto current=main.current(),held=w.reserved_bytes();const larch3::object_handle trees[]{h.tree,h.tree};
    auto op=operation();op.max_moves=2;report_type r{};
    CHECK(!w.collect_merger_auto_best(h.merger,trees,2,12,selection(),op,r,e)&&r.evaluation_complete&&
      r.selected_count[0]==2&&r.selected_count[1]==2&&r.common.baseline_added==2&&r.common.alternatives_added==2&&
      r.common.replay_batches_attempted==2&&r.common.replay_batches_verified==2&&r.common.replay_batches_completed==1&&
      r.common.last.rank==1&&!r.common.last.added&&r.common.last.batch.succeeded==2&&
      r.common.status.phase==larch3::merger_phase::failed&&r.common.status.nodes<=17&&
      r.common.merge.graphs_added==5&&r.common.merge.add_calls==6&&r.common.merge.add_failures==1&&
      main.current()==current&&w.reserved_bytes()==held);released(r);no_query(r);
    for(unsigned i=0;i<2;++i)CHECK(r.selected[i][0].move.candidate_index==10&&r.selected[i][1].move.candidate_index==8&&
      r.common.phase.jobs[i].working.planned_additional_node_slots==58&&r.common.last.jobs[i].begun&&
      r.common.last.jobs[i].rolled_back&&r.common.last.jobs[i].assignment.verified&&!r.common.last.jobs[i].assignment.added&&
      r.common.last.jobs[i].assignment.add_attempted==(i==0));
    CHECK(frozen.unchanged(*old));const auto poison=r.common.status;const auto saved=observe(main);
    CHECK(!w.collect_merger_auto_best(h.merger,trees,2,12,selection(),op,r,e)&&!r.common.attempted&&
      same_owner(poison,r.common.status)&&same(saved,observe(main)));
    larch3::object_handle absent{};larch3::resident_merger_publish_report denied{};
    CHECK(!w.publish_merger("never",h.merger,absent,denied,e)&&!absent.owner);
    REQUIRE(w.drop_graph(h.tree,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h.merger,retired,e));
    CHECK(frozen.unchanged(*old)&&validate_semantics(*old,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-weighted-best-guards-XXXXXX";if(!mkdtemp(directory))return 1;
  char base[512]{},tree[512]{};snprintf(base,sizeof base,"%s/base.pb",directory);snprintf(tree,sizeof tree,"%s/tree.pb",directory);
  for(unsigned i=0;i<2;++i){memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?collect_test::selected_tree(g,{.memory=&memory},e):collect_test::emit(g,{.memory=&memory},e))||
       !save_native(g,i?tree:base,writer,e))return 1;}
  cost_boundaries();scalar_admission(base,tree);aliases_domain_and_full_slots(base,tree);
  constexpr bool flags[]{false,true};for(bool enabled:flags)for(bool enough:flags)held_query_limits(base,tree,enabled,enough);
  evaluation_barrier(base,tree,true);evaluation_barrier(base,tree,false);chosen_prefix_and_poison(base,tree);
  CHECK(!unlink(base)&&!unlink(tree)&&!rmdir(directory));
  if(!failures)printf("weighted best guards passed: signed overflow/domain/aliases/full16/QUERY/history/evaluation barrier/chosen prefix/cleanup; caller=%zu bytes\n",sizeof(report_type));
  return failures?1:0;
}
