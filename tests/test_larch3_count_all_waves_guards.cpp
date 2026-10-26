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
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"COUNT ALL wave guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
larch3::workspace_options options(bool add_failure){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=add_failure?14:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
fc::model star(unsigned families=0){fc::model m{};m.nodes=10+2*families;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=8+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,0,root,0,-0.0f);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,2+i,clade++,float(i+2));}
    fc::add(m,graft,2+2*color,0,1);fc::add(m,graft,3+2*color,1,1);}return m;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
larch3::automatic_round_options operation(bool generation_failure){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=p.patience=1;p.source_bytes=p.initial_tree_bytes=16*mib;
  p.move_policy=larch3::automatic_move_policy::all_profitable;p.selection.switch_after=__UINT64_MAX__;p.selection.min_leaves=2;p.selection.max_leaves=8;p.selection.selection_seed=1979;
  p.selection.radius=2;p.selection.pair_cap=64;p.radii.max_stages=1;auto& s=p.radii.scoring;s.scan_lanes=1;s.parsimony_coefficient=1;s.novelty_coefficient=0;s.delta_ceiling=-1;s.max_moves=0;s.query_bytes=__UINT64_MAX__;
  s.evaluation_lanes=4;s.evaluation_work_bytes=8*mib;s.evaluation_output_bytes=generation_failure?1:16*mib;return p;}
void unweighted(const rounds& n){const auto& d=n.last.last;const auto& c=d.common;const auto& q=d.evaluation_waves;
  CHECK(!d.evaluation_complete&&!d.captured&&!d.partition_prefix&&!d.shortlist_applied&&!d.shortlist_limit&&!d.evaluation_last.eligible&&!d.evaluation_batches_attempted&&
    !d.evaluation_batches_verified&&!d.evaluation_batches_completed&&!d.queries&&!q.queries&&!q.evaluated&&!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&
    !c.controller.current_bytes&&!q.working.current_bytes&&!q.assigned.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&
    !d.generation.scoring.current_bytes&&!d.verification.scoring.current_bytes);
  for(unsigned i=0;i<4;++i){CHECK(!d.evaluated[i]&&!d.negative[i]&&!d.selected_count[i]&&!d.eligible_candidates[i]&&!d.shortlisted_candidates[i]&&!d.cost_last[i].attempted&&
      !d.query[i].limit_bytes&&!d.query[i].allocations&&!n.initial_trees[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes&&
      !q.last[i].term.attempted&&!q.last[i].term.complete&&!q.last[i].term.query.attempted&&!d.evaluation_last.jobs[i].eligible);
    for(const auto& recipe:d.selected[i])CHECK(recipe.move.candidate_index==spr_no_id&&!recipe.cost&&!recipe.novel_partitions);}
  for(uint64_t i=0;i<n.last.attempted_stages;++i)CHECK(!n.last.stages[i].evaluated&&!n.last.stages[i].negative&&!n.last.stages[i].selected&&!n.last.stages[i].evaluation_batches);}
bool read(FILE* f,char* out,size_t cap){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(out,1,cap-1,f);out[n]=0;return !ferror(f)&&n<cap-1;}
void copied_prefix(const rounds& r){FILE* f=tmpfile();REQUIRE(f);char bytes[65536]{};
  CHECK(larch3::write_merger_optimize_response(f,"copied",r)&&read(f,bytes,sizeof bytes)&&strstr(bytes,"move_policy=1")&&strstr(bytes,"last_candidate_wave_row=2")&&
    strstr(bytes,"last_candidate_wave_lane0_rank=5")&&strstr(bytes,"last_candidate_wave_lane0_row=1")&&strstr(bytes,"last_candidate_wave_lane1_row=2"));fclose(f);
  for(unsigned i=0;i<16;++i){auto bad=r;auto& d=bad.last.last;auto& c=d.common;auto& q=d.evaluation_waves;
    if(i==0)q.last[0].row=3;if(i==1)q.last[0].source_id=12;if(i==2)q.last[0].native_pairs=0;if(i==3)q.last[0].rank=56;
    if(i==4){const auto first=q.last[0];q.last[0]=q.last[1];q.last[1]=first;}
    if(i==5)c.last.rank=4;if(i==6)c.last.eligible=2;if(i==7)c.last.added=2;if(i==8)c.last.jobs[1].assignment.added=false;if(i==9)c.last.jobs[1].selected.src=8;
    if(i==10){c.last.jobs[1]={};c.last.eligible=c.last.added=2;}if(i==11)q.queries=1;if(i==12)q.last[0].native_pairs=65;if(i==13)q.last[0].replay.selected.candidate_index=56;
    if(i==14)c.last.jobs[0].assignment.add_attempted=false;if(i==15)c.last.jobs[0].assignment.verified=false;
    f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}}
void materialize(const char* path,unsigned variant){const bool success=variant==0,generation_failure=variant==1,add_failure=variant==2;const uint64_t count=success?3:2;
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(add_failure)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    const auto current=main.current(),held=w.reserved_bytes(),objects=w.object_count();const auto p=operation(generation_failure);rounds r{};
    CHECK(w.collect_merger_auto_rounds(h,12,count,p,r,e)==success&&r.attempted&&r.completed==success&&r.attempted_iterations==1&&r.completed_iterations==uint64_t(success)&&
      r.objective_observed==success&&r.baseline_added==(success?count:0u)&&r.alternatives_added==(success?18u:add_failure?8u:0u)&&r.public_add_attempts==(success?21u:add_failure?9u:0u)&&
      held==112*mib&&r.reserved_bytes==(success?408*mib:generation_failure?288*mib+4:352*mib)&&main.current()==current&&w.reserved_bytes()==held&&w.object_count()==objects&&frozen.unchanged(*original));
    if(!success)CHECK(e.code==errc::resource_limit);const auto& d=r.last.last;const auto& c=d.common;const auto& q=d.evaluation_waves;
    CHECK(c.baseline_added==(success?count:0u)&&c.alternatives_added==r.alternatives_added&&c.merge.graphs_added==(success?22u:add_failure?9u:1u)&&c.merge.add_calls==(success?22u:add_failure?10u:1u)&&
      c.merge.add_failures==uint64_t(add_failure)&&c.merge.source_nodes==(success?238u:add_failure?98u:10u)&&c.merge.source_edges==(success?216u:add_failure?89u:9u)&&
      c.status.phase==(add_failure?larch3::merger_phase::failed:larch3::merger_phase::ready)&&c.replay_batches_attempted==(success?5u:generation_failure?1u:3u)&&
      c.replay_batches_verified==(success?5u:generation_failure?0u:3u)&&c.replay_batches_completed==(success?5u:add_failure?2u:0u)&&!c.last.batch.started&&
      c.last.rank==(success?5u:add_failure?4u:0u)&&c.last.eligible==(success?3u:1u)&&c.last.added==(success?3u:0u)&&
      c.last.jobs[0].eligible&&c.last.jobs[1].eligible==success&&c.last.jobs[2].eligible==success);
    for(unsigned row=0;row<count;++row)CHECK(c.baseline[row].verified==success&&c.baseline[row].added==success&&c.phase.jobs[row].search.pairs==56&&c.phase.jobs[row].search.scored_pairs==56&&c.phase.jobs[row].search.ranked_moves==6);
    const uint64_t jobs=success?18:generation_failure?4:12,last_count=success?2:4;
    CHECK(q.lanes==4&&q.lane_reserved_bytes==4*(8*mib+p.radii.scoring.evaluation_output_bytes)&&q.working.owners==4&&q.assigned.owners==4&&q.working.limit_bytes==32*mib&&
      q.assigned.limit_bytes==4*p.radii.scoring.evaluation_output_bytes&&q.attempted==c.replay_batches_attempted&&q.verified==c.replay_batches_verified&&q.completed==c.replay_batches_completed&&
      q.generated==(generation_failure?0u:jobs)&&q.initialized_lanes==jobs&&q.submitted==jobs&&q.succeeded==(generation_failure?0u:jobs)&&q.failed==(generation_failure?4u:0u)&&!q.cancelled&&
      q.last_count==last_count&&q.last_batch.started&&q.last_batch.submitted==last_count&&q.last_batch.succeeded==(generation_failure?0u:last_count)&&q.last_batch.failed==(generation_failure?4u:0u)&&
      q.last_row==(success?2u:0u)&&q.last_source_id==(success?14u:12u)&&!q.last_stage&&!q.last_generation);
    constexpr uint64_t indices[]{16,23,32,39,48,55};const uint64_t first=generation_failure?0:4;
    for(unsigned i=0;i<last_count;++i){const auto& lane=q.last[i];const auto& a=lane.replay.assignment;const uint64_t rank=success?5:first+i/2,row=success?i+1:i%2;
      CHECK(lane.initialized&&lane.row==row&&lane.source_id==12+row&&!lane.generation&&lane.rank==rank&&lane.native_pairs==56&&lane.replay.eligible&&lane.replay.begun&&lane.replay.rolled_back&&
        lane.replay.selected.candidate_index==indices[rank]&&lane.replay.selected.score==5&&!lane.replay.selected.ua_score&&a.attempted&&a.verified==!generation_failure&&
        a.status==(generation_failure?sampling_job_status::failed:sampling_job_status::succeeded)&&a.add_attempted==(success||(add_failure&&!i))&&a.added==success&&
        a.problem==((generation_failure||(add_failure&&!i))?errc::resource_limit:errc::none)&&lane.working.trial_started==1&&lane.working.trial_rolled_back==1&&!lane.working.trial_committed);}
    for(unsigned i=unsigned(last_count);i<4;++i)CHECK(!q.last[i].initialized&&!q.last[i].row&&!q.last[i].source_id&&!q.last[i].generation&&!q.last[i].rank&&!q.last[i].native_pairs);
    CHECK(c.last.jobs[0].selected.candidate_index==(success?55u:add_failure?48u:16u)&&c.last.jobs[0].assignment.add_attempted==!generation_failure&&c.last.jobs[0].assignment.added==success);
    if(success)CHECK(c.last.jobs[0].begun&&c.last.jobs[0].rolled_back&&c.last.jobs[0].assignment.verified&&c.last.jobs[1].assignment.added&&c.last.jobs[2].assignment.added);
    unweighted(r);if(success)copied_prefix(r);larch3::object_handle output{};
    if(add_failure){larch3::resident_merger_publish_report no_publication{};CHECK(!w.publish_merger("poisoned",h,output,no_publication,e)&&!output.owner);}
    else REQUIRE(w.publish_merger_prepared("output",h,output,published,e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*original)&&wr::science(*original,star(),scratch,e,'h'));
    if(!add_failure){const auto* g=w.graph_view(output,e);REQUIRE(g);CHECK(wr::science(*g,star(success?3:0),scratch,e,'h'));}
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-count-all-waves-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  for(unsigned i=0;i<3;++i)materialize(path,i);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("COUNT ALL materialization guards pass");return failures?1:0;}
