#include "weighted_radii_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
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
using rounds=larch3::resident_merger_auto_rounds_report;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"packed evaluation wave guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
larch3::workspace_options options(){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
fc::model star(bool c_pair=false){fc::model m{};m.nodes=c_pair?12:10;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  if(c_pair){m.state[11][0]=1;fc::add(m,0,10,0,-0.0f);for(unsigned i=0;i<8;++i){if(i==2){fc::add(m,10,11,2,1);++i;}else fc::add(m,10,2+i,i<2?i:i-1,float(i+2));}
    fc::add(m,11,4,0,1);fc::add(m,11,5,1,1);}return m;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
larch3::automatic_round_options operation(unsigned variant){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=p.patience=1;p.source_bytes=p.initial_tree_bytes=16*mib;
  p.selection.switch_after=__UINT64_MAX__;p.selection.min_leaves=2;p.selection.max_leaves=8;p.selection.selection_seed=1979;p.selection.radius=2;p.selection.pair_cap=64;p.radii.max_stages=1;
  auto& s=p.radii.scoring;s.scan_lanes=1;s.parsimony_coefficient=3;s.novelty_coefficient=1;s.delta_ceiling=-1;s.max_moves=1;s.query_bytes=variant==2?1:16*mib;
  s.evaluation_lanes=4;s.evaluation_work_bytes=8*mib;s.evaluation_output_bytes=variant==1?1:16*mib;return p;}
bool read(FILE* f,char* out,size_t cap){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(out,1,cap-1,f);out[n]=0;return !ferror(f)&&n<cap-1;}
void rejected_copy(const rounds& bad){FILE* f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}
void copied_provenance(const rounds& r,bool complete){FILE* f=tmpfile();REQUIRE(f);char bytes[65536]{};
  CHECK(larch3::write_merger_optimize_response(f,"copied",r)&&read(f,bytes,sizeof bytes));fclose(f);
  if(complete){CHECK(strstr(bytes,"last_candidate_wave_row=1")&&strstr(bytes,"last_candidate_wave_lane0_row=1")&&strstr(bytes,"last_candidate_wave_lane0_source_id=13")&&
      strstr(bytes,"last_candidate_wave_lane0_rank=1")&&strstr(bytes,"last_candidate_wave_lane1_rank=2")&&strstr(bytes,"last_candidate_wave_lane0_native_pairs=56")&&!strstr(bytes,"last_candidate_wave_lane2_row="));
    for(unsigned i=0;i<5;++i){auto bad=r;auto& lane=bad.last.last.evaluation_waves.last[2];if(i==0)lane.row=1;if(i==1)lane.source_id=12;if(i==2)lane.generation=1;if(i==3)lane.rank=1;if(i==4)lane.native_pairs=1;rejected_copy(bad);}
  }else{
    CHECK(strstr(bytes,"last_candidate_wave_row=0")&&strstr(bytes,"last_candidate_wave_lane3_row=1")&&strstr(bytes,"last_candidate_wave_lane3_source_id=13")&&strstr(bytes,"last_candidate_wave_lane3_rank=0"));
    for(unsigned i=0;i<10;++i){auto bad=r;auto& d=bad.last.last;auto& w=d.evaluation_waves;auto& lane=w.last[3];
      if(i==0)lane.row=2;if(i==1)lane.source_id=12;if(i==2)lane.generation=1;if(i==3)lane.rank=3;if(i==4)lane.replay.selected.candidate_index=56;
      if(i==5)d.evaluation_last.rank=1;if(i==6)d.evaluation_last.jobs[0].selected.candidate_index=23;
      if(i==7){w.last_row=1;w.last_source_id=13;}if(i==8)lane.native_pairs=0;if(i==9)lane.native_pairs=65;rejected_copy(bad);}
  }}
void packed(const char* path,unsigned variant){const bool success=variant==0,generation_failure=variant==1;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));const auto current=main.current(),held=w.reserved_bytes(),objects=w.object_count();const auto p=operation(variant);rounds r{};
    CHECK(w.collect_merger_auto_rounds(h,12,2,p,r,e)==success&&r.attempted&&r.completed==success&&r.attempted_iterations==1&&r.completed_iterations==uint64_t(success)&&
      r.objective_observed==success&&r.baseline_added==(success?2u:0u)&&r.alternatives_added==(success?2u:0u)&&r.public_add_attempts==(success?4u:0u)&&
      main.current()==current&&w.reserved_bytes()==held&&w.object_count()==objects);if(!success)CHECK(e.code==errc::resource_limit);
    const auto& d=r.last.last;const auto& c=d.common;const auto& q=d.evaluation_waves;const auto jobs=success?6u:4u;
    CHECK(d.shortlist_applied&&d.shortlist_limit==3&&d.evaluation_complete==success&&d.queries==(success?6u:generation_failure?0u:1u)&&
      d.evaluation_batches_attempted==(success?2u:1u)&&d.evaluation_batches_verified==(success?2u:generation_failure?0u:1u)&&d.evaluation_batches_completed==(success?2u:0u)&&
      c.status.phase==larch3::merger_phase::ready&&c.merge.graphs_added==(success?5u:1u)&&c.merge.add_calls==(success?5u:1u)&&!c.merge.add_failures&&
      c.baseline_added==(success?2u:0u)&&c.alternatives_added==(success?2u:0u)&&c.replay_batches_attempted==uint64_t(success)&&c.replay_batches_completed==uint64_t(success));
    for(unsigned row=0;row<2;++row){CHECK(d.eligible_candidates[row]==6&&d.shortlisted_candidates[row]==3&&d.evaluated[row]==(success?3u:0u)&&d.negative[row]==(success?3u:0u)&&d.selected_count[row]==uint64_t(success)&&
      c.baseline[row].verified==success&&c.baseline[row].added==success&&c.phase.jobs[row].search.pairs==56&&c.phase.jobs[row].search.scored_pairs==56&&
      !r.initial_trees[row].current_bytes&&!c.working[row].current_bytes&&!c.assigned[row].current_bytes&&!c.extracted[row].current_bytes&&!d.query[row].current_bytes);
      if(success)CHECK(d.selected[row][0].move.candidate_index==16&&d.selected[row][0].cost==-1&&d.selected[row][0].novel_partitions==2);}
    CHECK(q.lanes==4&&q.lane_reserved_bytes==4*(p.radii.scoring.evaluation_work_bytes+p.radii.scoring.evaluation_output_bytes)&&q.working.owners==4&&q.assigned.owners==4&&
      q.working.limit_bytes==32*mib&&q.assigned.limit_bytes==4*p.radii.scoring.evaluation_output_bytes&&!q.working.current_bytes&&!q.assigned.current_bytes&&
      q.attempted==(success?2u:1u)&&q.verified==(success?2u:generation_failure?0u:1u)&&q.completed==(success?2u:0u)&&q.generated==(generation_failure?0u:jobs)&&
      q.queries==d.queries&&q.evaluated==(success?6u:0u)&&q.initialized_lanes==jobs&&q.submitted==jobs&&q.succeeded==(generation_failure?0u:jobs)&&q.failed==(generation_failure?4u:0u)&&!q.cancelled&&
      q.last_batch.started&&q.last_batch.submitted==(success?2u:4u)&&q.last_count==(success?2u:4u)&&q.last_row==uint64_t(success)&&q.last_source_id==(success?13u:12u)&&!q.last_stage&&!q.last_generation);
    constexpr uint64_t failure_indices[]{16,23,32,16},success_indices[]{23,32};
    for(unsigned i=0;i<(success?2u:4u);++i){const auto& lane=q.last[i];const uint64_t expected_row=success?1u:uint64_t(i==3),rank=success?i+1u:i==3?0u:i;
      CHECK(lane.initialized&&lane.row==expected_row&&lane.source_id==12+expected_row&&!lane.generation&&lane.rank==rank&&lane.native_pairs==56&&lane.replay.eligible&&lane.replay.begun&&lane.replay.rolled_back&&
        lane.replay.selected.candidate_index==(success?success_indices[i]:failure_indices[i])&&lane.replay.selected.score==5&&!lane.replay.selected.ua_score&&
        lane.replay.assignment.attempted&&lane.replay.assignment.verified==!generation_failure&&!lane.replay.assignment.add_attempted&&!lane.replay.assignment.added&&
        lane.term.attempted==(success||(!generation_failure&&!i))&&lane.term.complete==success&&lane.working.trial_started==1&&lane.working.trial_rolled_back==1&&!lane.working.trial_committed);
      CHECK(lane.replay.assignment.status==(generation_failure?sampling_job_status::failed:sampling_job_status::succeeded));
      if(generation_failure)CHECK(lane.replay.problem==errc::resource_limit&&lane.replay.assignment.problem==errc::resource_limit);}
    CHECK(d.evaluation_last.rank==(success?2u:0u)&&d.evaluation_last.eligible==1&&d.evaluation_last.jobs[success?1:0].eligible&&
      d.evaluation_last.jobs[success?1:0].selected.candidate_index==(success?32u:16u)&&!d.evaluation_last.jobs[success?0:1].eligible&&
      !d.cost_last[0].complete&&!r.initial_source.current_bytes&&!c.controller.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes);
    if(success)CHECK(!d.cost_last[0].attempted&&d.cost_last[1].complete&&d.cost_last[1].cost==-1);
    else CHECK(d.cost_last[0].attempted==!generation_failure&&!d.cost_last[1].attempted);
    copied_provenance(r,success);larch3::object_handle output{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired_owner{};
    REQUIRE(w.publish_merger_prepared("prefix",h,output,published,e)&&w.retire_merger(h,retired_owner,e));const auto* g=w.graph_view(output,e);REQUIRE(g);
    CHECK(!retired_owner.released.current_bytes&&wr::science(*g,star(success),scratch,e,'h'));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-packed-waves-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  for(unsigned i=0;i<3;++i)packed(path,i);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("packed evaluation wave guards pass");return failures?1:0;}
