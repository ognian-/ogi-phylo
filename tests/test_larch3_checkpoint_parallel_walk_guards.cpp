#include "weighted_radii_fixture.hpp"
#include "merger_checkpoints_fixture.hpp"
#include "../src/larch3_checkpoint_fanout_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;namespace cp=checkpoint_test;namespace wt=radius_walk_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"parallel checkpoint guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies;};ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model literal(bool checkpoint=false){fc::model m{};m.nodes=checkpoint?12:10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  if(checkpoint){fc::add(m,0,11,0,-0.0f);constexpr uint64_t child[]{10,3,4,5,7,8,9};constexpr float weight[]{1,3,4,5,7,8,9};for(unsigned i=0;i<7;++i)fc::add(m,11,child[i],i,weight[i]);fc::add(m,10,2,0,1);fc::add(m,10,6,1,1);}return m;}
larch3::workspace_options options(bool poison=false,bool indexed=false){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=1024*mib;o.max_nodes=poison?14:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=indexed?0:8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;
  if(indexed)o.radius_scoring=working_fitch_scoring::affected_ancestors;return o;}
radius_spr_walk_options walk(bool poison=false){return {2,poison?128u:64u,2,1979,0,0};}
radius_spr_collect_options collect(){return {2,128,6,radius_spr_collect_acceptance::strict_profitable};}
larch3::fanout_materialization_options material(){return {4,4*mib,16*mib};}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
void bank(const larch3::resident_parallel_evaluation_report& b){CHECK(b.lanes==4&&b.lane_reserved_bytes==80*mib&&b.working.owners==4&&b.assigned.owners==4&&b.working.limit_bytes==16*mib&&b.assigned.limit_bytes==64*mib&&
  !b.working.current_bytes&&!b.assigned.current_bytes&&!b.attempted&&!b.generated&&!b.last_count&&!b.submitted&&!b.preparation_attempted);}
void physical(const larch3::resident_parallel_checkpoint_report& p,bool poison){const auto& e=p.execution;CHECK(p.attempted&&!p.completed&&p.count==1&&p.attempted_levels==2&&p.completed_levels==(poison?2u:1u)&&p.last_level==1&&!p.last_row&&p.source_id==16&&
    e.scan_calls==2&&e.workers_used==4&&e.submitted==(poison?8u:4u)&&e.succeeded==e.submitted&&!e.failed&&!e.cancelled&&!e.refresh_attempted&&!e.refresh_completed&&!e.refresh_remap_bytes&&
    p.last_scan.scan.pairs==(poison?68u:64u)&&p.last_scan.scan.baseline_scored&&p.last_scan.scan.complete==poison&&p.last_scan.scan.incomplete==!poison&&p.last_scan.journal_complete==poison&&p.last_scan.initialized_lanes==(poison?4u:1u));
  for(unsigned k=0;k<4;++k){const auto& l=p.level[k];if(k<2){const bool complete=!k||poison;CHECK(l.attempted&&l.completed==complete&&l.active_rows==1&&l.attempted_rows==1&&l.completed_rows==uint64_t(complete)&&
      l.execution.scan_calls==1&&l.execution.submitted==(complete?4u:0u)&&l.execution.succeeded==l.execution.submitted&&!l.execution.refresh_attempted&&l.rows[0].attempted&&l.rows[0].completed==complete);}
    else CHECK(!l.attempted&&!l.completed&&!l.execution.scan_calls);for(unsigned row=1;row<4;++row)CHECK(!l.rows[row].attempted&&!l.rows[row].execution.scan_calls);}}
void copied(const larch3::resident_merger_walk_checkpoints_fanout_report& r,bool poison){FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_checkpoints_fanout_response(f,"copied",r));char line[65536]{};
  REQUIRE(!fflush(f)&&!fseek(f,0,SEEK_SET)&&fgets(line,sizeof line,f));CHECK(strstr(line," checkpoint_parallel_attempted_levels=2 ")&&strstr(line," checkpoint_parallel_last_level=1 ")&&strstr(line," checkpoint_parallel_source_id=16 ")&&
    strstr(line,poison?" checkpoint_parallel_completed_levels=2 ":" checkpoint_parallel_completed_levels=1 ")&&
    strstr(line,poison?" checkpoint_parallel_submitted=8 ":" checkpoint_parallel_submitted=4 ")&&strstr(line,poison?" checkpoint_parallel_scan_pairs=68 ":" checkpoint_parallel_scan_pairs=64 ")&&!strstr(line," checkpoint_parallel_scan_batch_"));fclose(f);
  for(unsigned i=0;i<3;++i){auto bad=r;auto& p=bad.fanout.checkpoint_walk;if(i==0)p.last_level=4;if(i==1)++p.level[0].execution.submitted;if(i==2)p.level[0].rows[1].attempted=true;
    f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_checkpoints_fanout_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}}
void direct(const char* path,bool poison){memory_budget main{64*mib},scratch{16*mib};error e{};auto o=options(poison,true);o.aggregate_bytes=248*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));
    const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};const auto before=observe(main);const auto held=w.reserved_bytes();larch3::resident_merger_walk_checkpoints_fanout_report r{};
    r.common.operation=walk(poison);r.fanout.operation=collect();r.fanout.materialization=material();CHECK(!w.walk_merger_checkpoints_fanout(h,1979,16,1,r.common.operation,r.fanout.operation,larch3::fanout_radius_policy::endpoint_depth,r.fanout.materialization,r,e)&&
      e.code==errc::resource_limit&&r.common.attempted&&!r.common.completed&&main.current()==before.current&&w.reserved_bytes()==held&&w.object_count()==1&&frozen.unchanged(*old));
    const auto& c=r.common;const auto& good=c.level[0];const auto& failed=c.level[1];const auto& a=failed.jobs[0].checkpoint;physical(r.fanout.checkpoint_walk,poison);bank(r.fanout.materialization_waves);
    CHECK(c.reserved_bytes==248*mib&&c.baseline_added==1&&c.checkpoint_added==1&&c.attempted_levels==2&&c.completed_levels==1&&c.checkpoint_eligible==(poison?2u:1u)&&
      c.merge.graphs_added==3&&c.merge.source_nodes==31&&c.merge.source_edges==28&&c.merge.add_calls==(poison?4u:3u)&&c.merge.add_failures==uint64_t(poison)&&c.status.phase==(poison?larch3::merger_phase::failed:larch3::merger_phase::ready)&&
      good.joined&&good.successful&&good.verified&&good.completed&&good.added==1&&good.jobs[0].checkpoint.added&&good.jobs[0].segment.last.chosen_index==28&&good.jobs[0].segment.last.move.new_parent==66&&
      !good.search.started&&!failed.search.started&&!c.phase.search.started&&!c.phase.parallel_walk.attempted&&!r.fanout.attempted&&!r.fanout.parallel_scan.attempted&&!r.fanout.alternatives_added&&
      !c.source_budget.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&!c.phase.jobs[0].scoring_budget.limit_bytes&&!c.phase.jobs[0].scoring_budget.allocations);
    CHECK(failed.attempted&&!failed.completed&&!failed.added&&failed.joined==poison&&failed.successful==poison&&failed.verified==poison&&a.attempted==poison&&a.verified==poison&&a.add_attempted==poison&&!a.added&&
      c.final[0].accepted_steps==(poison?2u:1u)&&c.final[0].checkpoint_added==1&&c.final[0].score_known&&c.final[0].score==6&&!c.final[0].ua_score&&c.final[0].rng_state==(poison?12565115488136481963ULL:1164400668813283478ULL)&&
      c.phase.jobs[0].working.node_slots==(poison?134u:67u)&&c.phase.jobs[0].working.edge_slots==(poison?393u:180u));
    if(poison)CHECK(a.score==6&&!a.ua_score&&a.nodes==12&&a.edges==11&&a.problem==errc::resource_limit&&failed.jobs[0].segment.last.chosen_index==61&&failed.jobs[0].segment.last.move.new_parent==133);
    else CHECK(!failed.jobs[0].segment.rng_draws&&!failed.jobs[0].segment.accepted_steps&&!failed.jobs[0].segment.last.history_attempted);
    copied(r,poison);if(!poison){larch3::object_handle out{};REQUIRE(w.publish_merger_prepared("prefix",h,out,pub,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(wr::science(*g,literal(true),scratch,e,'h'));}
    else{larch3::object_handle denied{};larch3::resident_merger_publish_report p{};CHECK(!w.publish_merger("poisoned",h,denied,p,e)&&!denied.owner);}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*old)&&wr::science(*old,literal(),scratch,e,'h'));copied(r,poison);
  }CHECK(!main.current()&&!scratch.current());}
larch3::automatic_run_options policy(){larch3::automatic_run_options p{};p.total_iterations=3;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=n.patience=1;n.explicit_scan_lanes=true;n.source_bytes=n.initial_tree_bytes=16*mib;
  n.sampling_policy=minimum_sampling_policy::full_minimum_trees;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;n.selection.radius=2;n.selection.pair_cap=128;n.radii.max_stages=1;n.radii.scoring.parsimony_coefficient=0;n.radii.scoring.delta_ceiling=-1;
  auto& d=p.drift;d.enabled=d.every_step=true;d.max_attempts=1;d.sample_seed=1979;d.objective_source_bytes=16*mib;d.walk=walk();d.fanout=collect();d.materialization=material();return p;}
void once(const char* path){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen frozen{*old};
    larch3::resident_merger_auto_chunk_report first{};REQUIRE(w.begin_merger_automatic(h,12,policy(),first,e));CHECK(first.after.next_iteration==1&&first.after.public_add_attempts==1&&!first.work.attempted_drifts);larch3::command_frontend f{parse};
    REQUIRE(f.begin(text("merger_optimize_step(builder,1);drop(prior);"),e)&&f.refine(4,e)==larch3::parse_status::ready);larch3::dispatch_result d{};
    CHECK(!f.dispatch(w,nullptr,d,e)&&e.code==errc::resource_limit&&d.committed_commands==1&&w.object_count()==1&&frozen.unchanged(*old));const auto code=e.code;const auto offset=e.offset;const auto before=observe(main);
    larch3::resident_merger_optimize_status_report state{},after{};REQUIRE(w.inspect_merger_automatic(h,state,e));const saved saved_state{state.state};CHECK(state.ready&&state.usable&&!state.stale&&state.state.progress.failed&&state.state.progress.terminal&&state.state.progress.next_iteration==2&&state.state.progress.completed_iterations==2&&state.state.progress.public_add_attempts==4&&state.status.nodes==12&&state.status.edges==19);
    CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&e.code==code&&e.offset==offset&&same(before,observe(main))&&w.object_count()==1);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(saved_state.matches(after.state));
    larch3::object_handle out{};REQUIRE(w.publish_merger_prepared("prefix",h,out,pub,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(pub.common.merge.graphs_added==5&&pub.common.merge.add_calls==5&&!pub.common.merge.add_failures&&pub.common.merge.source_nodes==51&&pub.common.merge.source_edges==46&&wr::science(*g,literal(true),scratch,e,'h'));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*old)&&wr::science(*g,literal(true),scratch,e,'h'));
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
void mixed(const char* directory){memory_budget source_memory{32*mib},writer{8*mib},main{64*mib},scratch{16*mib};graph source{};error e{};REQUIRE(budgeted_command_test::source(source,{.memory=&source_memory},e));
  char path[512]{};snprintf(path,sizeof path,"%s/mixed.pb",directory);REQUIRE(save_native(source,path,writer,e));wt::model model[2]{};cp::step steps[2][2]{};cp::union_model expected{};bool stopped[2]{};uint64_t rng[2]{},spent[2]{},active[2]{},accepted[2]{};
  const radius_spr_walk_options wo{3,64,2,2718,1,0};const radius_spr_collect_options co{3,64,4};REQUIRE(model[0].initialize(source)&&expected.add(model[0],true));
  for(unsigned row=0;row<2;++row){if(row)model[row]=model[0];rng[row]=wt::keyed(2718,3+row);REQUIRE(expected.add(model[row],true));}
  for(unsigned k=0;k<2;++k)for(unsigned row=0;row<2;++row)if(!stopped[row]){++active[k];auto& p=steps[k][row];REQUIRE(cp::advance(model[row],rng[row],spent[row],wo,p)&&p.scan.complete);stopped[row]=p.blocked||!p.scan.eligible;
    if(p.scan.committed){++accepted[row];REQUIRE(expected.add(model[row],true));}}
  CHECK(active[0]==2&&active[1]==1&&steps[0][0].blocked&&stopped[0]&&!accepted[0]);
  for(unsigned row=0;row<2;++row){uint64_t total{},ua{};int32_t assigned[wt::capacity][3]{};wt::pair pairs[wt::pair_capacity]{};size_t count{};REQUIRE(model[row].score(total,ua,assigned)&&model[row].enumerate(3,pairs,count));
    for(size_t i=0;i<count;++i)CHECK(!pairs[i].valid||pairs[i].score>=total);}
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::resident_merger_walk_checkpoints_fanout_report r{};REQUIRE(w.walk_merger_checkpoints_fanout(h,1979,3,2,wo,co,material(),r,e));
    const auto& c=r.common;const auto& p=r.fanout.checkpoint_walk;CHECK(c.completed&&c.level[0].active_rows==2&&c.level[1].active_rows==1&&!c.level[1].jobs[0].active&&c.final[0].stopped&&!c.final[0].checkpoint_added&&
      p.completed&&p.count==2&&p.level[0].active_rows==2&&p.level[1].active_rows==1&&!p.level[1].rows[0].attempted&&p.level[1].rows[1].completed&&p.execution.scan_calls==3&&p.execution.submitted==12&&p.execution.succeeded==12&&p.last_level==1&&p.last_row==1&&p.source_id==4&&
      r.fanout.parallel_scan.completed_scans==2&&r.fanout.jobs[0].search.complete&&r.fanout.jobs[1].search.complete&&!r.fanout.ranked_moves&&!r.fanout.alternatives_added&&c.merge.graphs_added==expected.inputs&&c.merge.source_nodes==expected.source_nodes&&c.merge.source_edges==expected.source_edges);bank(r.fanout.materialization_waves);
    for(unsigned row=0;row<2;++row)CHECK(c.final[row].rng_state==rng[row]&&c.final[row].accepted_steps==accepted[row]&&c.final[row].checkpoint_added==accepted[row]);
    FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_checkpoints_fanout_response(f,"mixed",r));fclose(f);larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("mixed",h,out,pub,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(!retired.released.current_bytes&&expected.matches(*g)&&validate_semantics(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current()&&!writer.current()&&!unlink(path));}
} // namespace
int main(){char directory[]="/tmp/ogi-checkpoint-parallel-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(literal(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  direct(path,false);direct(path,true);once(path);mixed(directory);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("parallel checkpoint guards pass");return failures?1:0;}
