#include "weighted_radii_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
#include "../src/larch3_checkpoint_fanout_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;using trial_history=spr_trial_history;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"resident scratch-reuse guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
fc::model literal(bool checkpoint=false){fc::model m{};m.nodes=checkpoint?12:10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  if(checkpoint){fc::add(m,0,11,0,-0.0f);constexpr uint64_t child[]{10,3,4,5,7,8,9};constexpr float weight[]{1,3,4,5,7,8,9};for(unsigned i=0;i<7;++i)fc::add(m,11,child[i],i,weight[i]);fc::add(m,10,2,0,1);fc::add(m,10,6,1,1);}return m;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=248*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=0;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;o.radius_scoring=working_fitch_scoring::affected_ancestors;return o;}
larch3::fanout_materialization_options material(){return {4,4*mib,16*mib};}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
void retired_bank(const larch3::resident_parallel_evaluation_report& b){CHECK(b.lanes==4&&b.lane_reserved_bytes==80*mib&&b.working.owners==4&&b.assigned.owners==4&&b.working.limit_bytes==16*mib&&b.assigned.limit_bytes==64*mib&&!b.working.current_bytes&&!b.assigned.current_bytes);}
void scratch_scan(const radius_spr_parallel_report& n,const larch3::resident_fanout_scan_lane_report* lanes,uint64_t nodes,uint64_t edges){CHECK(n.trial_history==trial_history::reuse_scratch&&n.scan.attempted&&n.scan.complete&&n.journal_complete&&n.active_lanes==4&&!n.scan.node_slots&&!n.scan.edge_slots);
  for(unsigned i=0;i<4;++i){const auto& l=lanes[i];CHECK(l.initialized&&l.status==sampling_job_status::succeeded&&l.scan.complete&&l.scan.scored_pairs&&l.scan.query_count==l.scan.scored_pairs&&
    l.scan.initial_node_slots==nodes&&l.scan.initial_edge_slots==edges&&l.scan.node_slots==nodes&&l.scan.edge_slots==edges);}}
void final_copy(const larch3::resident_merger_walk_fanout_report& r){FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_fanout_response(f,"copied",r));char line[65536]{};REQUIRE(!fflush(f)&&!fseek(f,0,SEEK_SET)&&fgets(line,sizeof line,f));
  CHECK(strstr(line," walk_parallel_scan_trial_history=1 ")&&strstr(line," fanout_parallel_scan_trial_history=1 "));fclose(f);
  for(unsigned i=0;i<2;++i){auto bad=r;if(!i)bad.common.phase.parallel_walk.last_scan.trial_history=trial_history::retain_history;else bad.fanout.parallel_scan.native.trial_history=trial_history::retain_history;
    f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_fanout_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}}
void final_run(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen original{*old};const auto held=w.reserved_bytes(),current=main.current();
    larch3::resident_merger_walk_fanout_report r{};REQUIRE(w.walk_merger_fanout(h,1979,16,1,{2,128,2,1979,0,0},{2,128,6},larch3::fanout_radius_policy::endpoint_depth,material(),r,e));const auto& c=r.common;const auto& b=r.fanout;const auto& p=c.phase.parallel_walk;const auto& m=c.phase.jobs[0].working;
    scratch_scan(p.last_scan,p.lanes,11,10);scratch_scan(b.parallel_scan.native,b.parallel_scan.lanes,12,11);retired_bank(b.materialization_waves);
    CHECK(c.completed&&c.reserved_bytes==248*mib&&p.completed&&p.main_history==radius_spr_walk_main_history::commits_only&&p.execution.scan_calls==2&&p.execution.submitted==8&&p.execution.succeeded==8&&p.execution.refresh_completed==1&&p.execution.refresh_remap_bytes==88&&
      p.last_scan.scan.pairs==68&&p.last_scan.scan.scored_pairs==66&&p.last_scan.scan.query_count==67&&b.parallel_scan.native.scan.pairs==78&&b.parallel_scan.native.scan.scored_pairs==74&&b.parallel_scan.batch.submitted==4&&b.parallel_scan.batch.succeeded==4&&
      m.planned_additional_node_slots==2&&m.node_slots==12&&m.edge_slots==15&&m.trial_started==2&&m.trial_committed==2&&!m.trial_rolled_back&&!c.phase.jobs[0].scoring_budget.limit_bytes&&!c.phase.search.started&&
      c.baseline_added==1&&c.endpoint_added==1&&b.alternatives_added==6&&c.merge.graphs_added==9&&c.merge.source_nodes==109&&c.merge.source_edges==100&&!c.merge.add_failures&&main.current()==current&&w.reserved_bytes()==held&&original.unchanged(*old));
    const auto& waves=b.materialization_waves;CHECK(waves.attempted==2&&waves.completed==2&&waves.generated==6&&waves.preparation_succeeded==6&&waves.last_count==2);
    for(unsigned i=0;i<waves.last_count;++i){const auto& l=waves.last[i];CHECK(l.working.trial_started==1&&l.working.trial_rolled_back==1&&!l.working.trial_committed&&l.replay.rolled_back&&l.preparation.prepared&&l.prepared_add.added);}
    final_copy(r);larch3::object_handle out{};REQUIRE(w.publish_merger_prepared("out",h,out,pub,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(g->nodes.size()==24&&g->edges.size()==57&&g->mutations.size()==28&&validate_semantics(*g,{.memory=&scratch},e));fitch_test::frozen frozen{*g};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&original.unchanged(*old)&&frozen.unchanged(*g)&&validate_semantics(*g,{.memory=&scratch},e));final_copy(r);
  }CHECK(!main.current()&&!scratch.current());}
void checkpoint_copy(const larch3::resident_merger_walk_checkpoints_fanout_report& r){FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_checkpoints_fanout_response(f,"copied",r));char line[65536]{};REQUIRE(!fflush(f)&&!fseek(f,0,SEEK_SET)&&fgets(line,sizeof line,f));
  CHECK(strstr(line," checkpoint_parallel_scan_trial_history=1 ")&&strstr(line," fanout_parallel_scan_trial_history=0 "));fclose(f);
  auto bad=r;bad.fanout.parallel_scan.native.trial_history=trial_history::reuse_scratch;f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_checkpoints_fanout_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}
void checkpoint_failure(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen original{*old};const auto current=main.current(),held=w.reserved_bytes();
    larch3::resident_merger_walk_checkpoints_fanout_report r{};CHECK(!w.walk_merger_checkpoints_fanout(h,1979,16,1,{2,64,2,1979,0,0},{2,128,6},larch3::fanout_radius_policy::endpoint_depth,material(),r,e)&&e.code==errc::resource_limit);const auto& c=r.common;const auto& b=r.fanout;const auto& p=b.checkpoint_walk;retired_bank(b.materialization_waves);
    CHECK(c.attempted&&!c.completed&&c.reserved_bytes==248*mib&&c.baseline_added==1&&c.checkpoint_added==1&&c.completed_levels==1&&c.attempted_levels==2&&c.merge.graphs_added==3&&c.merge.source_nodes==31&&c.merge.source_edges==28&&!c.merge.add_failures&&c.status.phase==larch3::merger_phase::ready&&
      p.attempted&&!p.completed&&p.main_history==radius_spr_walk_main_history::commits_only&&p.completed_levels==1&&p.last_level==1&&!p.last_row&&p.execution.scan_calls==2&&p.execution.submitted==4&&p.execution.succeeded==4&&!p.execution.failed&&!p.execution.cancelled&&
      p.last_scan.trial_history==trial_history::reuse_scratch&&p.last_scan.scan.attempted&&p.last_scan.scan.baseline_scored&&p.last_scan.scan.pairs==64&&p.last_scan.scan.incomplete&&!p.last_scan.scan.complete&&!p.last_scan.journal_complete&&p.last_scan.initialized_lanes==1&&
      c.phase.jobs[0].working.planned_additional_node_slots==2&&c.phase.jobs[0].working.node_slots==11&&c.phase.jobs[0].working.edge_slots==12&&c.phase.jobs[0].working.trial_committed==1&&!c.phase.jobs[0].working.trial_rolled_back&&
      c.final[0].accepted_steps==1&&c.final[0].rng_state==1164400668813283478ULL&&!b.attempted&&!b.parallel_scan.attempted&&!b.parallel_scan.native.scan.attempted&&b.parallel_scan.native.trial_history==trial_history::retain_history&&!b.materialization_waves.generated&&
      main.current()==current&&w.reserved_bytes()==held&&original.unchanged(*old));checkpoint_copy(r);
    larch3::object_handle out{};REQUIRE(w.publish_merger_prepared("prefix",h,out,pub,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(wr::science(*g,literal(true),scratch,e,'h'));fitch_test::frozen prefix{*g};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&original.unchanged(*old)&&prefix.unchanged(*g)&&wr::science(*g,literal(true),scratch,e,'h'));checkpoint_copy(r);
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-resident-scratch-reuse-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(literal(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  final_run(path);checkpoint_failure(path);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("resident scratch-reuse guards pass");return failures?1:0;}
