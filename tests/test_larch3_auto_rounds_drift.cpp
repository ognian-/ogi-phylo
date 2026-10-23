#include "automatic_rounds_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace dt=automatic_rounds_drift_test;
namespace {
int failures{};void check(bool good,int line){if(!good){fprintf(stderr,"automatic drift science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
using report_type=larch3::resident_merger_auto_drift_report;
larch3::automatic_round_options normal(uint64_t iterations){larch3::automatic_round_options p{};
  p.selection={.iteration=7,.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
  // Deliberate baseline-only policy: this fixture does not claim default gain.
  p.radii.scoring.parsimony_coefficient=0;p.radii.scoring.novelty_coefficient=0;p.radii.scoring.query_bytes=0;
  p.radii.max_stages=1;p.sample_seed=1979;p.max_iterations=iterations;p.patience=1;
  p.source_bytes=p.initial_tree_bytes=32*mib;return p;
}
larch3::automatic_drift_options drift(bool six=false){larch3::automatic_drift_options p{};p.enabled=true;p.sample_seed=1979;
  p.objective_source_bytes=32*mib;p.walk={3,64,1,2718,six?1u:0u,six?1u:0u};p.fanout={six?3u:8u,64,1};return p;}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);
  if(same)saved.transfer(g,nullptr,same);return same&&saved.live==g.memory->current()&&
    !memcmp(&saved.metrics,&g.metrics,sizeof(saved.metrics))&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof(saved.genomes));}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,larch3::object_handle (&held)[16],error& e){
  larch3::object_handle input{};larch3::resident_merger_begin_report began{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,began,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held[i],e))return false;}return true;
}
enum class family{global,local,blocked,no_next,tiny};
void science(const char* path,family which,storage_backend storage,uint32_t workers,bool checkpoints=false){
  const bool positive=which==family::global,tiny=which==family::tiny,blocked=which==family::blocked,skip=which==family::no_next;
  const uint64_t iterations=positive?4:2,trigger=positive?2:1,start=positive?18:8;
  const uint64_t additions=positive?7:skip?2:blocked||tiny?3:5,inputs=1+additions;
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
    const auto* original=w.graph_view(held[0],e);REQUIRE(original);fitch_test::frozen saved{*original};
    const auto current=main.current(),reserved=w.reserved_bytes();auto p=normal(positive?4:skip?2:3);auto d=drift(!positive);
    d.every_step=checkpoints;if(blocked)d.walk.worsening_budget=0;
    if(tiny){d.walk={1,4,1,2718};d.fanout={2,8,1};}
    report_type r{};REQUIRE(w.collect_merger_auto_rounds(h,start,1,p,d,r,e));const auto& c=r.rounds;
    uint64_t normal_allocations{},normal_copies{},drift_allocations{},drift_copies{},maximum{};
    for(const auto& t:c.iterations){normal_allocations+=t.temporary_allocations;normal_copies+=t.temporary_tracked_copy_bytes;
      if(t.reserved_bytes>maximum)maximum=t.reserved_bytes;}
    for(const auto& t:r.drift){drift_allocations+=t.temporary_allocations;drift_copies+=t.temporary_tracked_copy_bytes;
      if(t.reserved_bytes>maximum)maximum=t.reserved_bytes;}
    const uint64_t normal_limit=reserved+o.controller_bytes+p.source_bytes+p.initial_tree_bytes+o.working_bytes+2*o.output_bytes;
    CHECK(r.caller_report_bytes==sizeof(r)&&c.caller_report_bytes==sizeof(c)&&r.reserved_bytes==normal_limit&&r.reserved_bytes==maximum&&
      c.temporary_allocations==normal_allocations&&c.temporary_tracked_copy_bytes==normal_copies&&
      r.temporary_allocations==normal_allocations+drift_allocations&&r.temporary_tracked_copy_bytes==normal_copies+drift_copies);
    CHECK(c.completed&&c.attempted_iterations==iterations&&c.completed_iterations==iterations&&
      c.public_add_attempts==iterations&&c.baseline_added==iterations&&!c.alternatives_added&&c.completed_stages==iterations&&
      !c.refresh_completed&&r.public_add_attempts==additions&&c.merge.graphs_added==inputs&&!c.merge.add_failures&&
      c.iteration_limit_reached==positive&&c.patience_triggered==!positive&&c.best_observed_objective==(positive?2u:tiny?0u:2u)&&
      c.observed_pre_iteration_objective==(positive?2u:tiny?0u:2u)&&c.idle_iterations==(positive?0u:1u));
    for(uint64_t k=0;k<iterations;++k){const auto& t=c.iterations[k];const uint64_t objective=positive?(k==0?5:k==3?2:4):(tiny?0:2);
      CHECK(t.completed&&t.objective_observed&&t.start==start+k&&t.selection_iteration==7+k&&
        t.observed_pre_iteration_objective==objective&&t.public_add_attempts==1&&t.baseline_added==1&&!t.alternatives_added&&
        t.initial_score[0]==(positive?(k==3?2u:4u):tiny?0u:2u));}
    CHECK(w.object_count()==16&&w.reserved_bytes()==reserved&&main.current()==current&&original->memory==&main&&unchanged(saved,*original)&&
      main.allocation_count()>saved.allocations&&main.tracked_copy_bytes()>=saved.copies);
    if(skip)CHECK(!r.attempted_drifts&&!r.completed_drifts&&!r.escapes&&!r.resumed_iterations&&!r.objective.attempted);
    else{const auto& t=r.drift[trigger];const auto& row=r.last[0];const uint64_t entry=positive?4:tiny?0:2;
      CHECK(r.attempted_drifts==1&&r.completed_drifts==1&&r.escapes==uint64_t(positive)&&r.resumed_iterations==uint64_t(positive)&&
        t.iteration==trigger&&t.start==(positive?24u:12u)&&t.count==1&&t.attempted&&t.walk_completed&&t.completed&&t.entry_observed&&t.post_observed&&
        t.entry_objective==entry&&t.post_objective==(positive?2u:entry)&&t.escaped==positive&&t.resumed==positive&&
        t.best_observed_objective==entry&&t.idle_before==1&&t.idle_after==(positive?0u:1u)&&t.baseline_added==1&&
        t.public_add_attempts==additions-iterations&&r.objective.attempted&&r.objective.completed&&r.objective.snapshot.complete&&
        r.objective.preparation.prepared&&r.objective.preparation.minimum_mutations==t.post_objective&&
        !r.objective.source.current_bytes&&!r.objective.controller.current_bytes&&r.objective.source.limit_bytes==d.objective_source_bytes&&
        r.objective.source.allocations&&t.temporary_allocations>=r.objective.source.allocations+r.objective.controller.allocations&&
        t.temporary_tracked_copy_bytes>=r.objective.source.tracked_copy_bytes+r.objective.controller.tracked_copy_bytes&&
        row.id==t.start&&row.score_known&&row.initial_score==entry&&row.initial_ua_score==uint64_t(!positive&&!tiny)&&
        row.status==sampling_job_status::succeeded&&row.fanout_status==sampling_job_status::succeeded&&row.fanout_problem==errc::none);
      if(positive)CHECK(row.score==3&&!row.ua_score&&row.accepted_steps==1&&row.profitable_commits==1&&!row.worsening_spent&&row.rng_draws==1&&
        row.final_rng_state==2063358137155855696ULL&&row.last.chosen_index==8&&row.last.chosen_ordinal==5&&row.last.src==4&&row.last.dst==7&&
        row.endpoint_added==uint64_t(!checkpoints)&&row.checkpoint_added==uint64_t(checkpoints)&&row.fanout_ranked==1&&row.fanout_added==1&&
        t.endpoint_added==uint64_t(!checkpoints)&&t.checkpoint_added==uint64_t(checkpoints)&&t.alternatives_added==1);
      else if(tiny)CHECK(!row.accepted_steps&&row.no_eligible&&!row.rng_draws&&!row.endpoint_added&&!row.checkpoint_added&&!row.fanout_ranked&&!row.fanout_added);
      else CHECK(row.budget_blocked==blocked&&row.rng_draws==1&&row.final_rng_state==5102300842184318010ULL&&
        row.last.chosen_index==17&&row.last.src==5&&row.last.dst==7&&row.accepted_steps==uint64_t(!blocked)&&row.worsening_spent==uint64_t(!blocked)&&
        row.score==(blocked?2u:3u)&&row.ua_score==1&&row.endpoint_added==uint64_t(!blocked)&&!row.checkpoint_added&&
        row.fanout_ranked==uint64_t(!blocked)&&row.fanout_added==uint64_t(!blocked));
    }
    for(uint64_t k=0;k<4;++k)if(skip||k!=trigger)CHECK(!r.drift[k].attempted&&!r.drift[k].public_add_attempts);
    CHECK(!c.initial_source.current_bytes&&!c.initial_trees[0].current_bytes&&!c.last.last.common.controller.current_bytes&&
      !c.last.last.common.working[0].current_bytes&&!c.last.last.common.assigned[0].current_bytes&&!c.last.last.common.extracted[0].current_bytes);
    for(auto g:held)REQUIRE(w.drop_graph(g,e));larch3::object_handle output{};larch3::resident_merger_prepared_publish_report publication{};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,output,publication,e)&&w.retire_merger(h,retired,e));
    const auto* graph=w.graph_view(output,e);REQUIRE(graph);CHECK(validate_semantics(*graph,{.memory=&scratch},e)&&validate_semantics_dense(*graph,{.memory=&scratch},e));
    if(positive)CHECK(dt::ac::science(*graph,dt::rf::complete())&&c.merge.source_nodes==81&&c.merge.source_edges==75&&
      c.merge.duplicate_nodes==55&&c.merge.duplicate_edges==44);
    else{dt::cp::union_model expected{};
      if(!skip&&!tiny)REQUIRE(dt::local_only(expected,blocked));
      else{dt::wt::model m{};REQUIRE(dt::literal_tree(tiny?weighted_radii_test::tiny():dt::six(),m));
        for(uint64_t i=0;i<inputs;++i)REQUIRE(expected.add(m,!tiny));}
      CHECK(expected.matches(*graph)&&c.merge.source_nodes==expected.source_nodes&&c.merge.source_edges==expected.source_edges&&
        c.merge.duplicate_nodes==expected.source_nodes-inputs-(expected.nodes-1)&&c.merge.duplicate_edges==expected.source_edges-expected.edges);
    }
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){CHECK(dt::global_witness());dt::cp::union_model local{},blocked{};CHECK(dt::local_only(local)&&dt::local_only(blocked,true));
  char directory[]="/tmp/ogi-round-drift-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i==0?dt::ac::ct::emit(g,{.memory=&memory},e):dt::fc::emit(i==1?dt::six():weighted_radii_test::tiny(),g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  science(paths[0],family::global,storage_backend::chain,1);science(paths[0],family::global,storage_backend::cdra,4);
  science(paths[0],family::global,storage_backend::cdra,4,true);
  science(paths[1],family::local,storage_backend::chain,1);science(paths[1],family::local,storage_backend::cdra,4);
  science(paths[1],family::blocked,storage_backend::chain,1);science(paths[1],family::no_next,storage_backend::chain,1);
  science(paths[2],family::tiny,storage_backend::cdra,4);
  for(const auto* p:paths)CHECK(!unlink(p));CHECK(!rmdir(directory));
  if(!failures)puts("independent objective-gated drift/resume, local-only rejection, exact owned payloads P1P4 and stop/skip science pass");return failures?1:0;}
