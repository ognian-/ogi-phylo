#include "weighted_radii_fixture.hpp"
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
using chunk=larch3::resident_merger_auto_chunk_report;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"weighted preparation wave guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
larch3::workspace_options options(bool poison){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=poison?14:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
larch3::automatic_run_options policy(bool query_failure){larch3::automatic_run_options p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=0;
  n.explicit_scan_lanes=n.explicit_scoring=true;n.source_bytes=n.initial_tree_bytes=16*mib;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;
  n.selection.selection_seed=1979;n.selection.radius=2;n.selection.pair_cap=64;n.radii.max_stages=1;auto& s=n.radii.scoring;s.scan_lanes=1;s.parsimony_coefficient=3;s.novelty_coefficient=1;
  s.delta_ceiling=-1;s.max_moves=6;s.query_bytes=query_failure?1:16*mib;s.evaluation_lanes=4;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
bool read(FILE* f,char* bytes,size_t capacity){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(bytes,1,capacity-1,f);bytes[n]=0;return !ferror(f)&&n<capacity-1;}
void retired(const chunk& r){const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& q=d.evaluation_waves;const auto& s=d.selected_waves;
  CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!d.common.controller.current_bytes&&!q.working.current_bytes&&!q.assigned.current_bytes&&
    q.lane_reserved_bytes==80*mib&&q.working.owners==4&&q.assigned.owners==4&&q.working.limit_bytes==16*mib&&q.assigned.limit_bytes==64*mib&&
    !s.lane_reserved_bytes&&!s.working.owners&&!s.working.limit_bytes&&!s.working.current_bytes&&!s.working.allocations&&!s.working.tracked_copy_bytes&&
    !s.assigned.owners&&!s.assigned.limit_bytes&&!s.assigned.current_bytes&&!s.assigned.allocations&&!s.assigned.tracked_copy_bytes&&!s.queries&&!s.evaluated);
  for(unsigned row=0;row<4;++row)CHECK(!n.initial_trees[row].current_bytes&&!d.common.working[row].current_bytes&&!d.common.assigned[row].current_bytes&&!d.common.extracted[row].current_bytes&&
    !d.query[row].current_bytes&&!s.last[row].term.attempted&&!s.last[row].term.query.attempted);}
void copied(const chunk& r,bool selected){char bytes[131072]{};for(unsigned which=0;which<2;++which){FILE* f=tmpfile();REQUIRE(f);
    CHECK((which?larch3::write_merger_optimize_chunk_response(f,"copied",true,r):larch3::write_merger_optimize_response(f,"copied",r.work.rounds))&&read(f,bytes,sizeof bytes)&&
      strstr(bytes,selected?" last_selected_wave_generated=6":" last_selected_wave_generated=0")&&
      strstr(bytes,selected?" last_selected_wave_preparation_succeeded=6":" last_selected_wave_preparation_succeeded=0"));fclose(f);}
  if(!selected)return;for(unsigned i=0;i<8;++i){auto bad=r;auto& d=bad.work.rounds.last.last;auto& s=d.selected_waves;
    if(i==0)s.lane_reserved_bytes=80*mib;if(i==1)s.working.owners=4;if(i==2)s.last[1].selected_count=4;if(i==3)s.last[1].rank=6;
    if(i==4)s.last[1].replay.selected.candidate_index=56;if(i==5)s.last[1].preparation.prepared=false;if(i==6)s.queries=1;if(i==7)s.last[1].prepared_add.attempted=true;
    FILE* f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_chunk_response(f,"copied",true,bad)&&ftell(f)==0);fclose(f);}}
void failure(const char* path,bool query_failure){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(!query_failure)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    const auto current=main.current(),held=w.reserved_bytes(),objects=w.object_count();chunk r{};const auto p=policy(query_failure);
    CHECK(!w.begin_merger_automatic(h,12,p,r,e)&&r.admitted&&!r.completed&&e.code==errc::resource_limit&&r.after.initialized&&r.after.failed&&r.after.terminal&&
      !r.after.next_iteration&&!r.after.completed_iterations&&r.after.attempted_iterations==1&&!r.after.objective_observed&&r.after.public_add_attempts==(query_failure?0u:5u)&&
      main.current()==current&&w.reserved_bytes()==held&&held==112*mib&&w.object_count()==objects&&frozen.unchanged(*original));
    const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& c=d.common;const auto& q=d.evaluation_waves;const auto& s=d.selected_waves;
    CHECK(n.reserved_bytes==(query_failure?280*mib+1:296*mib)&&!n.baseline_added&&n.alternatives_added==(query_failure?0u:4u)&&n.public_add_attempts==r.after.public_add_attempts&&
      c.merge.graphs_added==(query_failure?1u:5u)&&c.merge.add_calls==(query_failure?1u:6u)&&c.merge.add_failures==uint64_t(!query_failure)&&
      c.merge.source_nodes==(query_failure?10u:54u)&&c.merge.source_edges==(query_failure?9u:49u)&&c.status.phase==(query_failure?larch3::merger_phase::ready:larch3::merger_phase::failed)&&
      c.replay_batches_attempted==(query_failure?0u:2u)&&c.replay_batches_verified==(query_failure?0u:2u)&&c.replay_batches_completed==uint64_t(!query_failure)&&
      c.phase.jobs[0].search.pairs==56&&c.phase.jobs[0].search.scored_pairs==56&&c.phase.jobs[0].search.ranked_moves==6&&!c.baseline[0].attempted);
    CHECK(d.shortlist_applied&&d.shortlist_limit==18&&d.eligible_candidates[0]==6&&d.shortlisted_candidates[0]==6&&d.evaluation_complete==!query_failure&&
      d.evaluated[0]==(query_failure?0u:6u)&&d.negative[0]==(query_failure?0u:6u)&&d.selected_count[0]==(query_failure?0u:6u)&&d.queries==(query_failure?1u:6u)&&
      d.evaluation_batches_attempted==(query_failure?1u:2u)&&d.evaluation_batches_verified==d.evaluation_batches_attempted&&d.evaluation_batches_completed==(query_failure?0u:2u)&&
      q.lanes==4&&q.attempted==d.evaluation_batches_attempted&&q.verified==q.attempted&&q.completed==d.evaluation_batches_completed&&q.generated==(query_failure?4u:6u)&&
      q.queries==d.queries&&q.evaluated==d.evaluated[0]&&q.submitted==q.generated&&q.succeeded==q.generated&&!q.failed&&!q.cancelled&&q.last_count==(query_failure?4u:2u)&&
      !q.preparation_attempted&&!q.preparation_completed&&!q.last_preparation_batch.started&&d.evaluation_last.rank==(query_failure?0u:5u)&&
      d.evaluation_last.jobs[0].selected.candidate_index==(query_failure?16u:55u));
    constexpr uint64_t indices[]{16,23,32,39,48,55};for(unsigned i=0;i<q.last_count;++i){const auto& lane=q.last[i];const auto rank=(query_failure?0u:4u)+i;
      CHECK(lane.rank==rank&&lane.replay.selected.candidate_index==indices[rank]&&!lane.selected_count&&lane.replay.assignment.verified&&!lane.replay.assignment.add_attempted&&
        lane.term.complete==!query_failure&&lane.term.attempted==bool(!query_failure||!i)&&!lane.preparation.attempted&&!lane.prepared_add.attempted);
      if(!query_failure)CHECK(lane.term.negative&&lane.term.cost==-1&&lane.term.query.novel_partitions==2);}
    if(query_failure){CHECK(!s.lanes&&!s.attempted&&!s.verified&&!s.completed&&!s.generated&&!s.last_count&&!s.last_batch.started&&!s.preparation_attempted&&!c.last.eligible);
      for(const auto& lane:s.last)CHECK(!lane.initialized&&!lane.selected_count&&!lane.preparation.attempted&&!lane.prepared_add.attempted);}
    else {CHECK(s.lanes==4&&s.attempted==2&&s.verified==2&&s.completed==1&&s.initialized_lanes==6&&s.generated==6&&s.submitted==6&&s.succeeded==6&&!s.failed&&!s.cancelled&&
        s.last_count==2&&!s.last_row&&s.last_source_id==12&&!s.last_stage&&!s.last_generation&&s.last_batch.started&&s.last_batch.submitted==2&&s.last_batch.succeeded==2&&
        s.preparation_attempted==2&&s.preparation_completed==2&&s.preparation_submitted==6&&s.preparation_succeeded==6&&!s.preparation_failed&&!s.preparation_cancelled&&
        s.last_preparation_batch.started&&s.last_preparation_batch.submitted==2&&s.last_preparation_batch.succeeded==2&&!s.last_preparation_batch.failed&&!s.last_preparation_batch.cancelled);
      for(unsigned i=0;i<6;++i){const auto& recipe=d.selected[0][i];CHECK(recipe.move.candidate_index==indices[i]&&recipe.move.score==5&&!recipe.move.ua_score&&recipe.parsimony_delta==-1&&recipe.novel_partitions==2&&recipe.cost==-1);}
      for(unsigned i=0;i<2;++i){const auto& lane=s.last[i];const auto& a=lane.replay.assignment;const auto& prep=lane.preparation;
        CHECK(lane.initialized&&!lane.row&&lane.source_id==12&&!lane.generation&&lane.rank==4+i&&lane.native_pairs==56&&lane.selected_count==6&&
          lane.replay.selected.candidate_index==indices[4+i]&&lane.replay.begun&&lane.replay.rolled_back&&lane.working.trial_started==1&&lane.working.trial_rolled_back==1&&!lane.working.trial_committed&&
          a.attempted&&a.verified&&a.status==sampling_job_status::succeeded&&a.add_attempted==!i&&!a.added&&a.problem==(!i?errc::resource_limit:errc::none)&&
          lane.preparation_status==merge_preparation_status::succeeded&&prep.attempted&&prep.prepared&&!prep.cancelled&&prep.scope==merge_preparation_scope::structural&&
          prep.kind==merge_preparation_kind::complete&&prep.source_nodes==11&&prep.source_edges==10&&prep.structural_nodes==11&&prep.structural_names==8&&prep.structural_unique_names==8&&
          prep.budget_current_bytes&&prep.budget_current_bytes<=prep.budget_peak_bytes&&prep.budget_peak_bytes<=4*mib&&
          lane.prepared_add.attempted==!i&&!lane.prepared_add.added&&lane.prepared_add.structural==!i&&!lane.prepared_fragment.attempted);}
      for(unsigned i=2;i<4;++i)CHECK(!s.last[i].initialized&&!s.last[i].selected_count&&!s.last[i].preparation.attempted&&!s.last[i].prepared_add.attempted);
      CHECK(c.last.rank==4&&c.last.eligible==1&&!c.last.added&&c.last.jobs[0].selected.candidate_index==48&&c.last.jobs[0].assignment.add_attempted&&!c.last.jobs[0].assignment.added);}
    retired(r);copied(r,!query_failure);larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));
    CHECK(status.initialized&&!status.stale&&status.ready==query_failure&&status.usable==query_failure&&status.state.progress.mutation_revision==status.current_revision);
    const saved terminal{status.state};const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();chunk rejected{};
    CHECK(!w.step_merger_automatic(h,1,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&!rejected.work.rounds.initial.snapshot.attempted&&
      main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);REQUIRE(w.inspect_merger_automatic(h,status,e));CHECK(terminal.matches(status.state));
    larch3::object_handle output{};if(query_failure)REQUIRE(w.publish_merger_prepared("seed",h,output,published,e));
    else {larch3::resident_merger_publish_report denied{};CHECK(!w.publish_merger("poisoned",h,output,denied,e)&&!output.owner);}
    larch3::resident_merger_retire_report owner{};REQUIRE(w.retire_merger(h,owner,e));CHECK(!owner.released.current_bytes&&frozen.unchanged(*original)&&wr::science(*original,star(),scratch,e,'h'));
    if(query_failure){const auto* g=w.graph_view(output,e);REQUIRE(g);CHECK(wr::science(*g,star(),scratch,e,'h'));}
    copied(r,!query_failure); // Pointer-free phase reports remain usable after every borrowed owner retires.
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-weighted-preparation-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  failure(path,true);failure(path,false);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("weighted selected preparation guards pass");return failures?1:0;}
