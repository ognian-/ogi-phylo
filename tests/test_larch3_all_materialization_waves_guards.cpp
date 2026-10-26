#include "weighted_radii_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using operation=larch3::automatic_run_options;
using state=larch3::automatic_run_state;
using chunk=larch3::resident_merger_auto_chunk_report;
using status=larch3::resident_merger_optimize_status_report;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"ALL materialization wave guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T> struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& x){memcpy(bytes,&x,sizeof x);}bool matches(const T& x)const{return !memcmp(bytes,&x,sizeof x);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_owner(const status& a,const status& b){return a.current_revision==b.current_revision&&a.status.phase==b.status.phase&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges&&
  a.status.problem==b.status.problem&&a.status.problem_offset==b.status.problem_offset&&!memcmp(&a.status.merger,&b.status.merger,sizeof a.status.merger);}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
constexpr uint64_t indices[]{16,23,32,39,48,55},sources[]{4,5,6,7,8,9},destinations[]{5,4,7,6,9,8};
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=768*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
operation policy(uint64_t lanes=4){operation p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=10;
  n.move_policy=larch3::automatic_move_policy::all_profitable;n.source_bytes=n.initial_tree_bytes=16*mib;
  n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;n.selection.selection_seed=1979;n.selection.radius=2;n.selection.pair_cap=64;
  n.radii.max_stages=1;auto& q=n.radii.scoring;q.parsimony_coefficient=1;q.novelty_coefficient=0;q.delta_ceiling=-1;q.max_moves=0;q.query_bytes=__UINT64_MAX__;
  q.evaluation_lanes=lanes;q.evaluation_work_bytes=8*mib;q.evaluation_output_bytes=16*mib;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
void unweighted(const chunk& r){const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& q=d.evaluation_waves;
  CHECK(!d.evaluation_complete&&!d.captured&&!d.partition_prefix&&!d.evaluation_batches_attempted&&!d.evaluation_batches_verified&&!d.evaluation_batches_completed&&
    !d.queries&&!d.evaluation_last.eligible&&!q.queries&&!q.evaluated&&!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&
    !d.common.controller.current_bytes&&!q.working.current_bytes&&!q.assigned.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&
    !d.generation.scoring.current_bytes&&!d.verification.scoring.current_bytes);
  for(unsigned i=0;i<4;++i){CHECK(!d.evaluated[i]&&!d.negative[i]&&!d.selected_count[i]&&!d.cost_last[i].attempted&&!d.query[i].limit_bytes&&!d.query[i].allocations&&
      !n.initial_trees[i].current_bytes&&!d.common.working[i].current_bytes&&!d.common.assigned[i].current_bytes&&!d.common.extracted[i].current_bytes&&
      !q.last[i].term.attempted&&!q.last[i].term.query.attempted);
    for(const auto& recipe:d.selected[i])CHECK(recipe.move.candidate_index==spr_no_id&&!recipe.cost&&!recipe.novel_partitions);}
  for(uint64_t i=0;i<n.last.attempted_stages;++i)CHECK(!n.last.stages[i].evaluated&&!n.last.stages[i].negative&&!n.last.stages[i].selected&&!n.last.stages[i].evaluation_batches);}
void budgets(const chunk& r,uint64_t lanes,uint64_t output){const auto& q=r.work.rounds.last.last.evaluation_waves;
  CHECK(q.lanes==lanes&&q.lane_reserved_bytes==lanes*(8*mib+output)&&q.working.owners==lanes&&q.assigned.owners==lanes&&
    q.working.limit_bytes==lanes*8*mib&&q.assigned.limit_bytes==lanes*output&&!q.working.current_bytes&&!q.assigned.current_bytes);unweighted(r);}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,const operation& p,uint64_t count,errc code){
  error e{};status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const saved owned{before.state};const auto memory=observe(main);const auto reserved=w.reserved_bytes();
  state fresh{};const saved old{fresh};chunk r{};CHECK(!w.collect_merger_auto_chunk(h,12,count,p,fresh,r,e)&&!r.admitted&&e.code==code&&old.matches(fresh)&&
    !r.work.public_add_attempts&&!r.work.rounds.initial.snapshot.attempted&&same(memory,observe(main))&&w.reserved_bytes()==reserved);
  REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(owned.matches(after.state)&&same_owner(before,after));unweighted(r);}
void admission_and_stop(const char* path){
  memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));chunk r{};REQUIRE(w.begin_merger_automatic(h,12,policy(1),r,e));
    for(unsigned i=0;i<8;++i){auto p=policy();auto& q=p.rounds.radii.scoring;uint64_t count=1;
      if(i==0)q.evaluation_lanes=0;if(i==1)q.evaluation_lanes=5;if(i==2)count=2;if(i==3)q.evaluation_work_bytes=0;if(i==4)q.evaluation_output_bytes=0;
      if(i==5)q.evaluation_work_bytes=__UINT64_MAX__;if(i==6)q.evaluation_output_bytes=__UINT64_MAX__;
      if(i==7){q.evaluation_work_bytes=__UINT64_MAX__/4;q.evaluation_output_bytes=1;}
      cheap(w,main,h,p,count,i<5?errc::resource_limit:errc::overflow);}
    auto noncanonical=policy();noncanonical.rounds.radii.scoring.parsimony_coefficient=0;cheap(w,main,h,noncanonical,1,errc::invalid_graph);
    REQUIRE(stop.request_stop());cheap(w,main,h,policy(),1,errc::unsupported);
  }CHECK(!main.current());}
void binding(const char* path){
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));chunk r{};
    state cursor{};auto p=policy();REQUIRE(w.collect_merger_auto_chunk(h,12,1,p,cursor,r,e));unweighted(r);
    for(unsigned i=0;i<3;++i){auto bad=cursor;auto& q=bad.operation.rounds.radii.scoring;if(i==0)q.evaluation_lanes=1;if(i==1)++q.evaluation_work_bytes;if(i==2)++q.evaluation_output_bytes;
      const saved old{bad};const auto memory=observe(main);status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));
      CHECK(!w.collect_merger_auto_chunk(h,12,1,p,bad,r,e)&&!r.admitted&&e.code==errc::invalid_graph&&old.matches(bad)&&same(memory,observe(main))&&!r.work.public_add_attempts);
      REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(same_owner(before,after));unweighted(r);}
  }CHECK(!main.current());}
void reservation_and_serial(const char* path,unsigned mode){
  auto o=options();if(mode<2)o.aggregate_bytes=232*mib-uint64_t(mode==0);memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=policy(mode==2?1:2);
    if(mode==2)p.rounds.radii.scoring.evaluation_work_bytes=p.rounds.radii.scoring.evaluation_output_bytes=__UINT64_MAX__;
    state cursor{};chunk r{};const auto memory=observe(main);const auto held=w.reserved_bytes();
    CHECK(held==96*mib&&w.collect_merger_auto_chunk(h,12,1,p,cursor,r,e)==bool(mode)&&
      r.work.rounds.reserved_bytes==(mode==2?184*mib:232*mib)&&main.current()==memory.current&&w.reserved_bytes()==held);
    if(!mode)CHECK(!r.admitted&&e.code==errc::resource_limit&&!cursor.progress.initialized&&!r.work.public_add_attempts&&same(memory,observe(main)));
    else{const auto& c=r.work.rounds.last.last.common;CHECK(r.admitted&&r.completed&&c.baseline_added==1&&c.alternatives_added==6&&
        r.work.public_add_attempts==7&&c.merge.graphs_added==8&&!c.merge.add_failures);
      if(mode==1){budgets(r,2,16*mib);CHECK(c.replay_batches_attempted==3&&c.replay_batches_verified==3&&c.replay_batches_completed==3);}
      else{const auto& q=r.work.rounds.last.last.evaluation_waves;CHECK(!q.lanes&&!q.attempted&&!q.last_count&&!q.working.owners&&!q.assigned.owners);}}
    unweighted(r);
  }CHECK(!main.current());}
void failed_prefix(const char* path,bool add_failure){
  auto o=options();if(add_failure)o.max_nodes=14;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};
    larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);
    fitch_test::frozen frozen{*original};auto p=policy();if(!add_failure)p.rounds.radii.scoring.evaluation_output_bytes=1;
    chunk r{};const auto current=main.current(),reserved=w.reserved_bytes();
    CHECK(!w.begin_merger_automatic(h,12,p,r,e)&&r.admitted&&e.code==errc::resource_limit&&!r.completed&&r.after.failed&&r.after.terminal&&
      !r.after.next_iteration&&!r.after.completed_iterations&&r.after.attempted_iterations==1&&!r.after.objective_observed&&
      r.after.public_add_attempts==uint64_t(add_failure?6:1)&&main.current()==current&&w.reserved_bytes()==reserved&&frozen.unchanged(*original));
    const auto& d=r.work.rounds.last.last;const auto& c=d.common;const auto& q=d.evaluation_waves;const uint64_t count=add_failure?2:4,first=add_failure?4:0;
    CHECK(c.baseline_added==1&&c.alternatives_added==uint64_t(add_failure?4:0)&&c.replay_batches_attempted==uint64_t(add_failure?2:1)&&
      c.replay_batches_verified==uint64_t(add_failure?2:0)&&c.replay_batches_completed==uint64_t(add_failure?1:0)&&
      c.merge.graphs_added==uint64_t(add_failure?6:2)&&c.merge.add_calls==uint64_t(add_failure?7:2)&&c.merge.add_failures==uint64_t(add_failure)&&
      c.status.phase==(add_failure?larch3::merger_phase::failed:larch3::merger_phase::ready));
    CHECK(q.attempted==uint64_t(add_failure?2:1)&&q.verified==uint64_t(add_failure?2:0)&&q.completed==uint64_t(add_failure?1:0)&&
      q.generated==uint64_t(add_failure?6:0)&&q.initialized_lanes==uint64_t(add_failure?6:4)&&q.submitted==uint64_t(add_failure?6:4)&&
      q.succeeded==uint64_t(add_failure?6:0)&&q.failed==uint64_t(add_failure?0:4)&&!q.cancelled&&q.last_count==count&&
      q.last_source_id==12&&!q.last_stage&&!q.last_generation&&q.last_batch.started&&q.last_batch.submitted==count&&
      q.last_batch.succeeded==(add_failure?count:0)&&q.last_batch.failed==(add_failure?0:count)&&!q.last_batch.cancelled&&
      !c.last.batch.started&&!c.last.batch.submitted&&c.last.rank==first&&!c.last.added);
    for(uint64_t i=0;i<count;++i){const auto& lane=q.last[i];const auto& a=lane.replay.assignment;
      CHECK(lane.initialized&&lane.replay.eligible&&lane.replay.begun&&lane.replay.rolled_back&&
        lane.replay.selected.candidate_index==indices[first+i]&&lane.replay.selected.src==sources[first+i]&&lane.replay.selected.dst==destinations[first+i]&&
        lane.replay.selected.score==5&&!lane.replay.selected.ua_score&&lane.working.trial_started==1&&lane.working.trial_rolled_back==1&&!lane.working.trial_committed&&
        a.attempted&&a.verified==add_failure&&a.status==(add_failure?sampling_job_status::succeeded:sampling_job_status::failed)&&
        a.add_attempted==bool(add_failure&&!i)&&!a.added&&a.problem==((!add_failure||!i)?errc::resource_limit:errc::none));}
    for(uint64_t i=count;i<4;++i)CHECK(!q.last[i].initialized&&!q.last[i].replay.assignment.attempted);
    CHECK(c.last.jobs[0].selected.candidate_index==indices[first]&&c.last.jobs[0].assignment.add_attempted==add_failure&&!c.last.jobs[0].assignment.added&&
      !c.last.jobs[1].eligible&&!c.baseline[1].attempted);
    budgets(r,4,add_failure?16*mib:1);status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(s.initialized&&!s.stale&&s.usable==!add_failure&&
      s.state.progress.public_add_attempts==uint64_t(add_failure?6:1)&&s.state.progress.mutation_revision==s.current_revision);
    if(add_failure){cheap(w,main,h,policy(),1,errc::invalid_graph);larch3::object_handle denied{};larch3::resident_merger_publish_report no_publication{};
      CHECK(!w.publish_merger("poisoned",h,denied,no_publication,e)&&!denied.owner);}
    else{larch3::object_handle prefix{};larch3::resident_merger_prepared_publish_report prefix_report{};REQUIRE(w.publish_merger_prepared("prefix",h,prefix,prefix_report,e));
      const auto* graph=w.graph_view(prefix,e);REQUIRE(graph);CHECK(wr::science(*graph,star(),scratch,e,'h'));}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*original)&&wr::science(*original,star(),scratch,e,'h'));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){
  char directory[]="/tmp/ogi-all-materialization-wave-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  admission_and_stop(path);binding(path);for(unsigned mode=0;mode<3;++mode)reservation_and_serial(path,mode);failed_prefix(path,false);failed_prefix(path,true);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("strict ALL materialization guards pass: exact caps, canonical admission/binding, joined generation failure and ordered native ADD poison prefixes");
  return failures?1:0;
}
