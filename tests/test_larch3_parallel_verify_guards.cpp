#include "weighted_refresh_fixture.hpp"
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
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident parallel verify guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=512*mib;
  o.max_nodes=128;o.max_edges=512;o.merge_bytes=32*mib;o.output_bytes=16*mib;o.controller_bytes=16*mib;
  o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=1;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("base",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
larch3::automatic_run_options operation(){larch3::automatic_run_options p{};p.total_iterations=6;p.rounds.max_iterations=1;p.rounds.patience=10;
  p.rounds.selection.iteration=7;p.rounds.selection.switch_after=100;p.rounds.selection.min_leaves=2;p.rounds.selection.max_leaves=8;
  p.rounds.selection.selection_seed=1979;p.rounds.selection.radius=2;p.rounds.selection.pair_cap=64;
  p.rounds.radii.max_stages=1;p.rounds.radii.scoring.query_bytes=0;p.rounds.sample_seed=1979;
  p.rounds.source_bytes=p.rounds.initial_tree_bytes=16*mib;return p;}
void retired(const larch3::resident_merger_auto_chunk_report& r){const auto& n=r.work.rounds;const auto& b=n.last.last;
  CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!b.common.controller.current_bytes&&!b.verification.scoring.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!n.initial_trees[i].current_bytes&&!b.common.extracted[i].current_bytes&&!b.common.working[i].current_bytes&&!b.common.assigned[i].current_bytes);}
void one_group_and_exact_admission(const char* path,bool enough,bool refresh){auto o=options();o.fitch_verify_lanes=4;
  // MAIN64+MERGE32+CTRL16+COUNT2*(OUTPUT16+WORK8+ASSIGNED16+TREE16)
  // +CURRENT16+advertisedREFRESH16+ONE4*SCORE8 =288 MiB, independent of TOTAL/stages.
  o.aggregate_bytes=288*mib-uint64_t(!enough);memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();p.rounds.radii.refresh_whole=true;
    p.rounds.radii.refresh_seed=1979;p.rounds.radii.refresh_source_bytes=16*mib;p.rounds.radii.max_stages=refresh?2:1;
    larch3::automatic_run_state state{};larch3::resident_merger_auto_chunk_report r{};const auto live=main.current(),held=w.reserved_bytes();const auto saved=observe(main);
    CHECK(w.collect_merger_auto_chunk(h,12,2,p,state,r,e)==enough&&r.work.rounds.reserved_bytes==288*mib);
    const auto& v=r.work.rounds.last.last.verification;
    if(enough){CHECK(r.admitted&&r.completed&&state.progress.next_iteration==1&&v.lanes==4&&v.lane_reserved_bytes==32*mib&&
        v.attempted==(refresh?4u:2u)&&v.completed==v.attempted&&v.last_row==1&&v.last_generation==uint64_t(refresh)&&
        v.scoring.owners==4&&v.scoring.limit_bytes==32*mib&&!v.scoring.current_bytes&&v.scoring.allocations&&v.last.completed);
      CHECK(r.work.rounds.last.last.parallel.lanes==0);}
    else CHECK(!r.admitted&&!state.progress.initialized&&e.code==errc::resource_limit&&same(saved,observe(main)));
    CHECK(main.current()==live&&w.reserved_bytes()==held);retired(r);
  }CHECK(!main.current());}
void blocked_verification(const char* path){auto o=options();o.fitch_verify_lanes=4;o.score_bytes=1;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));
    larch3::automatic_run_state state{};larch3::resident_merger_auto_chunk_report r{};const auto p=operation();const auto live=main.current(),held=w.reserved_bytes();
    CHECK(!w.collect_merger_auto_chunk(h,12,2,p,state,r,e)&&r.admitted&&!r.completed&&e.code==errc::resource_limit&&
      state.progress.initialized&&state.progress.terminal&&state.progress.failed&&!state.progress.public_add_attempts&&!r.work.public_add_attempts&&
      !r.work.rounds.baseline_added&&!r.work.rounds.alternatives_added&&r.work.rounds.initial.sampling.succeeded==2);
    const auto& v=r.work.rounds.last.last.verification;CHECK(v.lanes==4&&v.lane_reserved_bytes==4&&v.attempted&&!v.completed&&
      v.last.started&&v.last.prepared&&!v.last.completed&&v.last.failed&&v.scoring.owners==4&&v.scoring.limit_bytes==4&&!v.scoring.current_bytes);
    for(unsigned i=0;i<2;++i)CHECK(!r.work.rounds.initial.rows[i].assigned);
    REQUIRE(w.inspect_merger(h,after,e));CHECK(after.phase==larch3::merger_phase::ready&&after.nodes==before.nodes&&after.edges==before.edges&&
      r.work.rounds.merge.graphs_added==1&&main.current()==live&&w.reserved_bytes()==held);retired(r);
  }CHECK(!main.current());}
void default_and_limits(const char* path,unsigned variant){auto o=options();ogi::stop_source stop{};o.cancellation=stop.get_token();
  if(variant==0)o.score_bytes=0;if(variant==1)o.score_bytes=__UINT64_MAX__;if(variant==2)o.fitch_verify_lanes=0;
  if(variant==3)o.fitch_verify_lanes=65;if(variant==4){o.fitch_verify_lanes=4;o.score_bytes=0;}if(variant==5){o.fitch_verify_lanes=4;o.score_bytes=__UINT64_MAX__;}
  if(variant==6)o.fitch_verify_lanes=4;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));if(variant==6)REQUIRE(stop.request_stop());
    auto p=operation();larch3::automatic_run_state state{};larch3::resident_merger_auto_chunk_report r{};const auto before=observe(main);
    const bool okay=variant<2;CHECK(w.collect_merger_auto_chunk(h,12,1,p,state,r,e)==okay);const auto& v=r.work.rounds.last.last.verification;
    if(okay)CHECK(r.completed&&r.admitted&&state.progress.next_iteration==1&&!v.lanes&&!v.attempted&&!v.scoring.owners&&!v.scoring.limit_bytes);
    else CHECK(!r.admitted&&!state.progress.initialized&&same(before,observe(main))&&!v.attempted&&!v.scoring.owners);retired(r);
  }CHECK(!main.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-resident-parallel-verify-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/ct.pb",directory);
  {memory_budget source{32*mib},writer{8*mib};graph g{};error e{};if(!collect_test::emit(g,{.memory=&source},e)||!save_native(g,path,writer,e))return 1;}
  one_group_and_exact_admission(path,false,false);one_group_and_exact_admission(path,true,false);one_group_and_exact_admission(path,true,true);blocked_verification(path);
  for(unsigned i=0;i<7;++i)default_and_limits(path,i);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("resident parallel verify guards passed: ONE all-lane scratch group COUNT2/TOTAL6/real-refresh, advertised-unused refresh, exact288MiB/-1, default1/no extra group, invalid limits/cancel, failed verification cannot publish baseline/import and owners retire");return failures?1:0;}
