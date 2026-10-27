#include "weighted_radii_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
#include "../src/larch3_checkpoint_fanout_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wr=weighted_radii_test;using history=radius_spr_walk_main_history;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"resident commits-only guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
fc::model literal(bool checkpoint=false){fc::model m{};m.nodes=checkpoint?12:10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  if(checkpoint){fc::add(m,0,11,0,-0.0f);constexpr uint64_t children[]{10,3,4,5,7,8,9};constexpr float weights[]{1,3,4,5,7,8,9};for(unsigned i=0;i<7;++i)fc::add(m,11,children[i],i,weights[i]);fc::add(m,10,2,0,1);fc::add(m,10,6,1,1);}return m;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=248*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=0;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;o.radius_scoring=working_fitch_scoring::affected_ancestors;return o;}
larch3::fanout_materialization_options material(){return {4,4*mib,16*mib};}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
void replay_only(const spr_metrics& m,uint64_t moves){CHECK(m.planned_additional_node_slots==2&&m.node_slots==10+moves&&m.edge_slots==9+3*moves&&m.live_nodes==10+moves&&m.live_edges==9+moves&&m.trial_started==moves&&m.trial_committed==moves&&!m.trial_rolled_back);}
void omitted(const radius_spr_walk_step& s){CHECK(s.main_history==history::commits_only&&!s.history_attempted&&!s.history_completed&&!s.history_complete&&!s.history_ns);}
void owned(const larch3::resident_parallel_evaluation_report& b){CHECK(b.lanes==4&&b.lane_reserved_bytes==80*mib&&b.working.owners==4&&b.assigned.owners==4&&b.working.limit_bytes==16*mib&&b.assigned.limit_bytes==64*mib&&!b.working.current_bytes&&!b.assigned.current_bytes);}
void final_copy(const larch3::resident_merger_walk_fanout_report& r){FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_fanout_response(f,"copied",r));char line[65536]{};REQUIRE(!fflush(f)&&!fseek(f,0,SEEK_SET)&&fgets(line,sizeof line,f));
  CHECK(strstr(line," walk_parallel_main_history=1 ")&&strstr(line," walk_parallel_refresh_remap_bytes=88 "));fclose(f);
  for(unsigned i=0;i<2;++i){auto bad=r;if(!i)bad.common.phase.parallel_walk.main_history=history::all_trials;else bad.common.phase.jobs[0].search.last.main_history=history(255);
    f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_fanout_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}}
void final_run(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen before{*old};const auto current=main.current(),held=w.reserved_bytes();
    larch3::resident_merger_walk_fanout_report r{};REQUIRE(w.walk_merger_fanout(h,1979,16,1,{2,128,2,1979,0,0},{2,128,6},larch3::fanout_radius_policy::endpoint_depth,material(),r,e));const auto& c=r.common;const auto& b=r.fanout;const auto& p=c.phase.parallel_walk;const auto& last=c.phase.jobs[0].search.last;
    CHECK(c.completed&&c.reserved_bytes==248*mib&&c.baseline_added==1&&c.endpoint_added==1&&c.status.nodes==24&&c.status.edges==57&&c.merge.graphs_added==9&&c.merge.source_nodes==109&&c.merge.source_edges==100&&!c.merge.add_failures&&
      b.alternatives_added==6&&b.rank[5].jobs[0].selected.candidate_index==48&&b.rank[5].jobs[0].selected.dst==11&&main.current()==current&&w.reserved_bytes()==held&&w.object_count()==1&&before.unchanged(*old));replay_only(c.phase.jobs[0].working,2);omitted(last);owned(b.materialization_waves);
    CHECK(p.attempted&&p.completed&&p.main_history==history::commits_only&&p.execution.scan_calls==2&&p.execution.submitted==8&&p.execution.succeeded==8&&p.execution.refresh_completed==1&&p.execution.refresh_remap_bytes==88&&
      p.last_scan.scan.initial_node_slots==11&&last.move.new_parent==11&&last.chosen_index==61&&last.scan.node_slots==11&&last.scan.edge_slots==12&&!c.phase.jobs[0].scoring_budget.limit_bytes&&!c.phase.search.started&&
      b.parallel_scan.native.scan.initial_node_slots==12&&b.parallel_scan.native.scan.initial_nodes==12&&!b.parallel_scan.native.scan.node_slots&&b.materialization_waves.generated==6&&b.materialization_waves.preparation_succeeded==6);
    for(unsigned i=0;i<4;++i)CHECK(p.lanes[i].scan.node_slots==p.lanes[i].scan.initial_node_slots&&p.lanes[i].scan.scored_pairs&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes);
    for(unsigned i=0;i<b.materialization_waves.last_count;++i)CHECK(b.materialization_waves.last[i].working.trial_started==1&&b.materialization_waves.last[i].working.trial_rolled_back==1&&!b.materialization_waves.last[i].working.trial_committed);
    final_copy(r);larch3::object_handle out{};REQUIRE(w.publish_merger_prepared("out",h,out,pub,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(g->nodes.size()==24&&g->edges.size()==57&&g->mutations.size()==28&&validate_semantics(*g,{.memory=&scratch},e));fitch_test::frozen frozen{*g};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*g)&&before.unchanged(*old)&&validate_semantics(*g,{.memory=&scratch},e));final_copy(r);
  }CHECK(!main.current()&&!scratch.current());}
void checkpoint_copy(const larch3::resident_merger_walk_checkpoints_fanout_report& r){FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_checkpoints_fanout_response(f,"copied",r));char line[65536]{};REQUIRE(!fflush(f)&&!fseek(f,0,SEEK_SET)&&fgets(line,sizeof line,f));CHECK(strstr(line," checkpoint_parallel_main_history=1 "));fclose(f);
  auto bad=r;bad.fanout.checkpoint_walk.main_history=history::all_trials;f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_checkpoints_fanout_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}
void checkpoint_failure(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen before{*old};
    larch3::resident_merger_walk_checkpoints_fanout_report r{};CHECK(!w.walk_merger_checkpoints_fanout(h,1979,16,1,{2,64,2,1979,0,0},{2,128,6},larch3::fanout_radius_policy::endpoint_depth,material(),r,e)&&e.code==errc::resource_limit);const auto& c=r.common;const auto& p=r.fanout.checkpoint_walk;
    CHECK(c.attempted&&!c.completed&&c.reserved_bytes==248*mib&&c.baseline_added==1&&c.checkpoint_added==1&&c.completed_levels==1&&c.attempted_levels==2&&c.merge.graphs_added==3&&c.merge.source_nodes==31&&c.merge.source_edges==28&&!c.merge.add_failures&&
      c.level[0].jobs[0].segment.last.move.new_parent==10&&c.final[0].rng_state==1164400668813283478ULL&&c.final[0].accepted_steps==1&&p.main_history==history::commits_only&&p.execution.scan_calls==2&&p.execution.submitted==4&&p.execution.succeeded==4&&
      p.completed_levels==1&&p.last_level==1&&p.last_scan.scan.initial_node_slots==11&&p.last_scan.scan.pairs==64&&!p.last_scan.journal_complete&&!r.fanout.attempted&&!r.fanout.materialization_waves.generated);
    replay_only(c.phase.jobs[0].working,1);omitted(c.level[0].jobs[0].segment.last);omitted(c.level[1].jobs[0].segment.last);owned(r.fanout.materialization_waves);checkpoint_copy(r);
    larch3::object_handle out{};REQUIRE(w.publish_merger_prepared("prefix",h,out,pub,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(wr::science(*g,literal(true),scratch,e,'h'));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&before.unchanged(*old)&&wr::science(*g,literal(true),scratch,e,'h'));checkpoint_copy(r);
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-resident-commits-only-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(literal(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  final_run(path);checkpoint_failure(path);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("resident commits-only WALK guards pass");return failures?1:0;}
