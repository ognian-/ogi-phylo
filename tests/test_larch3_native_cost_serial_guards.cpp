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
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"serial native cost guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
fc::model star(bool pair=false){fc::model m{};m.nodes=pair?12:10;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  if(pair){m.state[11][0]=1;fc::add(m,0,10,0,-0.0f);unsigned clade{};
    for(unsigned i=0;i<8;++i){if(i==2){fc::add(m,10,11,clade++,1);++i;}else fc::add(m,10,2+i,clade++,float(i+2));}
    fc::add(m,11,4,0,1);fc::add(m,11,5,1,1);}return m;}
larch3::workspace_options options(bool poison){larch3::workspace_options o{};o.workers=1;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=poison?14:128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
larch3::automatic_run_options policy(unsigned variant){larch3::automatic_run_options p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=0;
  n.source_bytes=n.initial_tree_bytes=16*mib;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;n.selection.selection_seed=1979;
  n.selection.radius=2;n.selection.pair_cap=64;n.radii.max_stages=1;auto& s=n.radii.scoring;s.parsimony_coefficient=variant==1?0:1;s.novelty_coefficient=0;s.delta_ceiling=-1;
  if(variant)s.max_moves=6;s.query_bytes=__UINT64_MAX__;s.evaluation_work_bytes=s.evaluation_output_bytes=__UINT64_MAX__;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
bool read(FILE* f,char* bytes,size_t capacity){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(bytes,1,capacity-1,f);bytes[n]=0;return !ferror(f)&&n<capacity-1;}
void copied(const chunk& r){char bytes[65536]{};for(unsigned which=0;which<2;++which){FILE* f=tmpfile();REQUIRE(f);
    CHECK((which?larch3::write_merger_optimize_chunk_response(f,"copied",true,r):larch3::write_merger_optimize_response(f,"copied",r.work.rounds))&&read(f,bytes,sizeof bytes)&&
      strstr(bytes,r.operation.rounds.radii.scoring.max_moves==1?" last_native_cost_attempted=1":" last_native_cost_attempted=6")&&
      strstr(bytes," last_native_cost_query_attempted=0")&&!strstr(bytes,"last_candidate_wave_")&&!strstr(bytes,"explicit_scoring="));fclose(f);}
  for(unsigned i=0;i<5;++i){auto bad=r;auto& d=bad.work.rounds.last.last;
    if(i==0)++d.native_cost_completed;if(i==1)++d.native_cost_last.term.cost;if(i==2)d.native_cost_last.term.query.attempted=true;
    if(i==3)d.evaluation_last.jobs[0].eligible=true;if(i==4)d.native_cost_last.source_id=13;
    FILE* f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_response(f,"copied",bad.work.rounds)&&ftell(f)==0);fclose(f);
    f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_chunk_response(f,"copied",true,bad)&&ftell(f)==0);fclose(f);}}
void serial(const char* path,unsigned variant){const bool first=variant==0,zero=variant==1,poison=variant==2;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options(poison)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};
    const auto current=main.current(),held=w.reserved_bytes(),objects=w.object_count();const auto p=policy(variant);chunk r{};
    CHECK(w.begin_merger_automatic(h,12,p,r,e)==!poison&&r.admitted&&r.completed==!poison&&r.after.initialized&&r.after.failed==poison&&r.after.terminal==poison&&
      r.after.next_iteration==uint64_t(!poison)&&r.after.completed_iterations==uint64_t(!poison)&&r.after.attempted_iterations==1&&r.after.objective_observed==!poison&&
      r.after.public_add_attempts==(first?2u:zero?1u:5u)&&main.current()==current&&w.reserved_bytes()==held&&held==112*mib&&w.object_count()==objects&&frozen.unchanged(*original));
    if(poison)CHECK(e.code==errc::resource_limit);const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& c=d.common;const auto& cost=d.native_cost_last;
    const uint64_t decisions=first?1:6,replays=first?1:zero?0:5;
    CHECK(!r.operation.rounds.explicit_scan_lanes&&!r.operation.rounds.explicit_scoring&&r.operation.rounds.radii.scoring.evaluation_lanes==1&&n.reserved_bytes==200*mib&&
      n.baseline_added==uint64_t(!poison)&&n.alternatives_added==(first?1u:zero?0u:4u)&&n.public_add_attempts==r.after.public_add_attempts&&d.evaluation_complete&&!d.captured&&!d.partition_prefix&&
      d.shortlist_applied&&d.shortlist_limit==decisions&&d.eligible_candidates[0]==6&&d.shortlisted_candidates[0]==decisions&&d.native_cost_attempted==decisions&&d.native_cost_completed==decisions&&
      d.evaluated[0]==decisions&&d.negative[0]==(zero?0u:decisions)&&d.selected_count[0]==(zero?0u:decisions)&&!d.queries&&!d.evaluation_batches_attempted&&!d.evaluation_batches_verified&&
      !d.evaluation_batches_completed&&!d.evaluation_last.eligible&&!d.evaluation_last.batch.started&&!cost.row&&cost.source_id==12&&!cost.stage&&!cost.generation&&cost.rank==decisions-1&&
      cost.native_pairs==56&&cost.baseline_score==6&&!cost.baseline_ua_score&&cost.recipe.candidate_index==(first?16u:55u)&&cost.recipe.score==5&&!cost.recipe.ua_score&&
      cost.term.attempted&&cost.term.complete&&cost.term.negative==!zero&&cost.term.parsimony_delta==-1&&cost.term.cost==(zero?0:-1)&&!cost.term.query.attempted&&cost.problem==errc::none);
    CHECK(c.phase.jobs[0].search.pairs==56&&c.phase.jobs[0].search.scored_pairs==56&&c.phase.jobs[0].search.ranked_moves==6&&
      c.phase.jobs[0].working.trial_started==56+replays&&c.phase.jobs[0].working.trial_rolled_back==56+replays&&!c.phase.jobs[0].working.trial_committed&&
      c.merge.graphs_added==(first?3u:zero?2u:5u)&&c.merge.add_calls==(first?3u:zero?2u:6u)&&c.merge.add_failures==uint64_t(poison)&&
      c.merge.source_nodes==(first?31u:zero?20u:54u)&&c.merge.source_edges==(first?28u:zero?18u:49u)&&c.replay_batches_attempted==replays&&c.replay_batches_verified==replays&&
      c.replay_batches_completed==(first?1u:zero?0u:4u)&&c.baseline[0].attempted==!poison&&c.baseline[0].added==!poison&&
      c.status.phase==(poison?larch3::merger_phase::failed:larch3::merger_phase::ready));
    if(!zero)CHECK(c.last.rank==(first?0u:4u)&&c.last.eligible==1&&c.last.added==uint64_t(first)&&c.last.jobs[0].selected.candidate_index==(first?16u:48u)&&
      c.last.jobs[0].begun&&c.last.jobs[0].rolled_back&&c.last.jobs[0].assignment.verified&&c.last.jobs[0].assignment.status==sampling_job_status::succeeded&&
      c.last.jobs[0].assignment.add_attempted&&c.last.jobs[0].assignment.added==first&&c.last.batch.submitted==1&&c.last.batch.succeeded==1);
    else CHECK(!c.last.eligible);
    const larch3::resident_parallel_evaluation_report* banks[]{&d.evaluation_waves,&d.selected_waves};for(const auto* waves:banks)CHECK(!waves->lanes&&!waves->lane_reserved_bytes&&!waves->attempted&&!waves->verified&&!waves->completed&&!waves->generated&&
      !waves->last_count&&!waves->working.owners&&!waves->assigned.owners&&!waves->working.allocations&&!waves->assigned.allocations&&!waves->preparation_attempted);
    for(unsigned row=0;row<4;++row)CHECK(!d.evaluation_last.jobs[row].eligible&&!d.evaluation_last.jobs[row].assignment.attempted&&!n.initial_trees[row].current_bytes&&
      !c.working[row].current_bytes&&!c.assigned[row].current_bytes&&!c.extracted[row].current_bytes&&!d.query[row].limit_bytes&&!d.query[row].allocations&&!d.query[row].current_bytes);
    CHECK(!n.initial_source.current_bytes&&!c.controller.current_bytes);copied(r);larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));
    CHECK(status.initialized&&!status.stale&&status.ready==!poison&&status.usable==!poison&&status.current_revision==status.state.progress.mutation_revision);
    if(poison){const saved terminal{status.state};const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();chunk rejected{};
      CHECK(!w.step_merger_automatic(h,1,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);
      REQUIRE(w.inspect_merger_automatic(h,status,e));CHECK(terminal.matches(status.state));}
    larch3::object_handle output{};if(poison){larch3::resident_merger_publish_report denied{};CHECK(!w.publish_merger("poisoned",h,output,denied,e)&&!output.owner);}
    else REQUIRE(w.publish_merger_prepared("output",h,output,published,e));larch3::resident_merger_retire_report owner{};REQUIRE(w.retire_merger(h,owner,e));
    CHECK(!owner.released.current_bytes&&frozen.unchanged(*original)&&wr::science(*original,star(),scratch,e,'h'));
    if(!poison){const auto* g=w.graph_view(output,e);REQUIRE(g);CHECK(wr::science(*g,star(first),scratch,e,'h'));}copied(r);
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-native-cost-serial-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  for(unsigned variant=0;variant<3;++variant)serial(path,variant);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("serial/default native cost guards pass");return failures?1:0;}
