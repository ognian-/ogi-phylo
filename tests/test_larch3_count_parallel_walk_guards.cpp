#include "weighted_radii_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"counted parallel walk guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies;};ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
// Only the original STAR and the two freshly assigned walked endpoints enter
// this literal. A later-row scan failure prevents every ranked ALT import.
fc::model prefix(){auto m=star();m.nodes=16;m.state[10][0]=m.state[14][0]=2;
  constexpr uint64_t a[]{11,3,4,5,7,8},b[]{2,13,4,5,14,8};constexpr float aw[]{1,3,4,5,7,8},bw[]{2,1,4,5,1,8};
  fc::add(m,0,12,0,-0.0f);fc::add(m,0,15,0,-0.0f);for(unsigned i=0;i<6;++i){fc::add(m,12,a[i],i,aw[i]);fc::add(m,15,b[i],i,bw[i]);}
  fc::add(m,11,2,0,1);fc::add(m,11,10,1,1);fc::add(m,10,6,0,1);fc::add(m,10,9,1,1);
  fc::add(m,13,3,0,1);fc::add(m,13,6,1,1);fc::add(m,14,7,0,1);fc::add(m,14,9,1,1);return m;}
larch3::workspace_options options(bool indexed=false){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=1024*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=indexed?0:8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;
  if(indexed)o.radius_scoring=working_fitch_scoring::affected_ancestors;return o;}
radius_spr_walk_options walk(){return {2,128,2,1979,0,0};}
radius_spr_collect_options collect(){return {2,80,6,radius_spr_collect_acceptance::strict_profitable};}
larch3::fanout_materialization_options material(){return {4,4*mib,16*mib};}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
void bank(const larch3::resident_parallel_evaluation_report& b){CHECK(b.lanes==4&&b.lane_reserved_bytes==80*mib&&b.working.owners==4&&b.assigned.owners==4&&b.working.limit_bytes==16*mib&&b.assigned.limit_bytes==64*mib&&
  !b.working.current_bytes&&!b.assigned.current_bytes&&!b.attempted&&!b.generated&&!b.last_count&&!b.submitted&&!b.preparation_attempted&&!b.last_batch.started&&!b.last_preparation_batch.started);}
void walked(const larch3::resident_parallel_walk_report& p){const auto& e=p.execution;CHECK(p.attempted&&p.completed&&p.count==2&&p.attempted_rows==2&&p.completed_rows==2&&p.last_row==1&&p.source_id==17&&
    e.scan_calls==4&&e.refresh_attempted==2&&e.refresh_completed==2&&e.refresh_remap_bytes==536&&e.workers_used==4&&e.submitted==16&&e.succeeded==16&&!e.failed&&!e.cancelled&&
    p.last_scan.journal_complete&&p.last_scan.scan.complete&&p.last_scan.scan.pairs==68&&p.last_scan.scan.initial_nodes==11&&p.last_scan.scan.initial_node_slots==67&&p.last_scan.initialized_lanes==4);
  for(unsigned i=0;i<4;++i){const auto& row=p.rows[i];if(i<2)CHECK(row.attempted&&row.completed&&row.execution.scan_calls==2&&row.execution.refresh_attempted==1&&row.execution.refresh_completed==1&&
      row.execution.refresh_remap_bytes==536&&row.execution.workers_used==4&&row.execution.submitted==8&&row.execution.succeeded==8&&!row.execution.failed&&!row.execution.cancelled);
    else CHECK(!row.attempted&&!row.completed&&!row.execution.scan_calls&&!row.execution.submitted);
    CHECK(p.lanes[i].initialized&&p.lanes[i].status==sampling_job_status::succeeded&&p.lanes[i].begin==17*i&&p.lanes[i].end==17*(i+1));}}
void later_scan(const larch3::resident_fanout_scan_report& p){CHECK(p.attempted&&p.count==2&&p.attempted_scans==2&&p.completed_scans==1&&p.last_row==1&&p.source_id==17&&
    p.native.scan.attempted&&p.native.scan.baseline_scored&&p.native.scan.baseline_score==6&&!p.native.scan.baseline_ua_score&&p.native.scan.incomplete&&!p.native.scan.complete&&p.native.scan.pairs==80&&
    !p.native.journal_complete&&p.native.initialized_lanes==1&&!p.native.active_lanes&&!p.batch.started&&!p.batch.submitted&&p.total_batch.started&&p.total_batch.workers_used==4&&p.total_batch.submitted==4&&p.total_batch.succeeded==4&&
    p.lanes[0].initialized&&!p.lanes[1].initialized&&!p.lanes[2].initialized&&!p.lanes[3].initialized);}
void wire(FILE* f){REQUIRE(!fflush(f)&&!fseek(f,0,SEEK_SET));char line[65536]{};REQUIRE(fgets(line,sizeof line,f));
  CHECK(strstr(line," walk_parallel_count=2 ")&&strstr(line," walk_parallel_completed_rows=2 ")&&strstr(line," walk_parallel_last_row=1 ")&&strstr(line," walk_parallel_source_id=17 ")&&
    strstr(line," walk_parallel_submitted=16 ")&&strstr(line," walk_parallel_row0_submitted=8 ")&&strstr(line," walk_parallel_row1_submitted=8 ")&&!strstr(line," walk_parallel_row2_")&&
    strstr(line," fanout_parallel_scan_count=2 ")&&strstr(line," fanout_parallel_scan_completed_scans=1 ")&&strstr(line," fanout_parallel_scan_last_row=1 ")&&
    strstr(line," fanout_parallel_scan_total_submitted=4 ")&&strstr(line," fanout_parallel_scan_batch_submitted=0 ")&&!strstr(line," walk_parallel_scan_batch_"));}
void copied(const larch3::resident_merger_walk_fanout_report& r){FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_fanout_response(f,"copied",r));if(r.fanout.attempted)wire(f);fclose(f);if(!r.fanout.attempted)return;
  for(unsigned i=0;i<10;++i){auto bad=r;auto& w=bad.common.phase.parallel_walk;auto& s=bad.fanout.parallel_scan;
    if(i==0)w.count=1;if(i==1)w.completed_rows=3;if(i==2)w.last_row=2;if(i==3)--w.source_id;if(i==4)--w.rows[1].execution.submitted;if(i==5)w.rows[2].attempted=true;
    if(i==6)s.count=1;if(i==7)s.last_row=2;if(i==8)s.completed_scans=2;if(i==9)bad.fanout.materialization_waves.working.owners=8;
    f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_fanout_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}}
void direct(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  for(unsigned which=0;which<3;++which){auto o=options(true);o.aggregate_bytes=272*mib-uint64_t(!which);
    {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
      REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};const auto before=observe(main);const auto held=w.reserved_bytes();
      larch3::resident_merger_walk_fanout_report r{};r.common.operation=walk();if(which==1)r.common.operation.pair_cap=64;r.fanout.operation=collect();r.fanout.materialization=material();
      CHECK(!w.walk_merger_fanout(h,1979,16,2,r.common.operation,r.fanout.operation,larch3::fanout_radius_policy::endpoint_depth,r.fanout.materialization,r,e)&&e.code==errc::resource_limit&&
        main.current()==before.current&&w.reserved_bytes()==held&&w.object_count()==1&&frozen.unchanged(*old));
      if(!which){CHECK(!r.common.attempted&&!r.common.initial.attempted&&!r.fanout.attempted&&!r.common.phase.parallel_walk.attempted&&same(before,observe(main)));continue;}
      const auto& c=r.common;const auto& b=r.fanout;bank(b.materialization_waves);const auto expected=which==1?star():prefix();
      if(which==1){const auto& p=c.phase.parallel_walk;CHECK(c.attempted&&!c.completed&&c.reserved_bytes==272*mib&&c.baseline_added==2&&!c.endpoint_eligible&&!c.endpoint_added&&c.merge.graphs_added==3&&c.merge.add_calls==3&&!c.merge.add_failures&&
          c.merge.source_nodes==30&&c.merge.source_edges==27&&c.status.phase==larch3::merger_phase::ready&&!b.attempted&&!b.parallel_scan.attempted&&p.attempted&&!p.completed&&p.count==2&&p.attempted_rows==1&&!p.completed_rows&&!p.last_row&&p.source_id==16&&
          p.execution.scan_calls==2&&p.execution.submitted==4&&p.execution.succeeded==4&&p.execution.refresh_completed==1&&p.rows[0].attempted&&!p.rows[0].completed&&!p.rows[1].attempted&&!p.rows[1].execution.scan_calls&&
          c.phase.jobs[0].status==sampling_job_status::failed&&c.phase.jobs[0].search.accepted_steps==1&&c.phase.jobs[0].search.rng_draws==1&&c.phase.jobs[0].search.final_rng_state==1164400668813283478ULL&&
          c.phase.jobs[1].status==sampling_job_status::pending&&!c.phase.jobs[1].search.attempted&&!c.phase.jobs[1].search.rng_draws&&!c.phase.jobs[1].working.trial_started);
        for(unsigned i=0;i<2;++i)CHECK(c.baseline[i].verified&&c.baseline[i].added&&!c.endpoint[i].attempted&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes);
      }else{walked(c.phase.parallel_walk);later_scan(b.parallel_scan);CHECK(c.attempted&&!c.completed&&c.count==2&&c.reserved_bytes==272*mib&&c.baseline_added==2&&c.endpoint_eligible==2&&c.endpoint_added==2&&
        c.status.phase==larch3::merger_phase::ready&&c.merge.graphs_added==5&&c.merge.add_calls==5&&!c.merge.add_failures&&c.merge.source_nodes==54&&c.merge.source_edges==49&&c.merge.duplicate_nodes==34&&c.merge.duplicate_edges==18&&
        b.attempted&&!b.completed&&!b.alternatives_added&&!c.phase.search.started&&!c.phase.search.submitted&&!c.source_budget.current_bytes&&!c.controller.current_bytes);
      for(unsigned i=0;i<2;++i){const auto& job=c.phase.jobs[i];CHECK(job.id==16+i&&job.status==sampling_job_status::succeeded&&job.search.accepted_steps==2&&job.search.neutral_commits==2&&job.search.rng_draws==2&&
        job.search.score_known&&job.search.score==6&&!job.search.ua_score&&job.working.trial_committed==2&&!job.scoring_budget.limit_bytes&&!job.scoring_budget.allocations&&
        c.baseline[i].verified&&c.baseline[i].added&&c.endpoint[i].verified&&c.endpoint[i].added&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes);}
      CHECK(b.jobs[0].search.complete&&b.jobs[0].search.pairs==78&&b.jobs[0].status==sampling_job_status::succeeded&&b.jobs[1].search.incomplete&&b.jobs[1].search.pairs==80&&b.jobs[1].status==sampling_job_status::failed&&b.search.submitted==4&&b.search.succeeded==4);
      for(const auto& rank:b.rank)for(const auto& job:rank.jobs)CHECK(!job.assignment.add_attempted&&!job.assignment.added);}
      copied(r);larch3::object_handle published{};REQUIRE(w.publish_merger_prepared("prefix",h,published,pub,e));const auto* result=w.graph_view(published,e);REQUIRE(result);CHECK(wr::science(*result,expected,scratch,e,'h'));
      larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*old)&&wr::science(*result,expected,scratch,e,'h'));copied(r);
    }CHECK(!main.current()&&!scratch.current());}}
larch3::automatic_run_options policy(){larch3::automatic_run_options p{};p.total_iterations=3;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=n.patience=1;n.explicit_scan_lanes=true;
  n.source_bytes=n.initial_tree_bytes=16*mib;n.sampling_policy=minimum_sampling_policy::full_minimum_trees;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;
  n.selection.radius=2;n.selection.pair_cap=128;n.radii.max_stages=1;n.radii.scoring.parsimony_coefficient=0;n.radii.scoring.delta_ceiling=-1;
  auto& d=p.drift;d.enabled=true;d.max_attempts=1;d.sample_seed=1979;d.objective_source_bytes=16*mib;d.walk=walk();d.fanout=collect();d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;d.materialization=material();return p;}
void saved_failure(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};const auto p=policy();larch3::resident_merger_auto_chunk_report first{},r{};
    REQUIRE(w.begin_merger_automatic(h,8,2,p,first,e));CHECK(first.after.next_iteration==1&&first.after.public_add_attempts==2&&!first.work.attempted_drifts);
    larch3::resident_merger_optimize_status_report bound{};REQUIRE(w.inspect_merger_automatic(h,bound,e));auto wrong=bound.state;wrong.count=1;const saved unchanged{wrong};const auto bound_memory=observe(main);larch3::resident_merger_auto_chunk_report denied{};
    CHECK(!w.collect_merger_auto_chunk(h,8,2,p,wrong,denied,e)&&!denied.admitted&&e.code==errc::invalid_graph&&unchanged.matches(wrong)&&same(bound_memory,observe(main)));
    CHECK(!w.step_merger_automatic(h,1,r,e)&&e.code==errc::resource_limit&&r.admitted&&!r.completed&&r.after.terminal&&r.after.failed&&r.after.next_iteration==2&&r.after.completed_iterations==2&&r.after.public_add_attempts==8);
    const auto& x=r.work;CHECK(x.attempted_drifts==1&&!x.completed_drifts&&!x.escapes&&x.public_add_attempts==6&&x.drift[0].start==16&&x.drift[0].count==2&&x.drift[0].baseline_added==2&&x.drift[0].endpoint_added==2&&!x.drift[0].alternatives_added&&
      x.rounds.merge.graphs_added==9&&x.rounds.merge.add_calls==9&&!x.rounds.merge.add_failures&&x.rounds.merge.source_nodes==94&&x.rounds.merge.source_edges==85&&x.rounds.merge.duplicate_nodes==70&&x.rounds.merge.duplicate_edges==54);bank(x.fanout_materialization_waves);walked(x.walk_parallel);later_scan(x.fanout_parallel_scan);
    for(unsigned i=0;i<2;++i){const auto& row=x.last[i];CHECK(row.id==16+i&&row.status==sampling_job_status::succeeded&&row.accepted_steps==2&&row.neutral_commits==2&&row.rng_draws==2&&row.score_known&&row.score==6&&!row.ua_score&&row.endpoint_added==1&&!row.fanout_added&&row.fanout_status==(i?sampling_job_status::failed:sampling_job_status::succeeded));}
    larch3::resident_merger_optimize_status_report before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.ready&&before.usable&&!before.stale&&before.state.count==2&&before.state.progress.failed&&before.state.progress.mutation_revision==before.current_revision);
    const saved state{before.state};const auto memory=observe(main);const auto held=w.reserved_bytes();larch3::resident_merger_auto_chunk_report rejected{};
    CHECK(!w.step_merger_automatic(h,1,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&same(memory,observe(main))&&w.reserved_bytes()==held);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(state.matches(after.state));
    FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_optimize_chunk_response(f,"copied",false,r));fclose(f);
    for(unsigned i=0;i<2;++i){auto bad=r;if(!i)bad.count=1;else bad.work.walk_parallel.rows[2].attempted=true;f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_chunk_response(f,"copied",false,bad)&&ftell(f)==0);fclose(f);}
    larch3::object_handle published{};REQUIRE(w.publish_merger_prepared("prefix",h,published,pub,e));const auto* result=w.graph_view(published,e);REQUIRE(result);CHECK(wr::science(*result,prefix(),scratch,e,'h')&&frozen.unchanged(*old));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*old)&&wr::science(*result,prefix(),scratch,e,'h'));
    f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_optimize_chunk_response(f,"retired",false,r));fclose(f);
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-count-parallel-walk-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  direct(path);saved_failure(path);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("counted parallel walk guards pass");return failures?1:0;}
