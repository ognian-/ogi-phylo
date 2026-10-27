#include "weighted_radii_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
#include "../src/larch3_resume_response.hpp"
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
void check(bool v,int line){if(!v){fprintf(stderr,"resident packet scan guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies;};ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
larch3::workspace_options options(){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
radius_spr_walk_options walk(uint64_t cap=128){return {2,cap,1,1979,0,0};}
radius_spr_collect_options collect(uint64_t cap=128){return {2,cap,2};}
larch3::fanout_materialization_options material(){larch3::fanout_materialization_options m{4,4*mib,16*mib};m.packet_pairs=3;m.source_policy=radius_spr_source_policy::identical_sibling_leaves;return m;}
void released(const larch3::resident_merger_walk_fanout_report& r){CHECK(!r.common.source_budget.current_bytes&&!r.common.controller.current_bytes);for(unsigned i=0;i<4;++i)CHECK(!r.common.working[i].current_bytes&&!r.common.assigned[i].current_bytes);CHECK(!r.fanout.materialization_waves.working.current_bytes&&!r.fanout.materialization_waves.assigned.current_bytes);}
void cheap(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));
    for(unsigned which=0;which<4;++which){auto a=walk();auto m=material();if(!which)m.lanes=1;if(which==1)m.source_policy=radius_spr_source_policy(255);if(which==2)m.packet_pairs=__UINT64_MAX__;if(which==3)a.selection=radius_spr_walk_selection::random_weighted;
      const auto memory=observe(main);const auto held=w.reserved_bytes();larch3::resident_merger_walk_fanout_report r{};r.common.operation=a;r.fanout.operation=collect();r.fanout.materialization=m;
      CHECK(!w.walk_merger_fanout(h,1979,16,1,r.common.operation,r.fanout.operation,r.fanout.materialization,r,e)&&e.code==(which==2?errc::overflow:errc::invalid_graph)&&!r.common.attempted&&!r.common.initial.attempted&&!r.fanout.attempted&&
        r.common.operation.selection==a.selection&&r.fanout.materialization.packet_pairs==m.packet_pairs&&r.fanout.materialization.source_policy==m.source_policy&&same(memory,observe(main))&&held==w.reserved_bytes());
      REQUIRE(w.inspect_merger(h,after,e));CHECK(before.phase==after.phase&&before.nodes==after.nodes&&before.edges==after.edges&&before.merger.current_bytes==after.merger.current_bytes&&before.merger.allocations==after.merger.allocations);}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);
  }CHECK(!main.current());}
void syntax(){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::command_frontend f{parse};const char* scans[]{"scan(3)","scan(3,unknown_policy)","scan(3,all_nodes,all_nodes)","scan(18446744073709551615,all_nodes)","scan(unknown_packet,all_nodes)"};
    for(const auto* scan:scans){char source[2048]{};REQUIRE(snprintf(source,sizeof source,"merger_optimize_drift_begin(builder,1979,16,0,sampling(minimum_uniform,16777216,16777216),rounds(3,1,1,128,0,execution(1,1,0,0,scoring(0,1,16777216))),drift(uniform,final,1,0,0,1000,1000000,1,fanout(2,4,4194304,16777216,%s)));",scan)>0);const auto memory=observe(main);
      CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid);larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&!w.object_count()&&same(memory,observe(main)));}
  }CHECK(!main.current()&&!parse.current());}
// One million logical pairs would need at least96MB of candidate records.
// P3 succeeds under the existing16MiB controller; no hidden CAP-sized journal
// can be allocated by the coarse, WALK, endpoint or materialization plans.
void bounded_plan(const char* path){memory_budget main{64*mib};error e{};CHECK(1000000*sizeof(radius_spr_candidate)>options().controller_bytes);
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::resident_merger_walk_fanout_report r{};
    REQUIRE(w.walk_merger_fanout(h,1979,16,1,walk(1000000),collect(1000000),material(),r,e));CHECK(r.common.completed&&r.common.baseline_added==1&&r.common.endpoint_added==1&&r.fanout.completed&&r.common.operation.pair_cap==1000000&&r.fanout.operation.pair_cap==1000000&&r.fanout.materialization.packet_pairs==3);released(r);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);
  }CHECK(!main.current());}
void walk_barrier(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::resident_merger_walk_fanout_report r{};CHECK(!w.walk_merger_fanout(h,1979,16,1,walk(1),collect(),material(),r,e)&&e.code==errc::resource_limit);const auto& p=r.common.phase.parallel_walk;const auto& scan=p.last_scan;
    CHECK(r.common.baseline_added==1&&!r.common.endpoint_added&&r.common.merge.graphs_added==2&&!r.common.merge.add_failures&&!r.fanout.attempted&&p.attempted&&!p.completed&&p.execution.scan_calls==1&&!p.execution.submitted&&
      !r.common.phase.jobs[0].search.rng_draws&&!r.common.phase.jobs[0].search.accepted_steps&&scan.scan.baseline_scored&&scan.scan.baseline_score==6&&!scan.scan.baseline_ua_score&&scan.scan.incomplete&&scan.scan.pairs==1&&scan.sources.prepared&&scan.sources.representative_sources==4&&
      p.packets.logical_queries==1&&p.packets.physical_queries==1&&!p.packets.lookup_attempted&&!p.last_packets.enumeration_complete&&!p.last_packets.attempted_packets);released(r);
    FILE* file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_walk_fanout_response(file,"barrier",r));fclose(file);larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);
  }CHECK(!main.current());}
void partial(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report publication{};REQUIRE(w.publish_merger_prepared("prior",h,prior,publication,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    larch3::resident_merger_walk_fanout_report r{};CHECK(!w.walk_merger_fanout(h,1979,16,1,walk(),collect(1),material(),r,e)&&e.code==errc::resource_limit);const auto& c=r.common;const auto& f=r.fanout;const auto& scan=f.parallel_scan;const auto& physical=c.phase.parallel_walk;const auto& choice=c.phase.jobs[0].search.last;
    CHECK(c.attempted&&!c.completed&&c.baseline_added==1&&c.endpoint_added==1&&c.status.phase==larch3::merger_phase::ready&&c.merge.graphs_added==3&&!c.merge.add_failures&&f.attempted&&!f.completed&&!f.ranked_moves&&!f.alternatives_added&&!f.materialization_waves.attempted&&
      choice.committed&&choice.src==2&&choice.dst==3&&!choice.chosen_index&&!choice.chosen_ordinal&&choice.chosen_score==6&&choice.chosen_ua_score==1&&physical.completed&&physical.last_lookup&&physical.packets.logical_queries==29&&physical.packets.lookup_queries==3&&physical.packets.physical_queries==32&&
      !physical.last_scan.journal_complete&&!physical.last_scan.scan.complete&&physical.last_scan.scan.pairs==28&&physical.last_scan.scan.scored_pairs==3&&physical.last_scan.scan.query_count==3&&physical.last_packets.last_begin==0&&physical.last_packets.last_end==3&&
      scan.attempted&&scan.native.source_policy==radius_spr_source_policy::identical_sibling_leaves&&scan.native.sources.prepared&&scan.native.scan.baseline_scored&&scan.native.scan.baseline_score==6&&scan.native.scan.baseline_ua_score==1&&scan.native.scan.incomplete&&scan.native.scan.pairs==1&&scan.native.scan.query_count==1&&
      !scan.native.journal_complete&&!scan.packets.enumeration_complete&&!scan.packets.attempted_packets&&!scan.batch.submitted&&frozen.unchanged(*original));released(r);
    FILE* file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_walk_fanout_response(file,"prefix",r));fclose(file);
    for(unsigned which=0;which<3;++which){auto bad=r;if(!which)bad.common.phase.parallel_walk.last_scan.journal_complete=true;if(which==1)++bad.common.phase.parallel_walk.packets.physical_queries;if(which==2)++bad.fanout.parallel_scan.packets.completed_packets;
      file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_walk_fanout_response(file,"prefix",bad)&&ftell(file)==0);fclose(file);}
    larch3::object_handle prefix{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("prefix",h,prefix,publication,e)&&w.retire_merger(h,retired,e));const auto* out=w.graph_view(prefix,e);REQUIRE(out);CHECK(!retired.released.current_bytes&&out->samples.size()==8&&validate_semantics(*out,{.memory=&scratch},e)&&validate_semantics_dense(*out,{.memory=&scratch},e)&&frozen.unchanged(*original));
  }CHECK(!main.current()&&!scratch.current());}
larch3::automatic_run_options policy(){larch3::automatic_run_options p{};p.total_iterations=3;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=0;n.explicit_scan_lanes=true;n.source_bytes=n.initial_tree_bytes=16*mib;n.sampling_policy=minimum_sampling_policy::full_minimum_trees;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;n.selection.radius=2;n.selection.pair_cap=128;n.radii.max_stages=1;n.radii.scoring.parsimony_coefficient=0;n.radii.scoring.delta_ceiling=-1;
  auto& d=p.drift;d.enabled=true;d.max_attempts=1;d.sample_seed=1979;d.objective_source_bytes=16*mib;d.walk=walk();d.fanout=collect();d.materialization=material();return p;}
void binding(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=policy();larch3::resident_merger_auto_chunk_report r{};REQUIRE(w.begin_merger_automatic(h,16,p,r,e));p=r.operation;larch3::resident_merger_optimize_status_report before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const saved owned{before.state};const auto memory=observe(main);
    CHECK(before.state.operation.drift.materialization.packet_pairs==3&&before.state.operation.drift.materialization.source_policy==radius_spr_source_policy::identical_sibling_leaves);
    for(unsigned which=0;which<2;++which){auto state=before.state;if(!which)++state.operation.drift.materialization.packet_pairs;else state.operation.drift.materialization.source_policy=radius_spr_source_policy::all_nodes;const saved old{state};CHECK(!w.collect_merger_auto_chunk(h,16,1,p,state,r,e)&&!r.admitted&&e.code==errc::invalid_graph&&old.matches(state)&&same(memory,observe(main)));}
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(owned.matches(after.state));FILE* file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_optimize_status_response(file,"owned",after));fclose(file);
    for(unsigned which=0;which<2;++which){auto bad=after;if(!which)bad.state.operation.drift.materialization.lanes=1;else bad.state.operation.drift.materialization.source_policy=radius_spr_source_policy(255);file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_status_response(file,"owned",bad)&&ftell(file)==0);fclose(file);}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);
  }CHECK(!main.current());}
} // namespace
int main(){syntax();char directory[]="/tmp/ogi-resident-scan-packet-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  cheap(path);bounded_plan(path);walk_barrier(path);partial(path);binding(path);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("resident packet scan admission, bounded planning and saved/report guards pass");return failures?1:0;}
