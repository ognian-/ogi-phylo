#include "weighted_radii_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
#include "../src/larch3_automatic_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"resident parallel walk guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies;};ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
larch3::workspace_options options(bool indexed=false){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=1024*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=indexed?0:8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;
  if(indexed)o.radius_scoring=working_fitch_scoring::affected_ancestors;return o;}
radius_spr_walk_options walk(){return {2,64,2,1979,0,0};}
radius_spr_collect_options collect(){return {2,128,6,radius_spr_collect_acceptance::strict_profitable};}
larch3::fanout_materialization_options material(){return {4,4*mib,16*mib};}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
void private_prefix(const radius_spr_walk_report& r,const spr_metrics* main,const larch3::resident_parallel_walk_report& p){
  CHECK(p.attempted&&!p.completed&&p.source_id==16&&p.execution.scan_calls==2&&p.execution.refresh_attempted==1&&p.execution.refresh_completed==1&&p.execution.refresh_remap_bytes==536&&
    p.execution.workers_requested==4&&p.execution.workers_used==4&&p.execution.submitted==4&&p.execution.succeeded==4&&!p.execution.failed&&!p.execution.cancelled&&
    !p.last_scan.journal_complete&&p.last_scan.scan.incomplete&&!p.last_scan.scan.complete&&p.last_scan.scan.pairs==64&&p.last_scan.scan.initial_nodes==11&&p.last_scan.scan.initial_node_slots==67&&p.last_scan.initialized_lanes==1);
  CHECK(r.attempted&&r.attempted_steps==2&&r.completed_steps==1&&r.accepted_steps==1&&r.neutral_commits==1&&r.score_known&&r.score==6&&!r.ua_score&&r.rng_draws==1&&r.final_rng_state==1164400668813283478ULL&&
    r.node_slots==67&&r.edge_slots==180&&!r.last.selected&&!r.last.committed&&!r.last.rng_draws&&!r.last.history_attempted&&!r.last.history_complete&&r.query_count==58);
  if(main)CHECK(main->node_slots==67&&main->edge_slots==180&&main->trial_started==57&&main->trial_rolled_back==56&&main->trial_committed==1);
  CHECK(p.lanes[0].initialized&&!p.lanes[1].initialized&&!p.lanes[2].initialized&&!p.lanes[3].initialized);}
void bank_retired(const larch3::resident_parallel_evaluation_report& b){CHECK(b.lanes==4&&b.lane_reserved_bytes==80*mib&&b.working.owners==4&&b.assigned.owners==4&&
    b.working.limit_bytes==16*mib&&b.assigned.limit_bytes==64*mib&&!b.working.current_bytes&&!b.assigned.current_bytes&&!b.attempted&&!b.generated&&!b.submitted&&!b.last_count&&!b.preparation_attempted);}
void wire(FILE* f){REQUIRE(!fflush(f)&&!fseek(f,0,SEEK_SET));char line[32768]{};REQUIRE(fgets(line,sizeof line,f));
  CHECK(strstr(line," walk_parallel_attempted=1 ")&&strstr(line," walk_parallel_completed=0 ")&&strstr(line," walk_parallel_source_id=16 ")&&
    strstr(line," walk_parallel_scan_calls=2 ")&&strstr(line," walk_parallel_refresh_completed=1 ")&&strstr(line," walk_parallel_submitted=4 ")&&
    strstr(line," walk_parallel_refresh_remap_bytes=536 ")&&strstr(line," walk_parallel_scan_pairs=64 ")&&!strstr(line," walk_parallel_scan_batch_"));}
void copied(const larch3::resident_merger_walk_fanout_report& r){FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_fanout_response(f,"copied",r));wire(f);fclose(f);
  for(unsigned i=0;i<8;++i){auto bad=r;auto& p=bad.common.phase.parallel_walk;
    if(i==0)p.last_scan.active_lanes=5;if(i==1)++p.source_id;if(i==2)p.execution.refresh_completed=2;if(i==3)p.lanes[0].begin=1;
    if(i==4)p.completed=true;if(i==5)bad.common.phase.search.submitted=1;if(i==6)bad.fanout.materialization_waves.working.current_bytes=1;if(i==7)p={};
    f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_fanout_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}}
void direct_failure(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(true)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};const auto memory=observe(main);const auto held=w.reserved_bytes();
    larch3::resident_merger_walk_fanout_report r{};CHECK(!w.walk_merger_fanout(h,1979,16,1,walk(),collect(),material(),r,e)&&e.code==errc::resource_limit&&r.common.attempted&&!r.common.completed&&main.current()==memory.current&&w.reserved_bytes()==held&&w.object_count()==1&&frozen.unchanged(*old));
    const auto& c=r.common;const auto& row=c.phase.jobs[0];private_prefix(row.search,&row.working,c.phase.parallel_walk);bank_retired(r.fanout.materialization_waves);
    CHECK(c.reserved_bytes==248*mib&&c.baseline_added==1&&!c.endpoint_added&&!c.endpoint_eligible&&c.baseline[0].verified&&c.baseline[0].added&&!c.endpoint[0].attempted&&
      c.merge.graphs_added==2&&c.merge.add_calls==2&&!c.merge.add_failures&&c.merge.source_nodes==20&&c.merge.source_edges==18&&c.merge.duplicate_nodes==9&&c.merge.duplicate_edges==9&&
      c.status.phase==larch3::merger_phase::ready&&row.status==sampling_job_status::failed&&row.search_status==sampling_job_status::failed&&!row.scoring_budget.limit_bytes&&!row.scoring_budget.allocations&&
      !c.phase.search.started&&!c.phase.search.submitted&&!c.phase.publication.started&&!c.source_budget.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&
      !r.fanout.attempted&&!r.fanout.parallel_scan.attempted&&!r.fanout.ranked_moves&&!r.fanout.alternatives_added);copied(r);
    larch3::object_handle prefix{};REQUIRE(w.publish_merger_prepared("prefix",h,prefix,pub,e));const auto* graph=w.graph_view(prefix,e);REQUIRE(graph);CHECK(wr::science(*graph,star(),scratch,e,'h'));
    larch3::resident_merger_retire_report owner{};REQUIRE(w.retire_merger(h,owner,e));CHECK(!owner.released.current_bytes&&frozen.unchanged(*old)&&wr::science(*graph,star(),scratch,e,'h'));copied(r);
  }CHECK(!main.current()&&!scratch.current());}
larch3::automatic_run_options policy(){larch3::automatic_run_options p{};p.total_iterations=3;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=1;n.explicit_scan_lanes=true;
  n.source_bytes=n.initial_tree_bytes=16*mib;n.sampling_policy=minimum_sampling_policy::full_minimum_trees;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;
  n.selection.radius=2;n.selection.pair_cap=128;n.radii.max_stages=1;n.radii.scoring.parsimony_coefficient=0;n.radii.scoring.delta_ceiling=-1;
  auto& d=p.drift;d.enabled=true;d.max_attempts=1;d.sample_seed=1979;d.objective_source_bytes=16*mib;d.walk=walk();d.fanout=collect();d.materialization=material();return p;}
void saved_failure(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};const auto p=policy();larch3::resident_merger_auto_chunk_report first{},r{};
    REQUIRE(w.begin_merger_automatic(h,12,p,first,e));CHECK(!first.work.attempted_drifts&&first.after.next_iteration==1&&first.after.public_add_attempts==1);
    CHECK(!w.step_merger_automatic(h,1,r,e)&&r.admitted&&!r.completed&&e.code==errc::resource_limit&&r.after.initialized&&r.after.terminal&&r.after.failed&&r.after.next_iteration==2&&r.after.completed_iterations==2&&r.after.public_add_attempts==3);
    const auto& x=r.work;const auto& row=x.last[0];
    // The automatic row retains its actual native LAST, scalar endpoint and RNG. Its complete scan/history side is copied separately once.
    CHECK(x.attempted_drifts==1&&!x.completed_drifts&&!x.escapes&&x.public_add_attempts==2&&x.drift[0].start==16&&x.drift[0].baseline_added==1&&!x.drift[0].endpoint_added&&!x.drift[0].alternatives_added&&
      row.id==16&&row.status==sampling_job_status::failed&&row.score_known&&row.score==6&&!row.ua_score&&row.accepted_steps==1&&row.neutral_commits==1&&row.rng_draws==1&&row.final_rng_state==1164400668813283478ULL&&
      !row.last.selected&&!row.last.committed&&!row.last.history_attempted&&x.walk_parallel.attempted&&!x.walk_parallel.completed&&x.walk_parallel.source_id==16&&x.walk_parallel.execution.scan_calls==2&&
      x.walk_parallel.execution.refresh_completed==1&&x.walk_parallel.execution.refresh_remap_bytes==536&&x.walk_parallel.execution.submitted==4&&x.walk_parallel.execution.succeeded==4&&x.walk_parallel.last_scan.scan.pairs==64&&
      !x.walk_parallel.last_scan.journal_complete&&!x.fanout_parallel_scan.attempted);bank_retired(x.fanout_materialization_waves);
    CHECK(x.rounds.merge.graphs_added==4&&x.rounds.merge.add_calls==4&&!x.rounds.merge.add_failures&&x.rounds.merge.source_nodes==40&&x.rounds.merge.source_edges==36);
    larch3::resident_merger_optimize_status_report before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.ready&&before.usable&&!before.stale&&before.state.progress.failed&&before.state.progress.mutation_revision==before.current_revision);
    const saved state{before.state};const auto memory=observe(main);const auto held=w.reserved_bytes();larch3::resident_merger_auto_chunk_report rejected{};
    CHECK(!w.step_merger_automatic(h,1,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&same(memory,observe(main))&&w.reserved_bytes()==held);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(state.matches(after.state));
    FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_optimize_chunk_response(f,"copied",false,r));fclose(f);
    for(unsigned i=0;i<2;++i){auto bad=r;if(!i)++bad.work.walk_parallel.source_id;else bad.work.walk_parallel={};f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_chunk_response(f,"copied",false,bad)&&ftell(f)==0);fclose(f);}
    larch3::object_handle prefix{};REQUIRE(w.publish_merger_prepared("prefix",h,prefix,pub,e));const auto* graph=w.graph_view(prefix,e);REQUIRE(graph);CHECK(wr::science(*graph,star(),scratch,e,'h')&&w.graph_view(prior,e)==old&&frozen.unchanged(*old));
    larch3::resident_merger_retire_report owner{};REQUIRE(w.retire_merger(h,owner,e));CHECK(!owner.released.current_bytes&&frozen.unchanged(*old)&&wr::science(*graph,star(),scratch,e,'h'));
    f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_optimize_chunk_response(f,"retired",false,r));fclose(f);
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-resident-parallel-walk-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  direct_failure(path);saved_failure(path);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("resident parallel walk guards pass");return failures?1:0;}
