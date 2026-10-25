#include "weighted_refresh_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"resident parallel generation guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=512*mib;o.emission=fitch_emission::transition_journal;
  o.max_nodes=128;o.max_edges=512;o.merge_bytes=32*mib;o.output_bytes=16*mib;o.controller_bytes=16*mib;
  o.working_bytes=o.score_bytes=o.seed_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=1;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("base",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
larch3::automatic_run_options operation(){larch3::automatic_run_options p{};p.total_iterations=6;p.rounds.max_iterations=1;p.rounds.patience=10;
  p.rounds.selection.iteration=7;p.rounds.selection.switch_after=100;p.rounds.selection.min_leaves=2;p.rounds.selection.max_leaves=8;
  p.rounds.selection.selection_seed=1979;p.rounds.selection.radius=2;p.rounds.selection.pair_cap=64;p.rounds.sample_seed=1979;
  p.rounds.radii.max_stages=1;p.rounds.radii.scoring.query_bytes=0;p.rounds.source_bytes=p.rounds.initial_tree_bytes=16*mib;return p;}
void retired(const larch3::resident_merger_auto_chunk_report& r){const auto& n=r.work.rounds;const auto& b=n.last.last;
  CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!b.common.controller.current_bytes&&!b.generation.scoring.current_bytes&&!b.verification.scoring.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!n.initial_trees[i].current_bytes&&!b.common.extracted[i].current_bytes&&!b.common.working[i].current_bytes&&!b.common.assigned[i].current_bytes);}
void one_max_group(const char* path,uint64_t generation,uint64_t verification,bool enough,bool refresh){auto o=options();o.fitch_generate_lanes=generation;o.fitch_verify_lanes=verification;
  const auto shared=generation>verification?generation:verification;const auto extra=shared>1?shared*8*mib:0;const auto reservation=256*mib+extra;
  // COUNT2, advertisedREFRESH16 and TOTAL6 do not multiply the max(G,V) group.
  o.aggregate_bytes=reservation-uint64_t(!enough);memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=operation();p.rounds.radii.refresh_whole=true;p.rounds.radii.refresh_seed=1979;
    p.rounds.radii.refresh_source_bytes=16*mib;p.rounds.radii.max_stages=refresh?2:1;larch3::automatic_run_state state{};larch3::resident_merger_auto_chunk_report r{};
    const auto live=main.current(),held=w.reserved_bytes();const auto before=observe(main);CHECK(w.collect_merger_auto_chunk(h,12,2,p,state,r,e)==enough&&r.work.rounds.reserved_bytes==reservation);
    const auto& g=r.work.rounds.last.last.generation;const auto& v=r.work.rounds.last.last.verification;const uint64_t calls=refresh?4:2;
    if(enough){CHECK(r.admitted&&r.completed&&state.progress.next_iteration==1);
      if(generation>1)CHECK(g.lanes==generation&&g.shared_lanes==shared&&g.lane_reserved_bytes==extra&&g.attempted==calls&&g.completed==calls&&g.last_row==1&&
        g.last_generation==uint64_t(refresh)&&g.scoring.owners==shared&&g.scoring.limit_bytes==extra&&!g.scoring.current_bytes&&g.scoring.allocations&&g.last.completed&&!v.scoring.owners);
      else CHECK(!g.lanes&&!g.attempted&&!g.scoring.owners);
      if(verification>1)CHECK(v.attempted==calls&&v.completed==calls&&v.last.completed);else CHECK(!v.attempted);
      if(generation==1&&verification>1)CHECK(v.scoring.owners==shared&&v.scoring.limit_bytes==extra);
    }else CHECK(!r.admitted&&!state.progress.initialized&&e.code==errc::resource_limit&&same(before,observe(main)));
    CHECK(main.current()==live&&w.reserved_bytes()==held);retired(r);
  }CHECK(!main.current());}
void failed_generation_barrier(const char* path,bool zero_cap){auto o=options();o.fitch_generate_lanes=o.fitch_verify_lanes=4;if(zero_cap)o.max_journal_entries=0;else o.score_bytes=1;
  memory_budget main{64*mib};error e{};{larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));
    auto p=operation();larch3::automatic_run_state state{};larch3::resident_merger_auto_chunk_report r{};const auto live=main.current(),held=w.reserved_bytes();
    CHECK(!w.collect_merger_auto_chunk(h,12,2,p,state,r,e)&&r.admitted&&!r.completed&&e.code==errc::resource_limit&&state.progress.failed&&state.progress.terminal&&
      !state.progress.public_add_attempts&&!r.work.public_add_attempts&&!r.work.rounds.baseline_added&&!r.work.rounds.alternatives_added&&r.work.rounds.initial.sampling.succeeded==2);
    const auto& g=r.work.rounds.last.last.generation;CHECK(g.attempted&&!g.completed&&g.last.started&&g.last.prepared&&!g.last.completed&&g.scoring.owners==4&&!g.scoring.current_bytes&&
      !r.work.rounds.last.last.verification.attempted&&!r.work.rounds.last.last.verification.scoring.owners);
    for(unsigned i=0;i<2;++i)CHECK(!r.work.rounds.initial.rows[i].assigned);REQUIRE(w.inspect_merger(h,after,e));
    CHECK(after.phase==larch3::merger_phase::ready&&after.nodes==before.nodes&&after.edges==before.edges&&r.work.rounds.merge.graphs_added==1&&main.current()==live&&w.reserved_bytes()==held);retired(r);
  }CHECK(!main.current());}
void defaults_and_policy(const char* path,unsigned variant){auto o=options();ogi::stop_source stop{};o.cancellation=stop.get_token();
  if(variant<2){o.emission=fitch_emission::two_pass;o.max_journal_entries=0;o.score_bytes=variant?__UINT64_MAX__:0;}
  if(variant==2)o.fitch_generate_lanes=0;if(variant==3)o.fitch_generate_lanes=65;
  if(variant==4){o.fitch_generate_lanes=4;o.emission=fitch_emission::two_pass;}if(variant==5){o.fitch_generate_lanes=4;o.score_bytes=0;}
  if(variant==6){o.fitch_generate_lanes=4;o.score_bytes=__UINT64_MAX__;}if(variant==7)o.fitch_generate_lanes=4;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));if(variant==7)REQUIRE(stop.request_stop());auto p=operation();
    larch3::automatic_run_state state{};larch3::resident_merger_auto_chunk_report r{};const auto before=observe(main);const bool okay=variant<2;
    CHECK(w.collect_merger_auto_chunk(h,12,1,p,state,r,e)==okay);const auto& g=r.work.rounds.last.last.generation;
    if(okay)CHECK(r.completed&&r.admitted&&state.progress.next_iteration==1&&!g.lanes&&!g.attempted&&!g.scoring.owners&&!r.work.rounds.last.last.verification.attempted);
    else CHECK(!r.admitted&&!state.progress.initialized&&same(before,observe(main))&&!g.attempted&&!g.scoring.owners);retired(r);
  }CHECK(!main.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-resident-generation-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/ct.pb",directory);
  {memory_budget source{32*mib},writer{8*mib};graph g{};error e{};if(!collect_test::emit(g,{.memory=&source},e)||!save_native(g,path,writer,e))return 1;}
  one_max_group(path,2,4,false,false);one_max_group(path,2,4,true,false);one_max_group(path,2,4,true,true);one_max_group(path,4,2,true,true);one_max_group(path,4,1,true,true);one_max_group(path,1,4,true,true);
  failed_generation_barrier(path,false);failed_generation_barrier(path,true);for(unsigned i=0;i<8;++i)defaults_and_policy(path,i);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("resident generation guards passed: max(G,V) once not G+V/COUNT/stages/TOTAL, shared phase budget retirement/real refresh, global cap/quota cannot import, G1 policy exact and cheap invalid/cancel");return failures?1:0;}
