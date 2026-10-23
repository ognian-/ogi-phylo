#include "automatic_repeated_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rt=repeated_drift_test;
namespace {
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"repeated drift science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
enum class family{retry,early,local};
larch3::automatic_round_options normal(bool local){larch3::automatic_round_options p{};
  p.selection={.iteration=7,.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
  p.radii.scoring.parsimony_coefficient=p.radii.scoring.novelty_coefficient=0;p.radii.scoring.query_bytes=0;
  p.radii.max_stages=1;p.sample_seed=1979;p.max_iterations=local?3:4;p.patience=1;p.source_bytes=p.initial_tree_bytes=32*mib;return p;}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);
  if(same)saved.transfer(g,nullptr,same);return same&&saved.live==g.memory->current()&&
    !memcmp(&saved.metrics,&g.metrics,sizeof(saved.metrics))&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof(saved.genomes));}
bool same_trace(const larch3::resident_auto_drift_trace& a,const larch3::resident_auto_drift_trace& b){
  return a.attempted==b.attempted&&a.completed==b.completed&&a.attempt==b.attempt&&a.start==b.start&&a.resumed==b.resumed&&
    a.entry_objective==b.entry_objective&&a.post_objective==b.post_objective&&a.public_add_attempts==b.public_add_attempts&&
    a.temporary_allocations==b.temporary_allocations&&a.temporary_tracked_copy_bytes==b.temporary_tracked_copy_bytes&&a.total_ns==b.total_ns&&
    a.source_nodes==b.source_nodes&&a.source_edges==b.source_edges&&a.post_nodes==b.post_nodes&&a.post_edges==b.post_edges;}
void science(const char* path,family mode,uint64_t attempts,storage_backend storage,uint32_t workers,bool checkpoints=false){
  const bool local=mode==family::local,retry=mode==family::retry;const uint64_t trigger=local?1:2,entered=mode==family::early?1:2;
  const uint64_t start=local?7:retry?0:attempts==1?18:12,iterations=local?2:4;
  rt::cp::union_model expected{};REQUIRE(local?rt::local(expected):retry?rt::repeated(expected):rt::early(expected));
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::object_handle input{},held[16]{};larch3::merger_handle h{};larch3::resident_merger_begin_report began{};
    REQUIRE(w.load("input",path,input,e)&&w.begin_merger("builder",input,h,began,e)&&w.drop_graph(input,e));
    for(unsigned n=0;n<16;++n){char name[24]{};snprintf(name,sizeof name,"held%u",n);REQUIRE(w.load(name,path,held[n],e));}
    const auto* original=w.graph_view(held[0],e);REQUIRE(original&&original->memory==&main);fitch_test::frozen saved{*original};
    const auto current=main.current(),reserved=w.reserved_bytes();auto p=normal(local);larch3::automatic_drift_options d{};
    d.enabled=true;d.every_step=checkpoints;d.sample_seed=1979;d.objective_source_bytes=32*mib;
    d.walk={3,64,1,2718,local?1u:0u,local?1u:0u};d.fanout={local?3u:retry?2u:8u,64,1};d.max_attempts=attempts;
    larch3::resident_merger_auto_drift_report r{};REQUIRE(w.collect_merger_auto_rounds(h,start,1,p,d,r,e));const auto& c=r.rounds;
    uint64_t normal_allocations{},normal_copies{},attempt_allocations{},attempt_copies{},maximum{};
    for(const auto& t:c.iterations){normal_allocations+=t.temporary_allocations;normal_copies+=t.temporary_tracked_copy_bytes;if(t.reserved_bytes>maximum)maximum=t.reserved_bytes;}
    for(unsigned i=0;i<4;++i)for(unsigned a=0;a<4;++a){const auto& t=r.attempts[i][a];attempt_allocations+=t.temporary_allocations;
      attempt_copies+=t.temporary_tracked_copy_bytes;if(t.reserved_bytes>maximum)maximum=t.reserved_bytes;
      if(i!=trigger||a>=entered)CHECK(!t.attempted&&!t.public_add_attempts&&!t.temporary_allocations&&!t.temporary_tracked_copy_bytes);}
    const auto normal_limit=reserved+o.controller_bytes+p.source_bytes+p.initial_tree_bytes+o.working_bytes+2*o.output_bytes;
    CHECK(r.caller_report_bytes==sizeof(r)&&c.caller_report_bytes==sizeof(c)&&r.reserved_bytes==normal_limit&&maximum==normal_limit&&
      c.temporary_allocations==normal_allocations&&c.temporary_tracked_copy_bytes==normal_copies&&
      r.temporary_allocations==normal_allocations+attempt_allocations&&r.temporary_tracked_copy_bytes==normal_copies+attempt_copies);
    CHECK(c.completed&&c.attempted_iterations==iterations&&c.completed_iterations==iterations&&c.public_add_attempts==iterations&&
      c.baseline_added==iterations&&!c.alternatives_added&&!c.refresh_completed&&c.completed_stages==iterations&&
      c.patience_triggered==local&&c.iteration_limit_reached==!local&&c.best_observed_objective==2&&c.observed_pre_iteration_objective==2&&
      c.idle_iterations==uint64_t(local)&&r.attempted_drifts==entered&&r.completed_drifts==entered&&r.escapes==uint64_t(!local)&&
      r.resumed_iterations==uint64_t(!local)&&r.public_add_attempts==expected.inputs-1&&c.merge.graphs_added==expected.inputs&&!c.merge.add_failures);
    for(uint64_t i=0;i<iterations;++i){const auto& t=c.iterations[i];const uint64_t objective=local?2:i==0?5:i==3?2:4;
      CHECK(t.completed&&t.objective_observed&&t.start==start+i&&t.selection_iteration==7+i&&t.observed_pre_iteration_objective==objective&&
        t.initial_score[0]==(local?2:i==3?2:4)&&t.public_add_attempts==1&&t.baseline_added==1&&!t.alternatives_added);}
    for(unsigned i=0;i<4;++i)CHECK(r.attempted_per_trigger[i]==(i==trigger?entered:0)&&r.completed_per_trigger[i]==(i==trigger?entered:0)&&
      r.attempt_limit_reached[i]==(local&&i==trigger));
    CHECK(same_trace(r.drift[trigger],r.attempts[trigger][entered-1]));
    for(uint64_t a=0;a<entered;++a){const auto& t=r.attempts[trigger][a];const bool escape=!local&&(!retry||a==1);
      CHECK(t.attempted&&t.walk_completed&&t.completed&&t.entry_observed&&t.post_observed&&t.iteration==trigger&&t.attempt==a&&
        t.count==1&&t.start==start+(local?3:4)+trigger*attempts+a&&t.entry_objective==(local?2u:4u)&&
        t.post_objective==(escape?2u:local?2u:4u)&&t.escaped==escape&&t.resumed==escape&&t.best_observed_objective==(local?2u:4u)&&
        t.idle_before==1&&t.idle_after==uint64_t(!escape)&&t.baseline_added==1&&t.endpoint_added==uint64_t(!checkpoints)&&
        t.checkpoint_added==uint64_t(checkpoints)&&t.alternatives_added==uint64_t(!retry?(!local||!a):a==1)&&
        t.public_add_attempts==2+t.alternatives_added&&t.temporary_allocations&&t.temporary_tracked_copy_bytes);
      const uint64_t source_n=local?(a?15:10):retry?(a?16:14):14,source_e=local?(a?22:9):retry?(a?25:19):19;
      const uint64_t source_m=local?(a?5:2):retry?(a?18:15):15;
      CHECK(t.source_nodes==source_n&&t.source_edges==source_e&&t.source_mutations==source_m&&
        t.post_nodes==(a+1==entered?expected.nodes:local?15:16)&&t.post_edges==(a+1==entered?expected.edges:local?22:25)&&
        t.post_mutations==(a+1==entered?expected.mutations():local?5:18));}
    if(entered==2)CHECK(r.temporary_allocations>normal_allocations+r.drift[trigger].temporary_allocations&&
      r.temporary_tracked_copy_bytes>normal_copies+r.drift[trigger].temporary_tracked_copy_bytes);
    const auto& last=r.last[0];CHECK(last.id==r.attempts[trigger][entered-1].start&&last.score_known&&last.initial_score==(local?2u:4u)&&
      last.score==3&&last.ua_score==(local?2u:0u)&&last.rng_draws==1&&last.accepted_steps==1&&!last.budget_blocked&&
      last.worsening_spent==uint64_t(local)&&last.fanout_ranked==uint64_t(!local)&&last.fanout_added==uint64_t(!local)&&
      last.status==sampling_job_status::succeeded&&last.fanout_status==sampling_job_status::succeeded);
    if(retry)CHECK(last.initial_rng_state==12379907554015786218ULL&&last.final_rng_state==5333878299629433087ULL&&
      last.last.chosen_ordinal==17&&last.last.chosen_index==25&&last.last.src==7&&last.last.dst==5&&last.last.eligible==18);
    else if(local)CHECK(last.initial_rng_state==15902635496106742224ULL&&last.final_rng_state==8856606241720389093ULL&&
      last.last.chosen_ordinal==2&&last.last.chosen_index==3&&last.last.src==2&&last.last.dst==8&&last.last.eligible==36);
    else CHECK(last.initial_rng_state==9109387391542208827ULL&&last.final_rng_state==2063358137155855696ULL&&
      last.last.chosen_ordinal==5&&last.last.chosen_index==8&&last.last.src==4&&last.last.dst==7&&last.last.eligible==20);
    CHECK(r.objective.completed&&r.objective.snapshot.complete&&r.objective.snapshot.nodes==expected.nodes&&
      r.objective.preparation.minimum_mutations==2&&!r.objective.source.current_bytes&&!r.objective.controller.current_bytes&&
      !c.initial_source.current_bytes&&!c.initial_trees[0].current_bytes&&!c.last.last.common.controller.current_bytes&&
      !c.last.last.common.working[0].current_bytes&&!c.last.last.common.assigned[0].current_bytes);
    CHECK(w.object_count()==16&&w.reserved_bytes()==reserved&&main.current()==current&&unchanged(saved,*original)&&
      main.allocation_count()>saved.allocations&&main.tracked_copy_bytes()>=saved.copies);
    CHECK(c.merge.source_nodes==expected.source_nodes&&c.merge.source_edges==expected.source_edges&&
      c.merge.duplicate_nodes==expected.source_nodes-expected.inputs-(expected.nodes-1)&&c.merge.duplicate_edges==expected.source_edges-expected.edges);
    for(auto g:held)REQUIRE(w.drop_graph(g,e));larch3::object_handle output{};larch3::resident_merger_prepared_publish_report published{};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,output,published,e)&&w.retire_merger(h,retired,e));
    const auto* g=w.graph_view(output,e);REQUIRE(g);CHECK(expected.matches(*g)&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){rt::cp::union_model expected{};CHECK(rt::repeated(expected)&&rt::early(expected)&&rt::local(expected));
  char directory[]="/tmp/ogi-repeat-drift-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?rt::dt::fc::emit(rt::dt::six(),g,{.memory=&memory},e):rt::ac::ct::emit(g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  science(paths[0],family::retry,2,storage_backend::chain,1);science(paths[0],family::retry,2,storage_backend::cdra,4);
  science(paths[0],family::retry,2,storage_backend::cdra,4,true);
  science(paths[0],family::early,1,storage_backend::chain,1);science(paths[0],family::early,4,storage_backend::cdra,4);
  science(paths[1],family::local,2,storage_backend::chain,1);science(paths[1],family::local,2,storage_backend::cdra,4);
  for(const auto* p:paths)CHECK(!unlink(p));CHECK(!rmdir(directory));
  if(!failures)puts("independent retained-geometry retry/global escape, A1 compatibility, local-only exhaustion and source-free payloads P1P4 pass");return failures?1:0;}
