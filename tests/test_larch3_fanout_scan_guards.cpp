#include "weighted_radii_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"mapped fanout scan guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& value){memcpy(bytes,&value,sizeof value);}bool matches(const T& value)const{return !memcmp(bytes,&value,sizeof value);}};
load_options options(memory_budget* memory=nullptr){return {.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=256};}
fc::model original(){fc::model m{};m.nodes=6;m.state[0][0]=m.state[3][0]=m.state[4][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
// Ordinary native files have no UA-genome field; only this App companion uses reference UA.
fc::model app_source(){auto m=original();m.state[0][0]=0;return m;}
struct fixture{memory_budget base_memory{16*mib},logical_memory{16*mib},projection_memory{16*mib},source_memory{16*mib};graph base{},projection{},source{};working_tree logical{};
  bool initialize(error& e){if(!fc::emit(original(),base,options(&base_memory),e))return false;auto o=options(&logical_memory);o.root_boundary={&base.genome_storage,base.nodes[base.root].genome};spr_result move{};
    if(!logical.initialize(base,o,e,{64})||!logical.apply(4,3,move,e)||!logical.snapshot(projection,options(&projection_memory),e))return false;
    tree_fitch f{};auto p=options(&projection_memory);p.root_boundary={&projection.genome_storage,projection.nodes[projection.root].genome};fitch_metrics report{};auto out=options(&source_memory);out.root_boundary=p.root_boundary;
    return f.initialize(projection,p,e)&&f.reassign(source,out,{2,8,1000000},report,e)&&report.source_score==3&&report.score==1&&!report.ua_score;}
};
struct lanes{memory_budget work[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}},score[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lane[4]{};radius_spr_candidate candidates[64]{};radius_spr_rank ranks[4]{};
  lanes(){for(unsigned i=0;i<4;++i)lane[i]={.working=&trees[i],.working_memory=&work[i],.memory=&score[i]};candidates[63].src=917;ranks[3].src=918;}
  radius_spr_parallel_job job(const fixture& f,working_fitch_scoring scoring=working_fitch_scoring::full_tree){auto o=options();o.root_boundary={&f.source.genome_storage,f.source.nodes[f.source.root].genome};
    return {.id=91,.source=&f.source,.logical_work=&f.logical,.logical_score=1,.logical_ua_score=0,.options=o,.algorithm={2,8,1000000},.operation={2,32,scoring},
      .max_moves=2,.lanes=lane,.lane_count=4,.candidates=candidates,.candidate_capacity=64,.ranks=ranks,.rank_capacity=4};}
};
void fixed_ua_and_join(){fixture f{};error e{};REQUIRE(f.initialize(e));constexpr int64_t ids[]{0,1,3,4,5,6};
  CHECK(f.logical.node_slots()==7&&!f.logical.node_at(2).active&&f.logical.node_at(6).active&&f.source.nodes.size()==6&&fitch_test::base(f.source,0,1)==1&&
    fitch_test::base(f.projection,1,1)==0&&fitch_test::base(f.source,1,1)==1&&fitch_test::base(f.projection,5,1)==0&&fitch_test::base(f.source,5,1)==1);
  for(unsigned i=0;i<6;++i)CHECK(f.source.nodes[i].source_id==ids[i]);
  const auto logical_metrics=f.logical.metrics;const auto live=f.logical_memory.current(),allocations=f.logical_memory.allocation_count(),copies=f.logical_memory.tracked_copy_bytes();fitch_test::frozen frozen{f.source};
  memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    const working_fitch_scoring modes[]{working_fitch_scoring::full_tree,working_fitch_scoring::affected_ancestors};
    for(const auto mode:modes){lanes bank{};auto job=bank.job(f,mode);sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_parallel(job,batch,e));const auto& report=job.report;
      CHECK(report.scan.complete&&report.journal_complete&&report.scan.baseline_scored&&report.scan.baseline_score==1&&!report.scan.baseline_ua_score&&report.scan.initial_nodes==6&&report.scan.initial_node_slots==7&&
        !report.scan.node_slots&&!report.scan.edge_slots&&report.active_lanes==4&&report.initialized_lanes==4&&batch.started&&batch.workers_used==4&&batch.submitted==4&&batch.succeeded==4&&!batch.failed&&!batch.cancelled&&
        report.scan.pairs==8&&report.scan.scored_pairs==4&&report.scan.invalid_pairs==4&&report.scan.query_count==5&&!report.scan.ranked_moves&&frozen.unchanged(f.source)&&
        !memcmp(&logical_metrics,&f.logical.metrics,sizeof logical_metrics)&&f.logical_memory.current()==live&&f.logical_memory.allocation_count()==allocations&&f.logical_memory.tracked_copy_bytes()==copies);
      CHECK(bank.candidates[4].src==5&&bank.candidates[4].dst==6&&!bank.candidates[4].valid&&!bank.candidates[4].scored&&bank.candidates[4].problem==errc::invalid_graph&&bank.candidates[4].problem_offset==6);
      memory_budget serial_memory{16*mib},serial_score{4*mib};working_tree serial{};auto o=options(&serial_memory);o.root_boundary={&f.base.genome_storage,f.base.nodes[f.base.root].genome};spr_result moved{};
      REQUIRE(serial.initialize(f.base,o,e,{64})&&serial.apply(4,3,moved,e));radius_spr_candidate expected[64]{};radius_spr_rank ranked[4]{};o.memory=&serial_score;
      radius_spr_collect_job control{.id=91,.working=&serial,.memory=&serial_score,.options=o,.algorithm={2,8,1000000},.operation={2,32,2,radius_spr_collect_acceptance::strict_profitable,radius_spr_collect_mode::ranked,mode},
        .candidates=expected,.candidate_capacity=64,.ranks=ranked,.rank_capacity=4};REQUIRE(run_radius_spr_collect(control));
      CHECK(control.report.pairs==report.scan.pairs&&control.report.scored_pairs==report.scan.scored_pairs&&control.report.invalid_pairs==report.scan.invalid_pairs);
      for(uint64_t i=0;i<report.scan.pairs;++i){const auto& a=bank.candidates[i];const auto& b=expected[i];CHECK(a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.attempted==b.attempted&&a.valid==b.valid&&a.scored==b.scored&&a.score==b.score&&a.ua_score==b.ua_score&&a.problem==b.problem&&a.problem_offset==b.problem_offset);}
      uint64_t end{};for(unsigned i=0;i<4;++i){const auto& lane=bank.lane[i];const auto boundary=bank.trees[i].boundary();CHECK(lane.initialized&&lane.status==sampling_job_status::succeeded&&lane.begin==end&&lane.end>lane.begin&&lane.report.initial_node_slots==6&&
          bank.trees[i].source()==&f.source&&!bank.trees[i].trial_pending()&&!bank.trees[i].metrics.trial_committed&&bank.trees[i].metrics.trial_started==bank.trees[i].metrics.trial_rolled_back&&
          !bank.score[i].current()&&boundary.storage==&f.source.genome_storage&&boundary.genome.id==f.source.nodes[f.source.root].genome.id);end=lane.end;}
      CHECK(end==report.scan.pairs&&bank.candidates[63].src==917&&bank.ranks[3].src==918);
    }
  }CHECK(!controller.current());}
void binding_rejections(){fixture f{};error e{};REQUIRE(f.initialize(e));memory_budget controller{16*mib};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));
    for(unsigned i=0;i<10;++i){lanes bank{};auto job=bank.job(f);sampling_spr_batch_metrics batch{};batch.workers_requested=77;batch.submitted=99;
      const auto old_id=f.source.nodes[2].source_id;const auto weight=f.source.edges[0].weight;const auto reference=f.source.strings[0];const auto leaf=f.source.nodes[3].genome;const auto ua=f.source.nodes[f.source.root].genome;
      const auto name=f.source.nodes[3].compat_sample.offset;const auto letter=f.source.strings[name];const auto at=f.source.nodes[1].outgoing_begin;const auto first=f.source.outgoing[at],second=f.source.outgoing[at+1];
      if(i==0)f.source.nodes[2].source_id=1;if(i==1)f.source.nodes[2].source_id=2;if(i==2)f.source.edges[0].weight=0.0f;if(i==3)f.source.strings[0]='C';
      if(i==4)f.source.nodes[3].genome=f.source.nodes[4].genome;if(i==5)f.source.nodes[f.source.root].genome=f.source.nodes[4].genome;if(i==6)f.source.strings[name]='z';
      if(i==7){f.source.outgoing[at]=second;f.source.outgoing[at+1]=first;}if(i==8)job.logical_work=reinterpret_cast<const working_tree*>(&job);if(i==9)job.logical_work=&bank.trees[0];
      const saved old_job{job};const saved old_batch{batch};const saved old_lanes{bank.lane};const saved old_candidates{bank.candidates};const saved old_ranks{bank.ranks};
      const auto current=controller.current(),allocations=controller.allocation_count(),copies=controller.tracked_copy_bytes();e={errc::io,772,"sentinel"};
      CHECK(!executor.run_radius_spr_parallel(job,batch,e)&&old_job.matches(job)&&old_batch.matches(batch)&&old_lanes.matches(bank.lane)&&old_candidates.matches(bank.candidates)&&old_ranks.matches(bank.ranks)&&
        controller.current()==current&&controller.allocation_count()==allocations&&controller.tracked_copy_bytes()==copies&&!bank.trees[0].memory());
      if(i<8)CHECK(e.code==errc::invalid_graph);else CHECK(e.code==errc::io&&e.offset==772);
      f.source.nodes[2].source_id=old_id;f.source.edges[0].weight=weight;f.source.strings[0]=reference;f.source.nodes[3].genome=leaf;f.source.nodes[f.source.root].genome=ua;f.source.strings[name]=letter;f.source.outgoing[at]=first;f.source.outgoing[at+1]=second;
    }
    lanes bank{};auto job=bank.job(f);job.logical_ua_score=1;sampling_spr_batch_metrics batch{};CHECK(!executor.run_radius_spr_parallel(job,batch,e)&&e.code==errc::invalid_graph&&job.report.scan.attempted&&job.report.scan.baseline_scored&&
      job.report.scan.baseline_score==1&&!job.report.scan.baseline_ua_score&&!job.report.journal_complete&&!job.report.scan.pairs&&!job.report.scan.ranked_moves&&job.report.initialized_lanes==1&&!batch.started&&!batch.submitted);
    CHECK(bank.lane[0].initialized&&!bank.trees[0].trial_pending()&&!bank.trees[0].metrics.trial_committed&&!bank.score[0].current());for(unsigned i=1;i<4;++i)CHECK(!bank.lane[i].initialized&&!bank.trees[i].memory());
  }CHECK(!controller.current());}
void copied_ranges(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=512*mib;o.max_nodes=64;o.max_edges=256;o.merge_bytes=32*mib;
    o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=32;o.max_search_leaves=8;o.tile_sites=2;
    larch3::workspace w{main,o};larch3::object_handle input{};larch3::merger_handle h{};larch3::resident_merger_begin_report begin{};
    REQUIRE(w.load("source",path,input,e)&&w.begin_merger("builder",input,h,begin,e)&&w.drop_graph(input,e));larch3::resident_merger_walk_fanout_report r{};
    REQUIRE(w.walk_merger_fanout(h,1979,16,1,{2,32,1,1979,0,0},{2,32,2},{4,4*mib,16*mib},r,e));const auto& scan=r.fanout.parallel_scan;const auto& n=scan.native;
    const auto& walk=r.common.phase.jobs[0].search;
    CHECK(walk.initial_score==2&&walk.initial_ua_score==1&&walk.score==1&&!walk.ua_score&&walk.accepted_steps==1&&walk.profitable_commits==1&&walk.last.chosen_index==2&&walk.last.src==3&&walk.last.dst==4);
    CHECK(r.common.completed&&r.common.baseline_added==1&&r.common.endpoint_added==1&&scan.attempted&&scan.source_id==16&&n.journal_complete&&n.scan.complete&&n.scan.baseline_score==1&&!n.scan.baseline_ua_score&&
      n.scan.initial_nodes==6&&n.scan.initial_node_slots>6&&!n.scan.node_slots&&!n.scan.edge_slots&&n.active_lanes==4&&n.initialized_lanes==4&&scan.batch.started&&scan.batch.submitted==4&&scan.batch.succeeded==4&&scan.batch.workers_used==4&&
      !r.fanout.ranked_moves&&!r.fanout.alternatives_added&&!r.fanout.materialization_waves.attempted&&r.fanout.materialization_waves.working.owners==4&&!r.fanout.materialization_waves.working.current_bytes&&!r.fanout.materialization_waves.assigned.current_bytes);
    uint64_t end{};for(unsigned i=0;i<4;++i){const auto& lane=scan.lanes[i];CHECK(lane.initialized&&lane.status==sampling_job_status::succeeded&&lane.begin==end&&lane.end>lane.begin&&lane.scan.initial_node_slots==6);end=lane.end;}CHECK(end==n.scan.pairs);
    FILE* f=tmpfile();REQUIRE(f);char line[16384]{};CHECK(larch3::write_merger_walk_fanout_response(f,"copied",r)&&!fflush(f)&&!fseek(f,0,SEEK_SET)&&fgets(line,sizeof line,f)&&
      strstr(line," fanout_parallel_scan_lanes=4 ")&&strstr(line," fanout_parallel_scan_batch_submitted=4 ")&&strstr(line," fanout_parallel_scan_lane0_initial_node_slots=6 ")&&strstr(line," fanout_parallel_scan_node_slots=0 "));fclose(f);
    for(unsigned i=0;i<8;++i){auto bad=r;auto& s=bad.fanout.parallel_scan;if(i==0)s.native.active_lanes=5;if(i==1)s.lanes[0].begin=1;if(i==2)++s.lanes[1].begin;if(i==3)++s.lanes[3].end;
      if(i==4)s.lanes[2].scan.initial_node_slots=s.native.scan.initial_node_slots;if(i==5)++s.source_id;if(i==6)++s.native.scan.ranked_moves;if(i==7)s.lanes[0].status=sampling_job_status::pending;
      f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_fanout_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);
    f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_fanout_response(f,"copied",r));fclose(f);
  }CHECK(!main.current());}
} // namespace
int main(){fixed_ua_and_join();binding_rejections();char directory[]="/tmp/ogi-fanout-scan-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{16*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(app_source(),g,options(&memory),e)||!save_native(g,path,writer,e))return 1;}
  copied_ranges(path);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("mapped fanout scan guards pass");return failures?1:0;}
