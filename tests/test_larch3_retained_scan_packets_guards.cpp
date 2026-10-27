#include "final_context_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"resident retained packet guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
fc::model quiet(){fc::model m{};m.nodes=4;m.name[2]='a';m.name[3]='b';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;}
larch3::workspace_options options(){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=128;o.max_edges=512;o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
larch3::fanout_materialization_options material(uint64_t packet=3){larch3::fanout_materialization_options m{4,4*mib,16*mib};m.packet_pairs=packet;return m;}
radius_spr_walk_options walk(uint64_t steps=2){return {2,128,steps,1979,0,0};}
radius_spr_collect_options collect(uint64_t cap=128){return {2,cap,2};}
template<class T>bool empty_cohort(const T& c){return !c.forks_attempted&&!c.forks_completed&&!c.fork_ns&&!c.promotions_attempted&&!c.promotions_completed&&!c.promoted_lanes&&!c.promotion_ns;}
void released(const larch3::resident_merger_walk_fanout_report& r){CHECK(!r.common.source_budget.current_bytes&&!r.common.controller.current_bytes);for(unsigned i=0;i<4;++i)CHECK(!r.common.working[i].current_bytes&&!r.common.assigned[i].current_bytes);CHECK(!r.fanout.materialization_waves.working.current_bytes&&!r.fanout.materialization_waves.assigned.current_bytes);}
void copied(const larch3::resident_merger_walk_fanout_report& r){FILE* file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_walk_fanout_response(file,"copied",r));fclose(file);}
void default_admission(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::resident_merger_walk_fanout_report r{};const larch3::fanout_materialization_options ignored{1,__UINT64_MAX__,__UINT64_MAX__};
    REQUIRE(w.walk_merger_fanout(h,1979,16,1,walk(1),collect(),ignored,r,e));CHECK(r.common.completed&&r.fanout.completed&&!r.common.phase.parallel_walk.attempted&&!r.fanout.parallel_scan.attempted&&empty_cohort(r.common.phase.parallel_walk.cohort)&&!r.fanout.parallel_scan.source_preparation.attempted);released(r);copied(r);larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);
  }CHECK(!main.current());}
void baseline_failure(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto m=material();m.output_bytes=1;larch3::resident_merger_walk_fanout_report r{};CHECK(!w.walk_merger_fanout(h,1979,16,1,walk(),collect(),m,r,e)&&e.code==errc::resource_limit);const auto& p=r.common.phase.parallel_walk;
    CHECK(r.common.baseline_added==1&&!r.common.endpoint_added&&r.common.merge.graphs_added==2&&!r.common.merge.add_failures&&p.attempted&&!p.completed&&p.cohort.forks_attempted==1&&p.cohort.forks_completed==1&&!p.cohort.promotions_attempted&&!p.execution.refresh_attempted&&
      p.last_scan.scan.attempted&&!p.last_scan.scan.baseline_scored&&p.last_scan.scan.query_count==1&&!p.execution.submitted&&!r.common.phase.jobs[0].search.rng_draws&&!r.common.phase.jobs[0].search.accepted_steps&&!r.fanout.attempted&&!r.fanout.parallel_scan.source_preparation.attempted&&!r.fanout.materialization_waves.attempted);released(r);copied(r);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);
  }CHECK(!main.current());}
void endpoint_prefix(const char* path,bool retained){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report publication{};REQUIRE(w.publish_merger_prepared("prior",h,prior,publication,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    larch3::resident_merger_walk_fanout_report r{};CHECK(!w.walk_merger_fanout(h,1979,16,1,walk(),collect(1),material(retained?3:0),r,e)&&e.code==errc::resource_limit);const auto& c=r.common;const auto& p=c.phase.parallel_walk;const auto& f=r.fanout;const auto& s=f.parallel_scan;const auto& preparation=s.source_preparation;
    CHECK(c.attempted&&!c.completed&&c.baseline_added==1&&c.endpoint_added==1&&c.status.phase==larch3::merger_phase::ready&&c.merge.graphs_added==3&&!c.merge.add_failures&&c.phase.jobs[0].search.accepted_steps==2&&c.phase.jobs[0].search.score==6&&!c.phase.jobs[0].search.ua_score&&
      p.completed&&p.execution.scan_calls==2&&f.attempted&&!f.completed&&!f.ranked_moves&&!f.alternatives_added&&!f.materialization_waves.attempted&&s.attempted&&s.native.scan.baseline_scored&&s.native.scan.baseline_score==6&&!s.native.scan.baseline_ua_score&&s.native.scan.incomplete&&s.native.scan.pairs==1&&s.native.scan.query_count==1&&!s.batch.submitted&&
      s.native.scan.initial_nodes==12&&s.native.scan.initial_edges==11&&s.native.scan.initial_node_slots==12&&s.native.scan.initial_edge_slots==15&&frozen.unchanged(*original));
    if(retained){const auto& cohort=p.cohort;CHECK(cohort.forks_attempted==4&&cohort.forks_completed==4&&cohort.promotions_attempted==1&&cohort.promotions_completed==1&&cohort.promoted_lanes==4&&!p.execution.refresh_attempted&&!p.execution.refresh_completed&&!p.execution.refresh_ns&&
        p.last_scan.scan.initial_nodes==11&&p.last_scan.scan.initial_edges==10&&p.last_scan.scan.initial_node_slots==11&&p.last_scan.scan.initial_edge_slots==12&&!p.last_scan.scan.complete&&p.last_lookup&&p.last_packets.last_begin==60&&p.last_packets.last_end==63&&p.last_scan.scan.pairs==68&&p.last_scan.scan.scored_pairs==61&&
        p.packets.logical_queries==124&&p.packets.lookup_queries==91&&p.packets.physical_queries==215&&preparation.attempted==1&&preparation.completed==1&&preparation.allocations&&preparation.copy_bytes&&preparation.remap_bytes);}
    else{CHECK(empty_cohort(p.cohort)&&p.execution.refresh_attempted==1&&p.execution.refresh_completed==1&&p.execution.refresh_allocations&&!p.last_lookup&&p.last_scan.scan.initial_edge_slots==12&&!preparation.attempted&&!preparation.completed&&!preparation.total_ns&&!preparation.allocations&&!preparation.copy_bytes&&!preparation.remap_bytes);
      for(uint64_t lane=0;lane<p.last_scan.active_lanes;++lane)CHECK(p.lanes[lane].scan.initial_edge_slots==10);}
    released(r);copied(r);
    if(retained)for(unsigned which=0;which<4;++which){auto bad=r;auto& phase=bad.common.phase.parallel_walk;if(!which)phase.last_scan.scan.initial_edge_slots=10;if(which==1){++phase.execution.refresh_attempted;++phase.execution.refresh_completed;++phase.rows[0].execution.refresh_attempted;++phase.rows[0].execution.refresh_completed;}if(which==2)bad.fanout.parallel_scan.source_preparation.completed=0;if(which==3){++phase.cohort.promoted_lanes;++phase.rows[0].cohort.promoted_lanes;}FILE* file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_walk_fanout_response(file,"copied",bad)&&ftell(file)==0);fclose(file);}
    larch3::object_handle prefix{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("prefix",h,prefix,publication,e)&&w.retire_merger(h,retired,e));const auto* out=w.graph_view(prefix,e);REQUIRE(out);CHECK(!retired.released.current_bytes&&out->samples.size()==8&&validate_semantics(*out,{.memory=&scratch},e)&&validate_semantics_dense(*out,{.memory=&scratch},e)&&frozen.unchanged(*original));
  }CHECK(!main.current()&&!scratch.current());}
void zero_commits(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::resident_merger_walk_fanout_report r{};REQUIRE(w.walk_merger_fanout(h,1979,16,1,walk(),collect(),material(),r,e));const auto& native=r.common.phase.jobs[0].search;const auto& p=r.common.phase.parallel_walk;const auto& s=r.fanout.parallel_scan;const auto& preparation=s.source_preparation;
    CHECK(r.common.completed&&r.common.baseline_added==1&&!native.accepted_steps&&!native.rng_draws&&native.no_eligible&&native.completed_steps==1&&native.score_known&&!native.score&&!native.ua_score&&native.pairs==2&&native.invalid_pairs==2&&!native.scored_pairs&&native.query_count==1&&
      p.completed&&p.cohort.forks_attempted==4&&p.cohort.forks_completed==4&&!p.cohort.promotions_attempted&&!p.cohort.promoted_lanes&&!p.execution.refresh_attempted&&p.packets.logical_queries==1&&p.packets.physical_queries==1&&!p.packets.lookup_attempted&&!p.last_lookup&&
      r.fanout.completed&&!r.fanout.ranked_moves&&!r.fanout.alternatives_added&&s.native.scan.complete&&s.native.scan.pairs==2&&s.native.scan.invalid_pairs==2&&s.native.scan.query_count==1&&preparation.attempted==1&&preparation.completed==1&&preparation.allocations&&preparation.remap_bytes);released(r);copied(r);
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("quiet",h,out,published,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(!retired.released.current_bytes&&g->nodes.size()==4&&g->edges.size()==3&&g->samples.size()==2&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-resident-retained-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{},small[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);snprintf(small,sizeof small,"%s/quiet.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{},q{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!fc::emit(quiet(),q,{.memory=&memory},e)||!save_native(g,path,writer,e)||!save_native(q,small,writer,e))return 1;}
  default_admission(path);baseline_failure(path);endpoint_prefix(path,false);endpoint_prefix(path,true);zero_commits(small);CHECK(!unlink(path)&&!unlink(small)&&!rmdir(directory));if(!failures)puts("resident retained cohorts, late endpoint sources, honest geometry and ordered paid prefixes pass");return failures?1:0;}
