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
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"native cost wave guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
void arithmetic(){using larch3::weighted_collect_detail::cost;error e{};int64_t delta=91,combined=92;
  CHECK(cost(6,5,0,-1,0,delta,combined,e)&&delta==-1&&combined==1);
  CHECK(cost(6,5,__UINT64_MAX__,0,0,delta,combined,e)&&delta==-1&&!combined);
  // Actual compiled arithmetic fences, not a claim about a giant graph or an assigned output.
  delta=91;combined=92;CHECK(!cost(uint64_t{1}<<63,0,0,-1,0,delta,combined,e)&&e.code==errc::overflow&&delta==91&&combined==92);
  CHECK(!cost((uint64_t{1}<<63)+1,0,0,0,0,delta,combined,e)&&e.code==errc::overflow&&delta==91&&combined==92);}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
larch3::workspace_options options(bool poison){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=poison?14:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
larch3::automatic_run_options policy(int32_t coefficient){larch3::automatic_run_options p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=0;
  n.explicit_scan_lanes=true;n.explicit_scoring=coefficient>=0;n.source_bytes=n.initial_tree_bytes=16*mib;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;
  n.selection.selection_seed=1979;n.selection.radius=2;n.selection.pair_cap=64;n.radii.max_stages=1;auto& s=n.radii.scoring;s.scan_lanes=1;s.parsimony_coefficient=coefficient;s.novelty_coefficient=0;
  s.delta_ceiling=-1;s.max_moves=6;s.query_bytes=coefficient?__UINT64_MAX__:0;s.evaluation_lanes=4;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
bool read(FILE* f,char* bytes,size_t capacity){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(bytes,1,capacity-1,f);bytes[n]=0;return !ferror(f)&&n<capacity-1;}
void copied(const chunk& r){for(unsigned which=0;which<2;++which){FILE* f=tmpfile();REQUIRE(f);char bytes[131072]{};
    CHECK((which?larch3::write_merger_optimize_chunk_response(f,"copied",true,r):larch3::write_merger_optimize_response(f,"copied",r.work.rounds))&&read(f,bytes,sizeof bytes)&&
      strstr(bytes," last_native_cost_attempted=6")&&strstr(bytes," last_native_cost_completed=6")&&strstr(bytes," last_native_cost_query_attempted=0"));fclose(f);}
  for(unsigned i=0;i<6;++i){auto bad=r;auto& d=bad.work.rounds.last.last;if(i==0)d.native_cost_completed=7;if(i==1)d.native_cost_last.native_pairs=0;
    if(i==2)d.native_cost_last.term.query.attempted=true;if(i==3)++d.native_cost_last.term.cost;if(i==4)d.evaluation_last.eligible=1;if(i==5)d.evaluation_waves.generated=1;
    FILE* f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_chunk_response(f,"copied",true,bad)&&ftell(f)==0);fclose(f);}}
void native(const char* path,int32_t coefficient){const bool selected=coefficient>0;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(selected)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    const auto current=main.current(),held=w.reserved_bytes(),objects=w.object_count();const auto p=policy(coefficient);chunk r{};
    if(!coefficient){auto invalid=p;invalid.rounds.radii.scoring.evaluation_work_bytes=0;const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
      CHECK(!w.begin_merger_automatic(h,12,invalid,r,e)&&!r.admitted&&e.code==errc::resource_limit&&!r.work.rounds.initial.snapshot.attempted&&!r.work.public_add_attempts&&
        main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==held);}
    CHECK(w.begin_merger_automatic(h,12,p,r,e)==!selected&&r.admitted&&r.completed==!selected&&r.after.initialized&&r.after.failed==selected&&r.after.terminal==selected&&
      r.after.next_iteration==uint64_t(!selected)&&r.after.completed_iterations==uint64_t(!selected)&&r.after.attempted_iterations==1&&r.after.objective_observed==!selected&&
      r.after.public_add_attempts==(selected?5u:1u)&&main.current()==current&&w.reserved_bytes()==held&&held==112*mib&&w.object_count()==objects&&frozen.unchanged(*original));
    if(selected)CHECK(e.code==errc::resource_limit);const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& c=d.common;const auto& q=d.evaluation_waves;const auto& s=d.selected_waves;
    const auto& cost=d.native_cost_last;CHECK(n.reserved_bytes==280*mib&&n.baseline_added==uint64_t(!selected)&&n.alternatives_added==(selected?4u:0u)&&n.public_add_attempts==r.after.public_add_attempts&&
      d.evaluation_complete&&!d.captured&&!d.partition_prefix&&d.shortlist_applied&&d.shortlist_limit==6&&d.eligible_candidates[0]==6&&d.shortlisted_candidates[0]==6&&
      d.native_cost_attempted==6&&d.native_cost_completed==6&&d.evaluated[0]==6&&d.negative[0]==(selected?6u:0u)&&d.selected_count[0]==(selected?6u:0u)&&
      !d.queries&&!d.evaluation_batches_attempted&&!d.evaluation_batches_verified&&!d.evaluation_batches_completed&&!d.evaluation_last.eligible&&!d.evaluation_last.batch.started&&
      !cost.row&&cost.source_id==12&&!cost.stage&&!cost.generation&&cost.rank==5&&cost.native_pairs==56&&cost.baseline_score==6&&!cost.baseline_ua_score&&
      cost.recipe.candidate_index==55&&cost.recipe.score==5&&!cost.recipe.ua_score&&cost.term.attempted&&cost.term.complete&&cost.term.negative==selected&&
      cost.term.parsimony_delta==-1&&cost.term.cost==-int64_t(coefficient)&&!cost.term.query.attempted&&cost.problem==errc::none&&
      d.cost_last[0].complete&&d.cost_last[0].cost==cost.term.cost&&!d.cost_last[0].query.attempted);
    CHECK(q.lanes==4&&q.lane_reserved_bytes==80*mib&&!q.attempted&&!q.verified&&!q.completed&&!q.initialized_lanes&&!q.generated&&!q.submitted&&!q.queries&&!q.evaluated&&!q.last_count&&!q.last_batch.started&&
      !q.preparation_attempted&&q.working.owners==(selected?4u:0u)&&q.assigned.owners==(selected?4u:0u)&&q.working.limit_bytes==(selected?16*mib:0u)&&q.assigned.limit_bytes==(selected?64*mib:0u)&&
      !q.working.current_bytes&&!q.assigned.current_bytes&&!s.lane_reserved_bytes&&!s.working.owners&&!s.assigned.owners&&!s.working.allocations&&!s.assigned.allocations&&!s.queries&&!s.evaluated);
    for(unsigned row=0;row<4;++row)CHECK(!d.evaluation_last.jobs[row].eligible&&!q.last[row].initialized&&!q.last[row].replay.begun&&!q.last[row].replay.assignment.attempted&&
      !q.last[row].term.attempted&&!q.last[row].preparation.attempted&&!q.last[row].prepared_add.attempted&&!n.initial_trees[row].current_bytes&&!c.working[row].current_bytes&&
      !c.assigned[row].current_bytes&&!c.extracted[row].current_bytes&&!d.query[row].limit_bytes&&!d.query[row].allocations&&!d.query[row].current_bytes);
    CHECK(!n.initial_source.current_bytes&&!c.controller.current_bytes&&c.phase.jobs[0].search.pairs==56&&c.phase.jobs[0].search.scored_pairs==56&&c.phase.jobs[0].search.ranked_moves==6&&
      c.merge.graphs_added==(selected?5u:2u)&&c.merge.add_calls==(selected?6u:2u)&&c.merge.add_failures==uint64_t(selected)&&c.merge.source_nodes==(selected?54u:20u)&&c.merge.source_edges==(selected?49u:18u)&&
      c.status.phase==(selected?larch3::merger_phase::failed:larch3::merger_phase::ready)&&c.replay_batches_attempted==(selected?2u:0u)&&c.replay_batches_verified==(selected?2u:0u)&&
      c.replay_batches_completed==uint64_t(selected)&&c.baseline[0].attempted==!selected&&c.baseline[0].added==!selected);
    if(selected){CHECK(s.lanes==4&&s.attempted==2&&s.verified==2&&s.completed==1&&s.generated==6&&s.initialized_lanes==6&&s.submitted==6&&s.succeeded==6&&!s.failed&&!s.cancelled&&
        s.preparation_attempted==2&&s.preparation_completed==2&&s.preparation_submitted==6&&s.preparation_succeeded==6&&!s.preparation_failed&&!s.preparation_cancelled&&s.last_count==2&&
        c.last.rank==4&&c.last.eligible==1&&!c.last.added&&c.last.jobs[0].selected.candidate_index==48&&c.last.jobs[0].assignment.add_attempted&&!c.last.jobs[0].assignment.added);
      for(unsigned i=0;i<2;++i){const auto& lane=s.last[i];const auto& a=lane.replay.assignment;CHECK(lane.initialized&&!lane.row&&lane.source_id==12&&lane.rank==4+i&&lane.selected_count==6&&
          lane.replay.selected.candidate_index==48+7*i&&lane.replay.begun&&lane.replay.rolled_back&&a.verified&&a.status==sampling_job_status::succeeded&&a.add_attempted==!i&&!a.added&&
          lane.preparation_status==merge_preparation_status::succeeded&&lane.preparation.prepared&&lane.preparation.scope==merge_preparation_scope::structural&&
          lane.preparation.kind==merge_preparation_kind::complete&&lane.prepared_add.attempted==!i&&!lane.prepared_add.added&&!lane.prepared_fragment.attempted&&!lane.term.attempted);}}
    else CHECK(!s.lanes&&!s.attempted&&!s.generated&&!s.last_count&&!s.preparation_attempted&&!q.working.allocations&&!q.assigned.allocations&&!q.working.peak_upper_bound_bytes&&!q.assigned.peak_upper_bound_bytes);
    copied(r);larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));CHECK(status.initialized&&!status.stale&&status.ready==!selected&&status.usable==!selected);
    if(selected){const saved terminal{status.state};const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();chunk rejected{};
      CHECK(!w.step_merger_automatic(h,1,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);
      REQUIRE(w.inspect_merger_automatic(h,status,e));CHECK(terminal.matches(status.state));}
    larch3::object_handle output{};if(selected){larch3::resident_merger_publish_report denied{};CHECK(!w.publish_merger("poisoned",h,output,denied,e)&&!output.owner);}
    else REQUIRE(w.publish_merger_prepared("baseline",h,output,published,e));larch3::resident_merger_retire_report owner{};REQUIRE(w.retire_merger(h,owner,e));
    CHECK(!owner.released.current_bytes&&frozen.unchanged(*original)&&wr::science(*original,star(),scratch,e,'h'));
    if(!selected){const auto* g=w.graph_view(output,e);REQUIRE(g);CHECK(wr::science(*g,star(),scratch,e,'h'));}copied(r);
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){arithmetic();char directory[]="/tmp/ogi-native-cost-wave-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  native(path,0);native(path,-1);native(path,1);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("native cost wave guards pass");return failures?1:0;}
