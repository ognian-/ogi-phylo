#include "collect_all_fixture.hpp"
#include "weighted_radii_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ac=all_collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using best=larch3::resident_merger_auto_best_report;
using chunk=larch3::resident_merger_auto_chunk_report;
using state=larch3::automatic_run_state;
using status=larch3::resident_merger_optimize_status_report;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"evaluation wave guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T> struct saved {
  unsigned char bytes[sizeof(T)]{};explicit saved(const T& value){memcpy(bytes,&value,sizeof value);}
  bool matches(const T& value)const{return !memcmp(bytes,&value,sizeof value);}
};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_owner(const status& a,const status& b){return a.current_revision==b.current_revision&&a.status.phase==b.status.phase&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges&&
  a.status.problem==b.status.problem&&a.status.problem_offset==b.status.problem_offset&&a.status.retained.dirty==b.status.retained.dirty&&a.status.retained.intent_count==b.status.retained.intent_count&&
  !memcmp(&a.status.merger,&b.status.merger,sizeof a.status.merger);}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=768*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
larch3::automatic_clade_options selection(){larch3::automatic_clade_options s{};s.switch_after=__UINT64_MAX__;s.min_leaves=2;s.max_leaves=8;s.selection_seed=1979;s.radius=2;s.pair_cap=64;return s;}
larch3::weighted_collect_options operation(){larch3::weighted_collect_options p{};p.novelty_coefficient=-1;p.delta_ceiling=-1;p.query_bytes=16*mib;
  p.evaluation_lanes=2;p.evaluation_work_bytes=8*mib;p.evaluation_output_bytes=16*mib;return p;}
larch3::automatic_run_options run(bool waves){larch3::automatic_run_options p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=10;
  n.source_bytes=n.initial_tree_bytes=16*mib;n.selection=selection();n.radii.max_stages=1;n.radii.scoring=operation();
  if(!waves){n.radii.scoring.evaluation_lanes=1;n.radii.scoring.evaluation_work_bytes=n.radii.scoring.evaluation_output_bytes=0;}return p;}
struct inputs{larch3::merger_handle merger{};larch3::object_handle tree{};};
bool setup(larch3::workspace& w,const char* base,const char* path,inputs& h,error& e){larch3::object_handle seed{},source{},raw{},out[4]{};larch3::resident_merger_begin_report began{};
  if(!w.load("base",base,seed,e)||!w.begin_merger("builder",seed,h.merger,began,e)||!w.drop_graph(seed,e)||
    !w.load("source",path,source,e)||!w.sample("raw",source,1979,12,raw,e))return false;
  const larch3::resident_fitch_request request{raw,"assigned"};larch3::resident_fitch_report r{};
  if(!w.fitch_trees(&request,1,out,r,e)||!w.drop_graph(source,e)||!w.drop_graph(raw,e))return false;h.tree=out[0];return true;}
void retired(const best& r){const auto& waves=r.evaluation_waves;
  CHECK(!r.common.controller.current_bytes&&!r.parallel.working.current_bytes&&!r.parallel.scoring.current_bytes&&
    !r.generation.scoring.current_bytes&&!r.verification.scoring.current_bytes&&!waves.working.current_bytes&&!waves.assigned.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.common.extracted[i].current_bytes&&!r.common.working[i].current_bytes&&!r.common.assigned[i].current_bytes&&!r.query[i].current_bytes);}
void cheap(larch3::workspace& w,memory_budget& main,const inputs& h,size_t count,const larch3::weighted_collect_options& p,best& r,error& e){
  status before{},after{};REQUIRE(w.inspect_merger_automatic(h.merger,before,e));const saved cursor{before.state};const auto memory=observe(main);
  const auto held=w.reserved_bytes(),objects=w.object_count();const larch3::object_handle trees[]{h.tree,h.tree};
  CHECK(!w.collect_merger_auto_best(h.merger,trees,count,12,selection(),p,r,e)&&!r.common.attempted&&!r.common.baseline_added&&!r.common.alternatives_added&&
    !r.evaluation_complete&&!r.evaluation_batches_attempted&&same(memory,observe(main))&&w.reserved_bytes()==held&&w.object_count()==objects);
  error observation{};REQUIRE(w.inspect_merger_automatic(h.merger,after,observation));CHECK(cursor.matches(after.state)&&same_owner(before,after));retired(r);}
void invalid_profiles(const char* base,const char* source){
  memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,source,h,e));chunk initial{};
    REQUIRE(w.begin_merger_automatic(h.merger,12,run(false),initial,e));
    for(unsigned variant=0;variant<9;++variant){auto p=operation();size_t count=1;
      if(variant==0)p.evaluation_lanes=0;if(variant==1)p.evaluation_lanes=5;if(variant==2)count=5;
      if(variant==3)p.max_moves=0;if(variant==4)p.evaluation_work_bytes=0;if(variant==5)p.evaluation_output_bytes=0;
      if(variant==6)p.evaluation_work_bytes=__UINT64_MAX__;if(variant==7)p.evaluation_output_bytes=__UINT64_MAX__;
      if(variant==8){p.evaluation_work_bytes=__UINT64_MAX__/2;p.evaluation_output_bytes=1;}
      best r{};cheap(w,main,h,count,p,r,e);CHECK(e.code==(variant==3?errc::invalid_graph:variant<6?errc::resource_limit:errc::overflow));}
    auto all=run(true);all.rounds.move_policy=larch3::automatic_move_policy::all_profitable;
    all.rounds.radii.scoring.novelty_coefficient=0;all.rounds.radii.scoring.max_moves=0;
    state fresh{};chunk denied{};status before{},after{};REQUIRE(w.inspect_merger_automatic(h.merger,before,e));const saved cursor{before.state};const auto memory=observe(main);
    CHECK(!w.collect_merger_auto_chunk(h.merger,12,0,all,fresh,denied,e)&&!denied.admitted&&e.code==errc::resource_limit&&
      !denied.work.public_add_attempts&&!denied.work.rounds.initial.snapshot.attempted&&same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h.merger,after,e));CHECK(cursor.matches(after.state)&&same_owner(before,after));
    REQUIRE(stop.request_stop());best r{};cheap(w,main,h,1,operation(),r,e);CHECK(r.common.cancelled&&e.code==errc::unsupported);
  }CHECK(!main.current());}
void binding(const char* base,const char* source){
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));auto p=run(true);state cursor{};chunk r{};
    REQUIRE(w.collect_merger_auto_chunk(h.merger,12,1,p,cursor,r,e));retired(r.work.rounds.last.last);
    for(unsigned variant=0;variant<3;++variant){auto bad=cursor;auto& q=bad.operation.rounds.radii.scoring;
      if(variant==0)q.evaluation_lanes=1;if(variant==1)++q.evaluation_work_bytes;if(variant==2)++q.evaluation_output_bytes;
      const saved unchanged{bad};status before{},after{};REQUIRE(w.inspect_merger_automatic(h.merger,before,e));const auto memory=observe(main);
      CHECK(!w.collect_merger_auto_chunk(h.merger,12,1,p,bad,r,e)&&!r.admitted&&e.code==errc::invalid_graph&&unchanged.matches(bad)&&
        !r.work.rounds.initial.snapshot.attempted&&!r.work.public_add_attempts&&same(memory,observe(main)));
      REQUIRE(w.inspect_merger_automatic(h.merger,after,e));CHECK(same_owner(before,after));retired(r.work.rounds.last.last);}
  }CHECK(!main.current());}
void wave_budgets(const best& r,uint64_t work,uint64_t output){const auto& q=r.evaluation_waves;
  CHECK(q.lanes==2&&q.lane_reserved_bytes==2*(work+output)&&q.working.owners==2&&q.assigned.owners==2&&
    q.working.limit_bytes==2*work&&q.assigned.limit_bytes==2*output&&!q.working.current_bytes&&!q.assigned.current_bytes);retired(r);}
void exact_reservation(const char* base,const char* source,bool enough){
  auto o=options();o.aggregate_bytes=232*mib-uint64_t(!enough);memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,base,source,h,e));const auto before=observe(main);const auto held=w.reserved_bytes();best r{};
    CHECK(held==112*mib&&w.collect_merger_auto_best(h.merger,&h.tree,1,12,selection(),operation(),r,e)==enough&&
      r.common.reserved_bytes==232*mib&&main.current()==before.current&&w.reserved_bytes()==held);
    if(!enough)CHECK(e.code==errc::resource_limit&&!r.common.attempted&&!r.common.baseline_added&&same(before,observe(main))&&
      !r.evaluation_waves.working.owners&&!r.evaluation_waves.assigned.owners);
    else{CHECK(r.common.completed&&r.evaluation_complete&&r.common.baseline_added==1&&r.common.alternatives_added==1);
      wave_budgets(r,8*mib,16*mib);}
    retired(r);
  }CHECK(!main.current());}
void serial_ignored_caps(const char* base,const char* source){
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));auto p=operation();p.evaluation_lanes=1;
    p.evaluation_work_bytes=p.evaluation_output_bytes=__UINT64_MAX__;best r{};REQUIRE(w.collect_merger_auto_best(h.merger,&h.tree,1,12,selection(),p,r,e));
    const auto& q=r.evaluation_waves;CHECK(r.common.completed&&r.evaluation_complete&&r.common.reserved_bytes==184*mib&&
      !q.lanes&&!q.lane_reserved_bytes&&!q.attempted&&!q.initialized_lanes&&!q.submitted&&!q.last_count&&!q.working.owners&&!q.assigned.owners);retired(r);
  }CHECK(!main.current());}
void output_failure(const char* base,const char* source){
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,base,source,h,e));const auto* donor=w.graph_view(h.tree,e);REQUIRE(donor);
    fitch_test::frozen frozen{*donor};auto p=operation();p.evaluation_output_bytes=1;best r{};const auto current=main.current(),reserved=w.reserved_bytes();
    CHECK(!w.collect_merger_auto_best(h.merger,&h.tree,1,12,selection(),p,r,e)&&e.code==errc::resource_limit&&r.common.attempted&&!r.common.completed&&
      !r.evaluation_complete&&r.common.baseline_added==1&&!r.common.alternatives_added&&!r.common.replay_batches_attempted&&
      r.common.merge.graphs_added==2&&r.common.merge.add_calls==2&&!r.common.merge.add_failures&&r.common.status.phase==larch3::merger_phase::ready&&
      !r.evaluated[0]&&!r.negative[0]&&!r.selected_count[0]&&!r.queries&&r.captured&&main.current()==current&&w.reserved_bytes()==reserved&&frozen.unchanged(*donor));
    const auto& q=r.evaluation_waves;CHECK(q.attempted==1&&!q.verified&&!q.completed&&q.initialized_lanes==2&&q.submitted==2&&q.failed==2&&
      !q.succeeded&&!q.cancelled&&!q.generated&&!q.queries&&!q.evaluated&&q.last_count==2&&q.last_source_id==12&&!q.last_stage&&!q.last_generation&&
      q.last_batch.started&&q.last_batch.workers_requested==4&&q.last_batch.workers_used==2&&q.last_batch.submitted==2&&
      q.last_batch.failed==2&&!q.last_batch.succeeded&&!q.last_batch.cancelled&&!r.evaluation_last.batch.started&&!r.evaluation_last.batch.submitted);
    radius_walk_test::pair pairs[radius_walk_test::pair_capacity]{};size_t pair_count{};const auto literal=weighted_radii_test::fixed();
    REQUIRE(literal.enumerate(2,pairs,pair_count));uint64_t expected[2]{},eligible{};
    for(uint64_t i=0;i<pair_count;++i)if(pairs[i].valid&&pairs[i].score<4){REQUIRE(eligible<2);expected[eligible++]=i;}
    REQUIRE(pair_count==20&&eligible==2);
    for(unsigned i=0;i<2;++i){const auto& x=q.last[i];const auto& a=x.replay.assignment;
      const auto& pair=pairs[expected[i]];CHECK(x.initialized&&x.replay.eligible&&x.replay.begun&&x.replay.rolled_back&&
        x.replay.selected.candidate_index==expected[i]&&x.replay.selected.src==pair.src&&x.replay.selected.dst==pair.dst&&
        x.replay.selected.score==pair.score&&!x.replay.selected.ua_score&&
        a.attempted&&!a.verified&&a.status==sampling_job_status::failed&&a.problem==errc::resource_limit&&!a.add_attempted&&!a.added&&
        x.working.trial_started==1&&x.working.trial_rolled_back==1&&!x.working.trial_committed&&!x.term.attempted&&!x.term.query.attempted);}
    for(unsigned i=2;i<4;++i)CHECK(!q.last[i].initialized&&!q.last[i].replay.eligible&&!q.last[i].replay.assignment.attempted);
    CHECK(r.evaluation_last.rank==expected[0]&&r.evaluation_last.jobs[0].selected.candidate_index==expected[0]&&
      !r.evaluation_last.jobs[1].eligible&&!r.common.sources[1].owner&&!r.common.baseline[1].attempted);
    wave_budgets(r,8*mib,1);CHECK(!r.query[0].allocations&&!r.query[0].peak_bytes&&!r.cost_last[0].attempted);
    REQUIRE(w.drop_graph(h.tree,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};larch3::resident_merger_retire_report retired_owner{};
    REQUIRE(w.publish_merger_prepared("prefix",h.merger,out,pub,e)&&w.retire_merger(h.merger,retired_owner,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(!retired_owner.released.current_bytes&&ac::science(*g,ac::prefix(0))&&validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){
  CHECK(larch3::weighted_collect_options{}.evaluation_lanes==1&&!larch3::weighted_collect_options{}.evaluation_work_bytes&&!larch3::weighted_collect_options{}.evaluation_output_bytes);
  char directory[]="/tmp/ogi-evaluation-wave-guards-XXXXXX";if(!mkdtemp(directory))return 1;char base[512]{},tree[512]{};
  snprintf(base,sizeof base,"%s/base.pb",directory);snprintf(tree,sizeof tree,"%s/tree.pb",directory);
  for(unsigned i=0;i<2;++i){memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?ac::ct::selected_tree(g,{.memory=&memory},e):ac::ct::emit(g,{.memory=&memory},e))||!save_native(g,i?tree:base,writer,e))return 1;}
  invalid_profiles(base,tree);binding(base,tree);exact_reservation(base,tree,false);exact_reservation(base,tree,true);serial_ignored_caps(base,tree);output_failure(base,tree);
  CHECK(!unlink(base)&&!unlink(tree)&&!rmdir(directory));if(!failures)puts("evaluation wave guards pass: bounded opt-in admission, fixed saved caps, private LIMITs and joined OUTPUT failure with baseline-only prefix");
  return failures?1:0;
}
