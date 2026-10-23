#include "weighted_radii_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"automatic rounds proper assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
fc::model source_model(unsigned exterior){auto m=fc::four();for(unsigned n=1;n<8;++n)m.state[n][0]=1;m.state[1][0]=uint8_t(exterior);return m;}
// CAA and GAA roots share exactly the SAME CAA ABC/AB interior and four leaves.
// Outer rawDP is1; its GAA alternative costs3. Proper ABC has CAA boundary0.
fc::model expected(){fc::model m{};m.nodes=9;for(unsigned n=1;n<9;++n)m.state[n][0]=1;m.state[2][0]=2;
  for(unsigned n=5;n<9;++n)m.name[n]=uint8_t('a'+n-5);
  const fc::arc arcs[]{{0,1,0,11},{0,2,0,11},{1,3,0,-0.0f},{1,8,1,14},{2,3,0,-0.0f},{2,8,1,14},
    {3,4,0,17},{3,7,1,18},{4,5,0,19},{4,6,1,20}};
  for(auto a:arcs)fc::add(m,a.parent,a.child,a.clade,a.weight);return m;}
void run(const char* cpath,const char* gpath,storage_backend storage,uint32_t workers){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=1024*mib;
  o.merge_bytes=32*mib;o.output_bytes=16*mib;o.controller_bytes=16*mib;o.working_bytes=8*mib;
  {larch3::workspace w{main,o};larch3::object_handle c{},g{};larch3::merger_handle merger{};
    larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report add{};
    REQUIRE(w.load("C",cpath,c,e)&&w.load("G",gpath,g,e)&&w.begin_merger("builder",c,merger,begin,e)&&w.add_merger(merger,g,add,e)&&
      w.drop_graph(c,e)&&w.drop_graph(g,e));
    larch3::object_handle held[16]{};for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,cpath,held[i],e));}
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::automatic_round_options p{};
    p.selection.iteration=0;p.selection.switch_after=1;p.selection.min_leaves=p.selection.max_leaves=3;
    p.selection.radius=2;p.selection.pair_cap=16;p.selection.selection_seed=1979;
    p.sample_seed=1979;p.max_iterations=2;p.patience=4;p.source_bytes=p.initial_tree_bytes=16*mib;
    p.radii.max_stages=1;p.radii.scoring.novelty_coefficient=0;p.radii.scoring.query_bytes=__UINT64_MAX__;
    larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(merger,12,1,p,r,e));
    const auto& last=r.last.last.common;const auto& first=r.iterations[0];const auto& second=r.iterations[1];
    CHECK(r.completed&&r.iteration_limit_reached&&!r.patience_triggered&&r.attempted_iterations==2&&r.completed_iterations==2&&
      r.objective_observed&&r.observed_pre_iteration_objective==1&&r.best_observed_objective==1&&r.idle_iterations==1&&
      r.public_add_attempts==2&&r.baseline_added==2&&!r.alternatives_added&&r.completed_stages==2&&!r.refresh_completed&&
      first.completed&&second.completed&&first.start==12&&second.start==13&&first.selection_iteration==0&&second.selection_iteration==1&&
      first.objective_observed&&second.objective_observed&&first.observed_pre_iteration_objective==1&&second.observed_pre_iteration_objective==1&&
      !first.idle_iterations&&second.idle_iterations==1&&first.initial_score[0]==1&&second.initial_score[0]==1&&
      first.initial_ua_score[0]==1&&second.initial_ua_score[0]==1&&first.baseline_added==1&&second.baseline_added==1&&
      r.initial.preparation.minimum_mutations==1&&r.initial.rows[0].id==13&&r.initial.rows[0].sampling.rng_draws==0);
    CHECK(last.operation.iteration==1&&last.rows[0].proper&&!last.rows[0].whole&&!last.rows[0].before_switch&&last.rows[0].validated&&
      last.rows[0].boundary_entries==1&&last.rows[0].selection.selected_node==2&&last.rows[0].selection.selected_leaves==3&&
      !last.rows[0].selection.rng_draws&&last.fragment_baselines_added==1&&!last.whole_baselines_added&&
      !last.baseline_score[0].score&&!last.baseline_score[0].ua_score&&last.phase.jobs[0].working.initial_nodes==6&&
      !last.sources[0].owner&&!last.phase.jobs[0].source.owner&&r.last.source_generation[0]==0&&!r.last.refresh_attempts&&
      r.status.nodes==9&&r.status.edges==10&&r.merge.graphs_added==3&&r.merge.source_nodes==24&&r.merge.source_edges==21&&
      r.merge.fragment_calls==1&&r.merge.fragment_context_attachments==2&&r.merge.duplicate_nodes==18&&r.merge.duplicate_edges==17);
    CHECK(w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved&&r.reserved_bytes==184*mib&&
      first.reserved_bytes==r.reserved_bytes&&second.reserved_bytes==r.reserved_bytes&&r.initial_source.allocations&&
      !r.initial_source.current_bytes&&!r.initial_trees[0].current_bytes&&!last.extracted[0].current_bytes&&
      !last.working[0].current_bytes&&!last.assigned[0].current_bytes&&!last.controller.current_bytes&&!r.last.last.query[0].current_bytes);
    for(auto h:held)REQUIRE(w.drop_graph(h,e));larch3::object_handle output{};larch3::resident_merger_prepared_publish_report publication{};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",merger,output,publication,e)&&w.retire_merger(merger,retired,e));
    const auto* result=w.graph_view(output,e);REQUIRE(result);CHECK(result->mutations.size()==4&&wr::science(*result,expected(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){
  char directory[]="/tmp/ogi-auto-rounds-proper-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(source_model(i+1),g,{.memory=&memory},e)||!save_native(g,paths[i],writer,e))return 1;}
  run(paths[0],paths[1],storage_backend::chain,1);run(paths[0],paths[1],storage_backend::cdra,4);
  CHECK(!unlink(paths[0])&&!unlink(paths[1])&&!rmdir(directory));
  if(!failures)puts("automatic whole-to-proper switching, original rawDP1 vs local0, fixed CAA/GAA exterior, literal9/10/4/full16/owned P1P4 science pass");
  return failures?1:0;
}
