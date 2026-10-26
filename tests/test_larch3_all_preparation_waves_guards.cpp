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
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"ALL preparation wave guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
fc::model star(unsigned families=0){fc::model m{};m.nodes=10+2*families;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=8+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,0,root,0,-0.0f);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,2+i,clade++,float(i+2));}
    fc::add(m,graft,2+2*color,0,1);fc::add(m,graft,3+2*color,1,1);}return m;}
larch3::workspace_options options(bool poison){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=poison?14:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
larch3::automatic_run_options policy(bool generation_failure){larch3::automatic_run_options p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=n.patience=1;
  n.explicit_scan_lanes=true;n.move_policy=larch3::automatic_move_policy::all_profitable;n.source_bytes=n.initial_tree_bytes=16*mib;
  n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;n.selection.selection_seed=1979;n.selection.radius=2;n.selection.pair_cap=64;n.radii.max_stages=1;
  auto& s=n.radii.scoring;s.scan_lanes=1;s.parsimony_coefficient=1;s.novelty_coefficient=0;s.delta_ceiling=-1;s.max_moves=0;s.query_bytes=__UINT64_MAX__;
  s.evaluation_lanes=4;s.evaluation_work_bytes=8*mib;s.evaluation_output_bytes=generation_failure?1:16*mib;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
bool read(FILE* f,char* bytes,size_t capacity){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(bytes,1,capacity-1,f);bytes[n]=0;return !ferror(f)&&n<capacity-1;}
void retired(const chunk& r){const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& q=d.evaluation_waves;
  CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!d.common.controller.current_bytes&&!q.working.current_bytes&&!q.assigned.current_bytes&&
    q.working.owners==4&&q.assigned.owners==4&&q.working.limit_bytes==32*mib&&q.assigned.limit_bytes==4*r.operation.rounds.radii.scoring.evaluation_output_bytes&&
    q.working.allocations&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&!d.generation.scoring.current_bytes&&!d.verification.scoring.current_bytes);
  CHECK(!d.evaluation_last.eligible&&!d.evaluation_batches_attempted&&!d.evaluation_batches_verified&&!d.evaluation_batches_completed&&!d.queries&&!q.queries&&!q.evaluated);
  for(unsigned row=0;row<4;++row)CHECK(!n.initial_trees[row].current_bytes&&!d.common.working[row].current_bytes&&!d.common.assigned[row].current_bytes&&!d.common.extracted[row].current_bytes&&
    !d.query[row].limit_bytes&&!d.query[row].allocations&&!d.evaluated[row]&&!d.negative[row]&&!d.selected_count[row]&&!d.cost_last[row].attempted);}
void copied(const chunk& r,bool prepared){char bytes[131072]{};for(unsigned which=0;which<2;++which){FILE* f=tmpfile();REQUIRE(f);
    CHECK((which?larch3::write_merger_optimize_chunk_response(f,"copied",true,r):larch3::write_merger_optimize_response(f,"copied",r.work.rounds))&&read(f,bytes,sizeof bytes)&&
      strstr(bytes,prepared?" last_candidate_wave_preparation_attempted=3":" last_candidate_wave_preparation_attempted=0")&&
      strstr(bytes,prepared?" last_candidate_wave_preparation_succeeded=12":" last_candidate_wave_preparation_succeeded=0")&&
      strstr(bytes,prepared?" last_candidate_wave_lane1_prepared=1":" last_candidate_wave_lane1_prepared=0"));fclose(f);}
  for(unsigned i=0;i<8;++i){auto bad=r;auto& q=bad.work.rounds.last.last.evaluation_waves;
    if(prepared){if(i==0)q.preparation_completed=4;if(i==1)q.preparation_submitted=13;if(i==2)q.last_preparation_batch.failed=1;
      if(i==3)q.last[1].preparation_status=merge_preparation_status::pending;if(i==4)q.last[1].preparation.prepared=false;
      if(i==5)q.last[1].preparation.scope=merge_preparation_scope::genomes_only;if(i==6)q.last[1].preparation.kind=merge_preparation_kind::selected_dag;
      if(i==7)q.last[1].prepared_add.added=!q.last[1].prepared_add.added;}
    else {if(i==0)q.preparation_attempted=1;if(i==1)q.preparation_completed=1;if(i==2)q.preparation_submitted=1;if(i==3)q.last_preparation_batch.started=true;
      if(i==4)q.last[1].preparation_status=merge_preparation_status::running;if(i==5)q.last[1].preparation.attempted=true;if(i==6)q.last[1].prepared_add.attempted=true;
      if(i==7)q.last[1].prepared_fragment.attempted=true;}
    FILE* f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_chunk_response(f,"copied",true,bad)&&ftell(f)==0);fclose(f);}}
void packet(const char* path,unsigned variant){const bool success=variant==0,generation_failure=variant==1,add_failure=variant==2;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(add_failure)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    const auto current=main.current(),held=w.reserved_bytes(),objects=w.object_count();chunk r{};const auto p=policy(generation_failure);
    CHECK(w.begin_merger_automatic(h,12,2,p,r,e)==success&&r.admitted&&r.completed==success&&r.after.initialized&&r.after.failed==!success&&r.after.terminal==!success&&
      r.after.next_iteration==uint64_t(success)&&r.after.completed_iterations==uint64_t(success)&&r.after.attempted_iterations==1&&r.after.objective_observed==success&&
      r.after.public_add_attempts==(success?14u:add_failure?9u:0u)&&main.current()==current&&w.reserved_bytes()==held&&held==112*mib&&w.object_count()==objects&&frozen.unchanged(*original));
    if(!success)CHECK(e.code==errc::resource_limit);const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& c=d.common;const auto& q=d.evaluation_waves;
    const uint64_t calls=generation_failure?1:3,jobs=generation_failure?4:12;
    CHECK(n.reserved_bytes==(generation_failure?288*mib+4:352*mib)&&n.baseline_added==(success?2u:0u)&&n.alternatives_added==(success?12u:add_failure?8u:0u)&&
      n.public_add_attempts==r.after.public_add_attempts&&c.merge.graphs_added==(success?15u:add_failure?9u:1u)&&c.merge.add_calls==(success?15u:add_failure?10u:1u)&&
      c.merge.source_nodes==(success?162u:add_failure?98u:10u)&&c.merge.source_edges==(success?147u:add_failure?89u:9u)&&c.merge.add_failures==uint64_t(add_failure)&&
      c.status.phase==(add_failure?larch3::merger_phase::failed:larch3::merger_phase::ready)&&c.replay_batches_attempted==calls&&c.replay_batches_verified==(generation_failure?0u:3u)&&
      c.replay_batches_completed==(success?3u:add_failure?2u:0u)&&q.attempted==calls&&q.verified==(generation_failure?0u:3u)&&q.completed==c.replay_batches_completed&&
      q.generated==(generation_failure?0u:12u)&&q.initialized_lanes==jobs&&q.submitted==jobs&&q.succeeded==(generation_failure?0u:12u)&&q.failed==(generation_failure?4u:0u)&&!q.cancelled&&
      q.last_count==4&&q.last_row==uint64_t(success)&&q.last_source_id==(success?13u:12u)&&!q.last_stage&&!q.last_generation);
    CHECK(q.preparation_attempted==(generation_failure?0u:3u)&&q.preparation_completed==(generation_failure?0u:3u)&&q.preparation_submitted==(generation_failure?0u:12u)&&
      q.preparation_succeeded==(generation_failure?0u:12u)&&!q.preparation_failed&&!q.preparation_cancelled&&q.last_preparation_batch.started==!generation_failure&&
      q.last_preparation_batch.submitted==(generation_failure?0u:4u)&&q.last_preparation_batch.succeeded==(generation_failure?0u:4u)&&!q.last_preparation_batch.failed&&!q.last_preparation_batch.cancelled);
    constexpr uint64_t indices[]{16,23,32,39,48,55};for(unsigned i=0;i<4;++i){const auto& lane=q.last[i];const auto& a=lane.replay.assignment;const auto& prep=lane.preparation;
      const auto rank=(generation_failure?0u:4u)+i/2;CHECK(lane.initialized&&lane.row==i%2&&lane.source_id==12+i%2&&!lane.generation&&lane.rank==rank&&lane.native_pairs==56&&
        lane.replay.selected.candidate_index==indices[rank]&&lane.replay.selected.score==5&&!lane.replay.selected.ua_score&&lane.replay.begun&&lane.replay.rolled_back&&
        lane.working.trial_started==1&&lane.working.trial_rolled_back==1&&!lane.working.trial_committed&&a.attempted&&a.verified==!generation_failure&&
        a.status==(generation_failure?sampling_job_status::failed:sampling_job_status::succeeded)&&a.add_attempted==(success||(add_failure&&!i))&&a.added==success&&
        !lane.term.attempted&&!lane.term.query.attempted&&!lane.prepared_fragment.attempted);
      if(generation_failure)CHECK(lane.preparation_status==merge_preparation_status::pending&&!prep.attempted&&!prep.prepared&&!prep.budget_current_bytes&&!lane.prepared_add.attempted);
      else CHECK(lane.preparation_status==merge_preparation_status::succeeded&&prep.attempted&&prep.prepared&&!prep.cancelled&&prep.problem==errc::none&&
        prep.scope==merge_preparation_scope::structural&&prep.kind==merge_preparation_kind::complete&&prep.source_nodes==11&&prep.source_edges==10&&
        prep.structural_names==8&&prep.structural_unique_names==8&&prep.structural_nodes==11&&prep.structural_clade_edges==10&&prep.structural_payload_bytes&&
        prep.budget_current_bytes&&prep.budget_current_bytes<=prep.budget_peak_bytes&&prep.budget_peak_bytes<=8*mib&&
        lane.prepared_add.attempted==a.add_attempted&&lane.prepared_add.added==a.added&&lane.prepared_add.structural==a.add_attempted&&
        lane.prepared_add.problem==((add_failure&&!i)?errc::resource_limit:errc::none));}
    for(unsigned row=0;row<2;++row)CHECK(c.phase.jobs[row].search.pairs==56&&c.phase.jobs[row].search.scored_pairs==56&&c.phase.jobs[row].search.ranked_moves==6&&
      c.baseline[row].attempted==success&&c.baseline[row].verified==success&&c.baseline[row].added==success&&c.baseline_score_status[row]==sampling_job_status::succeeded&&
      c.baseline_score[row].score==6&&!c.baseline_score[row].ua_score);
    CHECK(c.last.rank==(success?5u:add_failure?4u:0u)&&c.last.eligible==(success?2u:1u)&&c.last.added==(success?2u:0u)&&c.last.jobs[0].assignment.add_attempted==!generation_failure);
    retired(r);copied(r,!generation_failure);larch3::resident_merger_optimize_status_report s{};REQUIRE(w.inspect_merger_automatic(h,s,e));
    CHECK(s.initialized&&!s.stale&&s.ready==!add_failure&&s.usable==!add_failure&&s.state.count==2&&s.state.progress.mutation_revision==s.current_revision);
    if(!success){const saved terminal{s.state};const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();chunk rejected{};
      CHECK(!w.step_merger_automatic(h,1,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&!rejected.work.rounds.initial.snapshot.attempted&&
        main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(terminal.matches(s.state));}
    larch3::object_handle output{};if(add_failure){larch3::resident_merger_publish_report denied{};CHECK(!w.publish_merger("poisoned",h,output,denied,e)&&!output.owner);}
    else REQUIRE(w.publish_merger_prepared("output",h,output,published,e));larch3::resident_merger_retire_report retired_owner{};REQUIRE(w.retire_merger(h,retired_owner,e));
    CHECK(!retired_owner.released.current_bytes&&frozen.unchanged(*original)&&wr::science(*original,star(),scratch,e,'h'));
    if(!add_failure){const auto* g=w.graph_view(output,e);REQUIRE(g);CHECK(wr::science(*g,star(success?3:0),scratch,e,'h'));}
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-all-preparation-wave-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  for(unsigned variant=0;variant<3;++variant)packet(path,variant);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("ALL structural preparation guards pass");return failures?1:0;}
