#include "optimizer_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace os=optimizer_sampling_test;namespace rf=weighted_refresh_test;
namespace {
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"optimizer sampling science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr auto counted=minimum_sampling_policy::full_minimum_trees,local=minimum_sampling_policy::local_edges;
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,larch3::object_handle (&held)[16],error& e){
  larch3::object_handle input{};larch3::resident_merger_begin_report b{};if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,b,e)||!w.drop_graph(input,e))return false;
  for(unsigned n=0;n<16;++n){char name[24]{};snprintf(name,sizeof name,"held%u",n);if(!w.load(name,path,held[n],e))return false;}return true;}
bool unchanged(const fitch_test::frozen& before,const graph& g){bool same=before.count==fitch_test::frozen::size(g);if(same)before.transfer(g,nullptr,same);
  return same&&before.live==g.memory->current()&&!memcmp(&before.metrics,&g.metrics,sizeof(before.metrics))&&!memcmp(&before.genomes,&g.genome_storage.metrics(),sizeof(before.genomes));}
const graph* owned(larch3::workspace& w,larch3::merger_handle h,larch3::object_handle (&held)[16],error& e){
  for(auto g:held)if(!w.drop_graph(g,e))return nullptr;larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
  if(!w.publish_merger_prepared("owned",h,out,p,e)||!w.retire_merger(h,retired,e))return nullptr;return w.graph_view(out,e);}
larch3::automatic_round_options normal(){larch3::automatic_round_options p{};p.selection={.switch_after=100,.min_leaves=2,.max_leaves=8,.radius=2,.pair_cap=64};
  p.radii.scoring.parsimony_coefficient=p.radii.scoring.novelty_coefficient=0;p.radii.scoring.query_bytes=0;p.radii.max_stages=1;
  p.sample_seed=1979;p.max_iterations=3;p.patience=1;p.source_bytes=p.initial_tree_bytes=32*mib;return p;}
void retries(const char* path,storage_backend backing,uint32_t workers,bool full,bool checkpoints){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
    const auto* source=w.graph_view(held[0],e);REQUIRE(source&&source->memory==&main);fitch_test::frozen saved{*source};const auto current=main.current(),held_limits=w.reserved_bytes();
    auto p=normal();if(full)p.sampling_policy=counted;larch3::automatic_drift_options d{};d.enabled=true;d.every_step=checkpoints;d.sample_seed=1979;
    d.objective_source_bytes=32*mib;d.walk={1,64,1,2718,0,0};d.fanout={2,64,1};d.max_attempts=2;
    larch3::resident_merger_auto_drift_report r{};REQUIRE(w.collect_merger_auto_rounds(h,3,1,p,d,r,e));const auto& c=r.rounds;
    CHECK(c.completed_iterations==2&&c.patience_triggered&&!c.iteration_limit_reached&&c.best_observed_objective==0&&c.idle_iterations==1&&
      c.public_add_attempts==2&&c.baseline_added==2&&!c.alternatives_added&&r.attempted_drifts==2&&r.completed_drifts==2&&!r.escapes&&!r.resumed_iterations&&
      r.attempted_per_trigger[1]==2&&r.completed_per_trigger[1]==2&&r.attempt_limit_reached[1]&&r.public_add_attempts==4);
    for(unsigned i=0;i<2;++i){const auto& t=c.iterations[i];CHECK(t.completed&&t.observed_pre_iteration_objective==0&&t.start==3+i&&t.initial_score[0]==0&&
      t.initial_minimum_trees==(full?4u:0u)&&t.initial_count_nodes==(full?13u:0u)&&t.initial_count_edges==(full?44u:0u)&&
      (full?t.initial_count_payload_bytes>=104:!t.initial_count_payload_bytes));}
    CHECK(c.initial.preparation.policy==(full?counted:local)&&c.initial.preparation.minimum_trees==(full?4u:0u)&&c.initial.snapshot.nodes==13&&c.initial.snapshot.edges==22);
    os::mt::tree expected{};REQUIRE(os::oracle(4,full,expected));CHECK(os::mt::observations(c.initial.rows[0].sampling,expected)&&c.initial.rows[0].nodes==expected.node_count);
    for(unsigned a=0;a<2;++a){const auto& t=r.attempts[1][a];CHECK(t.completed&&t.start==8+a&&t.sampling_policy==(full?counted:local)&&
      t.entry_objective==0&&t.post_objective==0&&!t.escaped&&!t.resumed&&t.minimum_trees==(full?4u:0u)&&t.count_nodes==(full?13u:0u)&&
      t.count_edges==(full?44u:0u)&&(full?t.count_payload_bytes>=104:!t.count_payload_bytes)&&t.source_nodes==13&&t.source_edges==22&&
      t.post_nodes==13&&t.post_edges==22&&t.baseline_added==1&&!t.endpoint_added&&!t.checkpoint_added&&!t.alternatives_added&&t.public_add_attempts==1);}
    REQUIRE(os::oracle(9,full,expected));const auto& row=r.last[0];const auto move_state=radius_walk_test::keyed(2718,9);
    CHECK(row.id==9&&row.sample_rng_draws==expected.draws&&row.sample_selection_signature==expected.signature&&row.sample_rng_draws==2&&
      row.initial_rng_state==move_state&&row.final_rng_state==move_state&&!row.rng_draws&&!row.accepted_steps&&row.no_eligible&&!row.worsening_spent);
    CHECK(r.objective.completed&&r.objective.preparation.policy==local&&!r.objective.preparation.minimum_trees&&!r.objective.preparation.count_payload_bytes&&
      !r.objective.preparation.count_nodes&&!r.objective.preparation.count_edges&&r.objective.preparation.minimum_mutations==0);
    CHECK(c.merge.graphs_added==5&&c.merge.source_nodes==(full?45u:43u)&&c.merge.source_edges==(full?50u:48u)&&
      c.merge.duplicate_nodes==(full?28u:26u)&&c.merge.duplicate_edges==(full?28u:26u)&&!c.merge.add_failures);
    uint64_t allocations{},copies{},maximum{};for(const auto& t:c.iterations){allocations+=t.temporary_allocations;copies+=t.temporary_tracked_copy_bytes;if(t.reserved_bytes>maximum)maximum=t.reserved_bytes;}
    for(const auto& ts:r.attempts)for(const auto& t:ts){allocations+=t.temporary_allocations;copies+=t.temporary_tracked_copy_bytes;if(t.reserved_bytes>maximum)maximum=t.reserved_bytes;}
    CHECK(r.temporary_allocations==allocations&&r.temporary_tracked_copy_bytes==copies&&r.reserved_bytes==maximum&&
      r.reserved_bytes==held_limits+o.controller_bytes+p.source_bytes+p.initial_tree_bytes+o.working_bytes+2*o.output_bytes&&
      !c.initial_source.current_bytes&&!c.initial_trees[0].current_bytes&&!c.last.last.common.controller.current_bytes&&!r.objective.source.current_bytes);
    CHECK(w.object_count()==16&&main.current()==current&&w.reserved_bytes()==held_limits&&unchanged(saved,*source)&&main.allocation_count()>saved.allocations&&main.tracked_copy_bytes()>=saved.copies);
    const auto* out=owned(w,h,held,e);REQUIRE(out);CHECK(weighted_radii_test::science(*out,os::model(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());}
void refresh(const char* path,storage_backend backing,uint32_t workers,bool full){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
    auto p=normal();p.max_iterations=1;p.radii.scoring.parsimony_coefficient=1;p.radii.max_stages=3;p.radii.refresh_whole=true;
    p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;if(full)p.sampling_policy=counted;larch3::resident_merger_auto_rounds_report r{};
    REQUIRE(w.collect_merger_auto_rounds(h,12,1,p,r,e));const auto& rounds=r.last;const auto& a=r.initial.preparation;const auto& b=rounds.last_refresh.preparation;
    CHECK(r.completed_iterations==1&&r.iteration_limit_reached&&r.observed_pre_iteration_objective==5&&r.iterations[0].initial_score[0]==4&&
      r.initial.rows[0].sampling.selected_mutations==5&&!r.initial.rows[0].sampling.rng_draws&&a.minimum_mutations==5&&
      a.policy==(full?counted:local)&&a.minimum_trees==uint64_t(full)&&r.iterations[0].initial_minimum_trees==uint64_t(full)&&
      (full?a.count_payload_bytes>=88:!a.count_payload_bytes)&&a.count_nodes==(full?10u:0u));
    CHECK(rounds.refresh_completed==2&&rounds.completed_stages==3&&rounds.public_add_attempts==5&&rounds.baseline_added==3&&rounds.alternatives_added==2&&
      rounds.source_generation[0]==2&&rounds.working_initializations[0]==3&&rounds.temporary_initializations[0]==2&&
      b.policy==(full?counted:local)&&b.minimum_mutations==2&&b.minimum_trees==uint64_t(full)&&b.source_nodes==19&&b.source_edges==31&&
      b.count_nodes==(full?10u:0u)&&(full?b.count_payload_bytes>=152:!b.count_payload_bytes));
    const auto& row=rounds.last_refresh.rows[0];CHECK(row.id==14&&row.generation==2&&row.score==2&&row.sampling.selected_mutations==2&&!row.sampling.rng_draws&&
      rounds.last.common.phase.jobs[0].search.baseline_score==2&&!r.initial_source.current_bytes&&!r.initial_trees[0].current_bytes&&
      !rounds.refresh_source.current_bytes&&!rounds.last.common.controller.current_bytes&&!rounds.last.common.working[0].current_bytes);
    CHECK(r.merge.graphs_added==6&&r.merge.source_nodes==61&&r.merge.source_edges==57&&r.merge.duplicate_nodes==37&&r.merge.duplicate_edges==26);
    const auto* out=owned(w,h,held,e);REQUIRE(out);CHECK(all_collect_test::science(*out,rf::complete())&&validate_semantics(*out,{.memory=&scratch},e)&&validate_semantics_dense(*out,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){CHECK(os::literals());char directory[]="/tmp/ogi-optimizer-policy-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?all_collect_test::ct::emit(g,{.memory=&memory},e):os::fc::emit(os::model(),g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  for(unsigned policy=0;policy<2;++policy){retries(paths[0],storage_backend::chain,1,policy,false);retries(paths[0],storage_backend::cdra,4,policy,false);
    retries(paths[0],storage_backend::cdra,4,policy,true);refresh(paths[1],storage_backend::chain,1,policy);refresh(paths[1],storage_backend::cdra,4,policy);}
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("independent canonical full/local sampling through ordinary, refresh and fresh drift generations, source-free optimizer science P1P4 passed");return failures?1:0;}
