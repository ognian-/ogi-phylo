#include "collect_all_fixture.hpp"
#include "fitch_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ac=all_collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using chunk=larch3::resident_merger_auto_chunk_report;using state=larch3::automatic_run_state;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"baseline-LAST guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
ac::projection seed(){ac::projection p{};for(auto edge:ac::base)p.add(edge);p.finish();return p;}
void literals(){auto p=seed();CHECK(p.nodes==11&&p.count==12&&p.mutations==11);
  for(auto edge:ac::alternatives[0])p.add(edge);for(auto edge:ac::alternatives[4])p.add(edge);p.finish();CHECK(p.nodes==14&&p.count==19&&p.mutations==14);
  bool lowered{};for(uint64_t i=0;i<p.count;++i)if(p.edges[i].parent==14&&p.edges[i].child==7)lowered=p.edges[i].weight==1;CHECK(lowered);
  for(auto edge:ac::baseline)p.add(edge);p.finish();CHECK(p.nodes==17&&p.count==26&&p.mutations==18);}
larch3::workspace_options options(bool late){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=late?14:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
larch3::automatic_run_options operation(unsigned variant){larch3::automatic_run_options p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=n.patience=1;n.source_bytes=n.initial_tree_bytes=16*mib;
  n.move_policy=variant==2?larch3::automatic_move_policy::weighted_best:larch3::automatic_move_policy::all_profitable;n.selection.switch_after=__UINT64_MAX__;
  n.selection.min_leaves=2;n.selection.max_leaves=8;n.selection.selection_seed=1979;n.selection.radius=2;n.selection.pair_cap=64;n.radii.max_stages=1;
  auto& s=n.radii.scoring;s.scan_lanes=1;s.parsimony_coefficient=variant==2?3:1;s.novelty_coefficient=variant==2?1:0;s.delta_ceiling=-1;s.max_moves=variant==2?1:0;
  s.query_bytes=variant==2?1:__UINT64_MAX__;s.evaluation_lanes=4;s.evaluation_work_bytes=8*mib;s.evaluation_output_bytes=variant==1?1:16*mib;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
bool read(FILE* f,char* out,size_t cap){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(out,1,cap-1,f);out[n]=0;return !ferror(f)&&n<cap-1;}
void copied(const chunk& r,bool late){char bytes[65536]{};for(unsigned i=0;i<2;++i){FILE* f=tmpfile();REQUIRE(f);const bool written=i?larch3::write_merger_optimize_chunk_response(f,"copied",true,r):
    larch3::write_merger_optimize_response(f,"copied",r.work.rounds);
    CHECK(written&&read(f,bytes,sizeof bytes)&&strstr(bytes,"baseline_added=0")&&strstr(bytes,late?"alternatives_added=4":"alternatives_added=0")&&
      strstr(bytes,late?"public_add_attempts=5":"public_add_attempts=0"));if(late)CHECK(strstr(bytes,"last_all_replay_ordinal=1"));fclose(f);}}
void retired(const chunk& r){const auto& n=r.work.rounds;const auto& d=n.last.last;CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!d.common.controller.current_bytes&&
  !d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!n.initial_trees[i].current_bytes&&!d.common.working[i].current_bytes&&!d.common.assigned[i].current_bytes&&!d.common.extracted[i].current_bytes&&!d.query[i].current_bytes);}
void failed(const char* path,unsigned variant){const bool late=variant==0,generation=variant==1,query=variant==2;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(late)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    const auto current=main.current(),held=w.reserved_bytes(),objects=w.object_count();const auto p=operation(variant);state cursor{};chunk r{};
    CHECK(!w.collect_merger_auto_chunk(h,12,2,p,cursor,r,e)&&r.admitted&&!r.completed&&e.code==errc::resource_limit&&cursor.progress.initialized&&cursor.progress.failed&&cursor.progress.terminal&&
      !cursor.progress.next_iteration&&!cursor.progress.completed_iterations&&cursor.progress.attempted_iterations==1&&!cursor.progress.objective_observed&&!cursor.progress.best_observed_objective&&!cursor.progress.idle_iterations&&
      cursor.progress.public_add_attempts==(late?5u:0u)&&main.current()==current&&w.reserved_bytes()==held&&w.object_count()==objects&&frozen.unchanged(*original));
    const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& c=d.common;const auto& q=d.evaluation_waves;
    CHECK(n.initial.complete&&n.initial.preparation.minimum_mutations==5&&n.iterations[0].collector_entered&&!n.iterations[0].completed&&!n.completed_iterations&&!n.objective_observed&&
      !n.baseline_added&&n.alternatives_added==(late?4u:0u)&&n.public_add_attempts==(late?5u:0u)&&n.last.attempted_stages==1&&!n.last.completed_stages&&!n.last.refresh_attempts&&
      n.reserved_bytes==(late?352*mib:generation?288*mib+4:352*mib+2)&&c.merge.graphs_added==(late?5u:1u)&&c.merge.add_calls==(late?6u:1u)&&c.merge.add_failures==uint64_t(late)&&
      c.merge.source_nodes==(late?51u:11u)&&c.merge.source_edges==(late?48u:12u)&&c.status.phase==(late?larch3::merger_phase::failed:larch3::merger_phase::ready));
    for(unsigned row=0;row<2;++row){const auto& scan=c.phase.jobs[row].search;const auto& b=c.baseline[row];
      CHECK(scan.complete&&scan.baseline_scored&&scan.baseline_score==4&&!scan.baseline_ua_score&&scan.pairs==20&&scan.scored_pairs==12&&
        n.initial.rows[row].score==4&&!n.initial.rows[row].ua_score&&b.attempted==late&&b.verified==late&&!b.added&&b.add_attempted==bool(late&&!row));
      if(late)CHECK(b.status==sampling_job_status::succeeded&&b.score==4&&!b.ua_score&&b.nodes==10&&b.edges==9&&b.mutations==4&&
        b.problem==(!row?errc::resource_limit:errc::none)&&c.assigned[row].allocations);
      else CHECK(c.baseline_score_status[row]==sampling_job_status::succeeded&&c.baseline_score[row].score==4&&!c.baseline_score[row].ua_score&&
        c.assigned[row].allocations&&!c.assigned[row].current_bytes&&!b.problem_offset&&b.problem==errc::none);
    }
    CHECK(c.baseline_batch.started==late&&c.baseline_batch.submitted==(late?2u:0u)&&c.baseline_batch.succeeded==(late?2u:0u)&&!c.baseline_batch.failed&&!c.baseline_batch.cancelled&&
      !c.baseline_added&&c.alternatives_added==(late?4u:0u)&&c.replay_batches_attempted==(query?0u:1u)&&c.replay_batches_verified==uint64_t(late)&&c.replay_batches_completed==uint64_t(late));
    CHECK(q.lanes==4&&q.working.owners==4&&q.assigned.owners==4&&q.working.limit_bytes==32*mib&&q.assigned.limit_bytes==(generation?4:64*mib)&&
      q.lane_reserved_bytes==(generation?32*mib+4:96*mib)&&q.attempted==1&&q.verified==uint64_t(!generation)&&q.completed==uint64_t(late)&&q.generated==(generation?0u:4u)&&
      q.initialized_lanes==4&&q.submitted==4&&q.succeeded==(generation?0u:4u)&&q.failed==(generation?4u:0u)&&!q.cancelled&&q.last_count==4&&
      q.last_row==uint64_t(late)&&q.last_source_id==(late?13u:12u)&&!q.last_stage&&!q.last_generation&&q.queries==uint64_t(query)&&!q.evaluated);
    constexpr uint64_t index[]{6,15};for(unsigned i=0;i<4;++i){const auto& lane=q.last[i];const auto& a=lane.replay.assignment;const uint64_t row=query?i/2:i%2,rank=query?i%2:i/2;
      CHECK(lane.initialized&&lane.row==row&&lane.source_id==12+row&&!lane.generation&&lane.rank==rank&&lane.native_pairs==20&&lane.replay.selected.candidate_index==index[rank]&&
        lane.replay.selected.score==3&&!lane.replay.selected.ua_score&&lane.replay.begun&&lane.replay.rolled_back&&a.attempted&&a.verified==!generation&&a.add_attempted==late&&a.added==late&&
        a.status==(generation?sampling_job_status::failed:sampling_job_status::succeeded)&&a.problem==((generation||(query&&!i))?errc::resource_limit:errc::none)&&
        lane.term.attempted==bool(query&&!i)&&!lane.term.complete&&lane.working.trial_started==1&&lane.working.trial_rolled_back==1&&!lane.working.trial_committed);}
    if(late)CHECK(c.last.rank==1&&c.last.eligible==2&&c.last.added==2&&c.last.jobs[0].selected.candidate_index==15&&c.last.jobs[1].selected.candidate_index==15&&
      c.last.jobs[0].assignment.added&&c.last.jobs[1].assignment.added&&!d.evaluation_last.eligible&&!d.queries&&!d.evaluation_batches_attempted);
    else if(generation)CHECK(!c.last.rank&&c.last.eligible==1&&!c.last.added&&c.last.jobs[0].selected.candidate_index==6&&!c.last.jobs[1].eligible&&!d.evaluation_last.eligible&&!d.queries);
    else CHECK(!c.last.eligible&&d.shortlist_applied&&d.shortlist_limit==3&&d.queries==1&&d.evaluation_batches_attempted==1&&d.evaluation_batches_verified==1&&!d.evaluation_batches_completed&&
      d.evaluation_last.eligible==1&&!d.evaluation_last.rank&&d.evaluation_last.jobs[0].selected.candidate_index==6&&!d.evaluation_last.jobs[1].eligible&&d.cost_last[0].attempted&&!d.cost_last[1].attempted);
    for(unsigned row=0;row<2;++row)CHECK(!d.evaluated[row]&&!d.negative[row]&&!d.selected_count[row]&&!d.cost_last[row].complete);
    retired(r);copied(r,late);const saved unchanged{cursor};const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();chunk rejected{};
    CHECK(!w.collect_merger_auto_chunk(h,12,2,p,cursor,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&unchanged.matches(cursor)&&
      !rejected.work.rounds.initial.snapshot.attempted&&!rejected.work.public_add_attempts&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);
    larch3::object_handle output{};if(late){larch3::resident_merger_publish_report denied{};CHECK(!w.publish_merger("poisoned",h,output,denied,e)&&!output.owner);}
    else REQUIRE(w.publish_merger_prepared("seed",h,output,published,e));
    larch3::resident_merger_retire_report owner{};REQUIRE(w.retire_merger(h,owner,e));CHECK(!owner.released.current_bytes&&frozen.unchanged(*original)&&ac::science(*original,seed()));
    if(!late){const auto* g=w.graph_view(output,e);REQUIRE(g);CHECK(ac::science(*g,seed())&&validate_semantics(*g,{.memory=&scratch},e));}
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-baseline-last-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!ac::ct::emit(g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  for(unsigned i=0;i<3;++i)failed(path,i);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("baseline-LAST guards pass");return failures?1:0;}
