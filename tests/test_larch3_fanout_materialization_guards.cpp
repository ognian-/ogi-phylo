#include "weighted_radii_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"fanout materialization guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& value){memcpy(bytes,&value,sizeof value);}bool matches(const T& value)const{return !memcmp(bytes,&value,sizeof value);}};
byte_view text(const char* value){return {reinterpret_cast<const uint8_t*>(value),strlen(value)};}
// The scan-failed owner contains only the star and the reached AG endpoint.
// These roles and weights are independent of merge/runtime node numbering.
fc::model literal(bool endpoint=false){fc::model m{};m.nodes=endpoint?12:10;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  if(endpoint){fc::add(m,0,11,0,-0.0f);constexpr uint64_t children[]{10,3,4,5,7,8,9};constexpr float weights[]{1,3,4,5,7,8,9};
    for(unsigned i=0;i<7;++i)fc::add(m,11,children[i],i,weights[i]);fc::add(m,10,2,0,1);fc::add(m,10,6,1,1);}return m;}
larch3::workspace_options options(bool poison=false){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=1024*mib;o.max_nodes=poison?18:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
radius_spr_walk_options walk(){return {2,128,1,1979,0,0};}
radius_spr_collect_options collect(uint64_t cap=128){return {2,cap,6,radius_spr_collect_acceptance::strict_profitable};}
larch3::fanout_materialization_options material(){return {4,4*mib,16*mib};}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
void cheap(const char* path){memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),held=w.reserved_bytes();
    for(unsigned i=0;i<6;++i){auto m=material();size_t count=1;if(i==0)m.lanes=0;if(i==1)m.lanes=5;if(i==2)count=5;if(i==3)m.work_bytes=0;if(i==4)m.output_bytes=0;if(i==5)m.work_bytes=__UINT64_MAX__;
      larch3::resident_merger_walk_fanout_report r{};CHECK(!w.walk_merger_fanout(h,1979,16,count,walk(),collect(),m,r,e)&&!r.common.initial.attempted&&!r.fanout.attempted&&
        !r.fanout.materialization_waves.attempted&&e.code==(i==5?errc::overflow:errc::resource_limit)&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==held);
      FILE* f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_fanout_response(f,"copied",r)&&ftell(f)==0);fclose(f);}
    CHECK(stop.request_stop());larch3::resident_merger_walk_fanout_report stopped{};
    CHECK(!w.walk_merger_fanout(h,1979,16,1,walk(),collect(),material(),stopped,e)&&stopped.common.cancelled&&!stopped.common.initial.attempted&&
      !stopped.fanout.materialization_waves.attempted&&e.code==errc::unsupported&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);
  }CHECK(!main.current());}
void scan_barrier(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  for(unsigned which=0;which<3;++which){auto o=options();o.aggregate_bytes=232*mib-(which==0);larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    const auto current=main.current(),held=w.reserved_bytes(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes();larch3::resident_merger_walk_fanout_report r{};
    r.common.operation=walk();r.fanout.operation=collect(67);r.fanout.materialization=which==2?larch3::fanout_materialization_options{1,__UINT64_MAX__,__UINT64_MAX__}:material();
    CHECK(!w.walk_merger_fanout(h,1979,16,1,r.common.operation,r.fanout.operation,r.fanout.materialization,r,e)&&e.code==errc::resource_limit&&
      r.common.operation.pair_cap==128&&r.fanout.operation.pair_cap==67&&r.fanout.materialization.lanes==(which==2?1u:4u)&&main.current()==current&&w.reserved_bytes()==held);
    const auto& c=r.common;const auto& waves=r.fanout.materialization_waves;
    CHECK(!waves.attempted&&!waves.generated&&!waves.last_count&&!waves.last_batch.started&&!waves.preparation_attempted&&waves.working.owners==uint64_t(which==1?4:0)&&waves.assigned.owners==waves.working.owners);
    if(!which){CHECK(!c.initial.attempted&&!r.fanout.attempted&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);continue;}
    CHECK(c.reserved_bytes==(which==2?152u:232u)*mib&&c.initial.complete&&c.baseline_added==1&&c.endpoint_added==1&&c.status.phase==larch3::merger_phase::ready&&
      c.merge.graphs_added==3&&c.merge.add_calls==3&&!c.merge.add_failures&&c.merge.source_nodes==31&&c.merge.source_edges==28&&c.merge.duplicate_nodes==17&&c.merge.duplicate_edges==9&&
      r.fanout.attempted&&!r.fanout.completed&&!r.fanout.ranked_moves&&!r.fanout.alternatives_added&&r.fanout.jobs[0].search.incomplete&&r.fanout.jobs[0].search.pairs==67&&
      r.fanout.jobs[0].status==sampling_job_status::failed&&r.fanout.search.submitted==uint64_t(which==2)&&r.fanout.search.failed==uint64_t(which==2)&&r.fanout.search.workers_used==uint64_t(which==2)&&
      !c.source_budget.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes);
    if(which==1)CHECK(r.fanout.parallel_scan.attempted&&r.fanout.parallel_scan.native.scan.baseline_scored&&r.fanout.parallel_scan.native.scan.incomplete&&
      !r.fanout.parallel_scan.native.journal_complete&&r.fanout.parallel_scan.native.initialized_lanes==1&&!r.fanout.parallel_scan.batch.started);
    for(const auto& rank:r.fanout.rank)CHECK(!rank.eligible&&!rank.added&&!rank.batch.started&&!rank.jobs[0].assignment.attempted);
    FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_fanout_response(f,"copied",r));fclose(f);
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("prefix",h,out,published,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(!retired.released.current_bytes&&wr::science(*g,literal(true),scratch,e,'h'));
  }CHECK(!main.current()&&!scratch.current());}
void copied(const larch3::resident_merger_walk_fanout_report& r){FILE* f=tmpfile();REQUIRE(f);char line[16384]{};
  CHECK(larch3::write_merger_walk_fanout_response(f,"copied",r)&&!fflush(f)&&!fseek(f,0,SEEK_SET)&&fgets(line,sizeof line,f)&&
    strstr(line," fanout_materialization_lanes=4 ")&&strstr(line," fanout_materialization_generated=6 ")&&
    strstr(line," fanout_materialization_preparation_succeeded=6 ")&&strstr(line," fanout_materialization_lane1_add_attempted=0 "));fclose(f);
  for(unsigned i=0;i<10;++i){auto bad=r;auto& b=bad.fanout;auto& s=b.materialization_waves;
    if(i==0)b.materialization.lanes=5;if(i==1)bad.common.count=2;if(i==2)b.materialization.work_bytes=0;if(i==3)s.last_count=5;
    if(i==4)s.last[1].rank=6;if(i==5)s.last[1].replay.selected.candidate_index=68;if(i==6)s.last[1].preparation.prepared=false;
    if(i==7)s.last[1].prepared_add.attempted=true;if(i==8)s.last[2].initialized=true;if(i==9)s.queries=1;
    f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_fanout_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}}
void walk_scan_baseline_failure(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));const auto current=main.current(),held=w.reserved_bytes();auto m=material();m.output_bytes=1;
    larch3::resident_merger_walk_fanout_report r{};CHECK(!w.walk_merger_fanout(h,1979,16,1,walk(),collect(),m,r,e)&&e.code==errc::resource_limit&&r.common.attempted&&!r.common.completed&&main.current()==current&&w.reserved_bytes()==held);
    const auto& c=r.common;const auto& b=r.fanout;const auto& s=b.materialization_waves;const auto& walk=c.phase.parallel_walk;
    CHECK(c.reserved_bytes==168*mib+4&&c.baseline_added==1&&!c.endpoint_added&&c.status.phase==larch3::merger_phase::ready&&c.merge.graphs_added==2&&c.merge.add_calls==2&&!c.merge.add_failures&&
      c.merge.source_nodes==20&&c.merge.source_edges==18&&c.merge.duplicate_nodes==9&&c.merge.duplicate_edges==9&&!b.attempted&&!b.ranked_moves&&!b.alternatives_added&&s.lanes==4&&s.lane_reserved_bytes==16*mib+4&&
      !s.attempted&&!s.verified&&!s.completed&&!s.initialized_lanes&&!s.generated&&!s.submitted&&!s.succeeded&&!s.failed&&!s.cancelled&&!s.last_count&&
      !s.last_batch.started&&!s.preparation_attempted&&!s.preparation_submitted&&!s.last_preparation_batch.started&&!b.parallel_scan.attempted&&walk.attempted&&!walk.completed&&walk.source_id==16&&
      walk.execution.scan_calls==1&&!walk.execution.submitted&&!walk.execution.refresh_attempted&&walk.last_scan.scan.attempted&&!walk.last_scan.scan.baseline_scored&&walk.last_scan.initialized_lanes==1&&!walk.last_scan.journal_complete&&
      !c.phase.search.started&&!c.phase.search.submitted&&!c.phase.jobs[0].search.rng_draws&&!c.phase.jobs[0].search.accepted_steps&&!c.phase.jobs[0].search.last.history_attempted);
    for(const auto& lane:s.last)CHECK(!lane.initialized&&!lane.replay.eligible&&!lane.replay.assignment.attempted&&!lane.preparation.attempted&&!lane.prepared_add.attempted);
    for(const auto& rank:b.rank)CHECK(!rank.eligible&&!rank.added&&!rank.jobs[0].assignment.attempted);
    CHECK(s.working.owners==4&&s.working.limit_bytes==16*mib&&!s.working.current_bytes&&s.assigned.owners==4&&s.assigned.limit_bytes==4&&!s.assigned.current_bytes&&
      !c.source_budget.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes);
    FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_fanout_response(f,"copied",r));fclose(f);
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("prefix",h,out,published,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(!retired.released.current_bytes&&wr::science(*g,literal(),scratch,e,'h'));
    f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_fanout_response(f,"copied",r));fclose(f);
  }CHECK(!main.current()&&!scratch.current());}
void late_add(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(true)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    const auto current=main.current(),held=w.reserved_bytes(),objects=w.object_count();larch3::resident_merger_walk_fanout_report r{};
    CHECK(!w.walk_merger_fanout(h,1979,16,1,walk(),collect(),material(),r,e)&&e.code==errc::resource_limit&&r.common.attempted&&!r.common.completed&&
      main.current()==current&&w.reserved_bytes()==held&&w.object_count()==objects&&frozen.unchanged(*original));
    const auto& c=r.common;const auto& b=r.fanout;const auto& s=b.materialization_waves;
    CHECK(c.reserved_bytes==248*mib&&c.baseline_added==1&&c.endpoint_added==1&&c.merge.graphs_added==7&&c.merge.add_calls==8&&c.merge.add_failures==1&&
      c.merge.source_nodes==78&&c.merge.source_edges==71&&c.status.phase==larch3::merger_phase::failed&&b.attempted&&!b.completed&&b.ranked_moves==6&&b.alternatives_added==4&&
      b.jobs[0].search.complete&&b.jobs[0].search.pairs==68&&b.jobs[0].search.scored_pairs==66&&b.search.submitted==4&&b.search.succeeded==4&&b.search.workers_used==4&&
      b.parallel_scan.attempted&&b.parallel_scan.native.journal_complete&&b.parallel_scan.native.initialized_lanes==4&&b.parallel_scan.native.scan.invalid_pairs==2);
    CHECK(s.lanes==4&&s.lane_reserved_bytes==80*mib&&s.attempted==2&&s.verified==2&&s.completed==1&&s.initialized_lanes==6&&s.generated==6&&s.submitted==6&&s.succeeded==6&&!s.failed&&!s.cancelled&&
      s.last_count==2&&!s.last_row&&s.last_source_id==16&&!s.last_stage&&!s.last_generation&&s.last_batch.started&&s.last_batch.submitted==2&&s.last_batch.succeeded==2&&s.last_batch.workers_used==2&&
      s.preparation_attempted==2&&s.preparation_completed==2&&s.preparation_submitted==6&&s.preparation_succeeded==6&&!s.preparation_failed&&!s.preparation_cancelled&&
      s.last_preparation_batch.started&&s.last_preparation_batch.submitted==2&&s.last_preparation_batch.succeeded==2&&s.last_preparation_batch.workers_used==2&&!s.queries&&!s.evaluated);
    constexpr uint64_t indices[]{16,24,35,45,50,58};for(unsigned k=0;k<6;++k){const auto& rank=b.rank[k];const auto& job=rank.jobs[0];const auto& a=job.assignment;
      CHECK(rank.rank==k&&rank.eligible==1&&rank.added==uint64_t(k<4)&&!rank.batch.started&&!rank.batch.submitted&&job.eligible&&job.selected.candidate_index==indices[k]&&
        job.begun&&job.rolled_back&&a.attempted&&a.verified&&a.status==sampling_job_status::succeeded&&a.add_attempted==bool(k<5)&&a.added==bool(k<4)&&a.problem==(k==4?errc::resource_limit:errc::none));}
    for(unsigned k=6;k<radius_spr_rank_capacity;++k)CHECK(!b.rank[k].eligible&&!b.rank[k].added&&!b.rank[k].jobs[0].assignment.add_attempted);
    for(unsigned i=0;i<2;++i){const auto& lane=s.last[i];const auto& a=lane.replay.assignment;
      CHECK(lane.initialized&&!lane.row&&lane.source_id==16&&!lane.generation&&lane.rank==4+i&&lane.native_pairs==68&&lane.selected_count==6&&
        lane.replay.selected.candidate_index==(i?58u:50u)&&lane.replay.begun&&lane.replay.rolled_back&&lane.working.trial_started==1&&lane.working.trial_rolled_back==1&&!lane.working.trial_committed&&
        a.attempted&&a.verified&&a.status==sampling_job_status::succeeded&&a.score==5&&!a.ua_score&&a.add_attempted==!i&&!a.added&&a.problem==(!i?errc::resource_limit:errc::none)&&
        lane.preparation_status==merge_preparation_status::succeeded&&lane.preparation.prepared&&lane.preparation.scope==merge_preparation_scope::structural&&lane.preparation.kind==merge_preparation_kind::complete&&
        lane.prepared_add.attempted==!i&&!lane.prepared_add.added&&!lane.prepared_fragment.attempted&&!lane.term.attempted&&!lane.term.query.attempted);}
    CHECK(s.working.owners==4&&s.working.limit_bytes==16*mib&&!s.working.current_bytes&&s.assigned.owners==4&&s.assigned.limit_bytes==64*mib&&!s.assigned.current_bytes&&
      !c.source_budget.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes);
    copied(r);larch3::object_handle denied{};larch3::resident_merger_publish_report failed{};CHECK(!w.publish_merger("poisoned",h,denied,failed,e)&&!denied.owner);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*original)&&wr::science(*original,literal(),scratch,e,'h'));copied(r);
  }CHECK(!main.current()&&!scratch.current());}
larch3::automatic_run_options policy(uint64_t patience=0){larch3::automatic_run_options p{};p.total_iterations=3;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=patience;
  n.explicit_scan_lanes=true;n.source_bytes=n.initial_tree_bytes=16*mib;n.sampling_policy=minimum_sampling_policy::full_minimum_trees;n.selection.switch_after=__UINT64_MAX__;
  n.selection.min_leaves=2;n.selection.max_leaves=8;n.selection.radius=2;n.selection.pair_cap=128;n.radii.max_stages=1;n.radii.scoring.parsimony_coefficient=0;n.radii.scoring.delta_ceiling=-1;
  auto& d=p.drift;d.enabled=true;d.max_attempts=1;d.sample_seed=1979;d.objective_source_bytes=16*mib;d.walk=walk();d.fanout=collect();d.materialization=material();return p;}
void binding(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=policy();larch3::resident_merger_auto_chunk_report r{};REQUIRE(w.begin_merger_automatic(h,12,p,r,e));p=r.operation;
    larch3::resident_merger_optimize_status_report before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const saved owned{before.state};const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
    CHECK(before.state.operation.drift.materialization.lanes==4&&!r.work.attempted_drifts);
    for(unsigned i=0;i<3;++i){auto state=before.state;auto& m=state.operation.drift.materialization;if(i==0)m.lanes=3;if(i==1)++m.work_bytes;if(i==2)++m.output_bytes;const saved old{state};
      CHECK(!w.collect_merger_auto_chunk(h,12,1,p,state,r,e)&&!r.admitted&&e.code==errc::invalid_graph&&old.matches(state)&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);}
    auto invalid=p;invalid.drift.every_step=true;invalid.drift.walk.max_steps=5;CHECK(!w.begin_merger_automatic(h,12,invalid,r,e)&&!r.admitted&&e.code==errc::resource_limit&&main.current()==current&&main.allocation_count()==allocations);
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(owned.matches(after.state));FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_optimize_status_response(f,"copied",after));fclose(f);
    for(unsigned i=0;i<2;++i){auto bad=after;if(i==0)bad.state.operation.drift.materialization.lanes=5;if(i==1){bad.state.operation.drift.every_step=true;bad.state.operation.drift.walk.max_steps=5;}
      f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_status_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}
    p.drift.mode=larch3::automatic_drift_mode::walk_only;p.drift.materialization={255,__UINT64_MAX__,__UINT64_MAX__};
    REQUIRE(w.begin_merger_automatic(h,30,p,r,e)&&w.inspect_merger_automatic(h,after,e));CHECK(!r.work.attempted_drifts&&after.state.operation.drift.materialization.lanes==255);
    f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_optimize_status_response(f,"copied",after));fclose(f);
  }CHECK(!main.current());}
void once(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    larch3::resident_merger_auto_chunk_report first{};REQUIRE(w.begin_merger_automatic(h,12,policy(1),first,e));larch3::command_frontend f{parse};
    REQUIRE(f.begin(text("merger_optimize_step(builder,1);drop(prior);"),e)&&f.refine(4,e)==larch3::parse_status::ready);
    int pipes[2]{};REQUIRE(!pipe(pipes)&&!close(pipes[0]));const auto handler=signal(SIGPIPE,SIG_IGN);REQUIRE(handler!=SIG_ERR);FILE* output=fdopen(pipes[1],"w");REQUIRE(output&&!setvbuf(output,nullptr,_IONBF,0));
    larch3::dispatch_result d{};CHECK(!f.dispatch(w,output,d,e)&&d.committed_commands==1&&e.code==errc::io&&w.object_count()==1&&frozen.unchanged(*original));fclose(output);signal(SIGPIPE,handler);
    const auto code=e.code;const auto offset=e.offset;const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
    CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&e.code==code&&e.offset==offset&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.object_count()==1);
    larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));CHECK(status.ready&&status.usable&&status.state.progress.next_iteration==2&&status.state.progress.pending_resume&&status.state.progress.public_add_attempts==10);
    larch3::object_handle out{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,out,published,e));
    CHECK(published.common.merge.graphs_added==11&&published.common.merge.source_nodes==122&&published.common.merge.source_edges==111&&!published.common.merge.add_failures);
    REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*original));
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-fanout-materialization-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(literal(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  cheap(path);scan_barrier(path);walk_scan_baseline_failure(path);late_add(path);binding(path);once(path);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("selected fanout materialization guards pass");return failures?1:0;}
