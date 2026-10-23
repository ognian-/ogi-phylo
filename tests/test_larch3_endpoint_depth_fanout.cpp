#include "endpoint_depth_fanout_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ed=endpoint_depth_test;
namespace {
int failures{};void check(bool good,int line){if(!good){fprintf(stderr,"endpoint depth science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,larch3::object_handle (&held)[16],error& e){
  larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held[i],e))return false;}return true;}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&saved.live==g.memory->current()&&!memcmp(&saved.metrics,&g.metrics,sizeof(saved.metrics))&&
    !memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof(saved.genomes));}
void owned(larch3::workspace& w,larch3::merger_handle h,larch3::object_handle (&held)[16],const ed::cp::union_model& expected,memory_budget& scratch,error& e){
  for(auto g:held)REQUIRE(w.drop_graph(g,e));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,out,pub,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
  CHECK(expected.matches(*g)&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));}
template<class Common> void observe(const Common& c,const larch3::resident_walk_fanout_report& f,const ed::expected& expected,
    uint64_t start,size_t count,larch3::fanout_radius_policy policy,uint32_t workers){
  CHECK(c.completed&&c.baseline_added==count&&f.attempted&&f.completed&&f.radius_policy==policy&&f.ranked_moves==2*count&&f.alternatives_added==2*count&&
    f.search.submitted==count&&f.search.succeeded==count&&f.search.workers_used==(workers<count?workers:count)&&
    c.merge.graphs_added==expected.all.inputs&&c.merge.source_nodes==expected.all.source_nodes&&c.merge.source_edges==expected.all.source_edges&&
    c.merge.duplicate_nodes==expected.all.source_nodes-expected.all.inputs-(expected.all.nodes-1)&&c.merge.duplicate_edges==expected.all.source_edges-expected.all.edges);
  for(size_t i=0;i<count;++i){const auto& row=f.jobs[i];const auto& a=row.search;const auto& s=expected.scans[i];const auto& walk=c.phase.jobs[i].search;const auto& step=expected.steps[i];
    CHECK(row.id==start+i&&row.depth_known==(policy==larch3::fanout_radius_policy::endpoint_depth)&&
      row.endpoint_depth==(row.depth_known?expected.depths[i]:0)&&row.effective_radius==(row.depth_known?expected.radii[i]:8)&&
      a.complete&&!a.incomplete&&a.pairs==s.pairs&&a.scored_pairs==s.valid&&a.profitable_pairs==s.profits&&a.ranked_moves==s.ranked&&
      a.initial_node_slots==31&&a.live_nodes==10&&walk.last.chosen_index==step.scan.chosen&&walk.last.src==step.scan.pairs[step.scan.chosen].src&&
      walk.last.dst==step.scan.pairs[step.scan.chosen].dst&&walk.score==step.score&&walk.ua_score==step.ua&&
      walk.initial_rng_state==step.scan.initial_rng&&walk.final_rng_state==expected.rng[i]&&walk.rng_draws==step.scan.draws&&!walk.worsening_spent&&
      c.phase.jobs[i].working.trial_committed==1&&c.phase.jobs[i].working.trial_rolled_back==20+s.valid+2&&
      c.phase.jobs[i].working.node_slots==expected.rows[i].tree.slots&&c.phase.jobs[i].working.edge_slots==expected.rows[i].tree.edge_slots&&
      !c.working[i].current_bytes&&!c.assigned[i].current_bytes);
    for(unsigned k=0;k<2;++k){const auto& actual=f.rank[k].jobs[i];const auto& rank=s.best[k];CHECK(actual.eligible&&actual.begun&&actual.rolled_back&&
      actual.assignment.verified&&actual.assignment.added&&actual.selected.candidate_index==rank.candidate_index&&actual.selected.src==rank.src&&
      actual.selected.dst==rank.dst&&actual.selected.score==rank.score&&actual.selected.ua_score==rank.ua_score);}}
  CHECK(!c.source_budget.current_bytes&&!c.controller.current_bytes);}
void science(const char* path,uint64_t start,size_t count,storage_backend storage,uint32_t workers,bool checkpoints=false){
  ed::expected expected{};REQUIRE(expected.initialize(start,count));
  for(unsigned mode=0;mode<2;++mode){const auto policy=mode?larch3::fanout_radius_policy::endpoint_depth:larch3::fanout_radius_policy::fixed;
    memory_budget main{64*mib},scratch{16*mib};auto o=larch3_test::options(storage,workers);o.aggregate_bytes=2048*mib;error e{};
    {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
      const auto* source=w.graph_view(held[0],e);REQUIRE(source&&source->memory==&main);fitch_test::frozen saved{*source};
      const auto current=main.current(),reserved=w.reserved_bytes();const radius_spr_walk_options walk{3,64,1,2718,0,0};
      const radius_spr_collect_options fanout{mode?0u:8u,64,2};
      if(checkpoints){larch3::resident_merger_walk_checkpoints_fanout_report r{};
        REQUIRE(w.walk_merger_checkpoints_fanout(h,1979,start,count,walk,fanout,policy,r,e));observe(r.common,r.fanout,expected,start,count,policy,workers);
        CHECK(r.common.attempted_levels==1&&r.common.completed_levels==1&&r.common.checkpoint_added==count&&
          r.common.reserved_bytes==reserved+o.output_bytes+o.controller_bytes+count*(o.working_bytes+o.output_bytes));
        for(size_t i=0;i<count;++i)CHECK(r.common.final[i].rng_state==expected.rng[i]&&!r.common.final[i].worsening_spent&&r.common.final[i].checkpoint_added==1);
      }else{larch3::resident_merger_walk_fanout_report r{};
        REQUIRE(w.walk_merger_fanout(h,1979,start,count,walk,fanout,policy,r,e));observe(r.common,r.fanout,expected,start,count,policy,workers);
        CHECK(r.common.endpoint_added==count&&r.common.reserved_bytes==reserved+o.output_bytes+o.controller_bytes+count*(o.working_bytes+o.output_bytes));}
      CHECK(w.object_count()==16&&w.reserved_bytes()==reserved&&main.current()==current&&unchanged(saved,*source)&&
        main.allocation_count()>saved.allocations&&main.tracked_copy_bytes()>=saved.copies);
      owned(w,h,held,expected.all,scratch,e);
    }CHECK(!main.current()&&!scratch.current());}}
void singleton(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
    larch3::resident_merger_walk_fanout_report r{};REQUIRE(w.walk_merger_fanout(h,1979,8,1,{3,64,1,2718},{__UINT64_MAX__,64,2},
      larch3::fanout_radius_policy::endpoint_depth,r,e));const auto& row=r.fanout.jobs[0];const auto& walk=r.common.phase.jobs[0].search;
    CHECK(row.depth_known&&!row.endpoint_depth&&row.effective_radius==1&&row.search.complete&&!row.search.pairs&&!row.search.ranked_moves&&
      walk.no_eligible&&!walk.rng_draws&&!walk.accepted_steps&&!r.common.endpoint_added&&!r.fanout.alternatives_added);
    ed::rf::named_tree m{};ed::rt::dt::fc::model literal{};literal.nodes=2;literal.name[1]='a';ed::rt::dt::fc::add(literal,0,1,0,-0.0f);
    REQUIRE(ed::rt::dt::literal_tree(literal,m.tree));m.names[1]='a';ed::cp::union_model all{};REQUIRE(ed::rt::add_named(all,m)&&ed::rt::add_named(all,m));
    uint64_t depth{};CHECK(ed::depth(m.tree,depth)&&depth==0&&r.common.merge.graphs_added==2&&r.common.merge.source_nodes==4&&r.common.merge.source_edges==2);
    owned(w,h,held,all,scratch,e);
  }CHECK(!main.current()&&!scratch.current());}
void automatic(const char* path){ed::cp::union_model expected{};REQUIRE(ed::automatic(expected));
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle held[16]{};REQUIRE(open(w,path,h,held,e));
    larch3::automatic_round_options p{};p.selection={.iteration=7,.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
    p.radii.scoring.parsimony_coefficient=p.radii.scoring.novelty_coefficient=0;p.radii.scoring.query_bytes=0;p.radii.max_stages=1;
    p.sample_seed=1979;p.max_iterations=4;p.patience=1;p.source_bytes=p.initial_tree_bytes=32*mib;
    larch3::automatic_drift_options d{};d.enabled=true;d.sample_seed=1979;d.objective_source_bytes=32*mib;d.walk={3,64,1,2718,0,0};d.fanout={0,64,1};
    d.max_attempts=2;d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;larch3::resident_merger_auto_drift_report r{};
    REQUIRE(w.collect_merger_auto_rounds(h,0,1,p,d,r,e));const auto& t=r.attempts[2][0];const auto& row=r.last[0];
    CHECK(r.rounds.completed_iterations==4&&r.rounds.iteration_limit_reached&&r.attempted_drifts==1&&r.completed_drifts==1&&r.escapes==1&&r.resumed_iterations==1&&
      t.start==8&&t.entry_objective==4&&t.post_objective==2&&t.escaped&&t.resumed&&t.post_nodes==19&&t.post_edges==32&&t.post_mutations==20&&
      !r.attempts[2][1].attempted&&!r.attempt_limit_reached[2]&&r.attempted_per_trigger[2]==1&&r.public_add_attempts==7&&
      row.fanout_depth_known&&row.fanout_endpoint_depth==3&&row.fanout_effective_radius==6&&row.id==8&&row.last.chosen_index==1&&
      row.initial_rng_state==8410054490953920788ULL&&row.final_rng_state==1364025236567567657ULL&&row.rng_draws==1&&!row.worsening_spent);
    CHECK(r.rounds.merge.graphs_added==8&&r.rounds.merge.source_nodes==81&&r.rounds.merge.source_edges==75&&
      r.rounds.merge.duplicate_nodes==55&&r.rounds.merge.duplicate_edges==43&&r.rounds.iterations[3].observed_pre_iteration_objective==2);
    owned(w,h,held,expected,scratch,e);
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){ed::expected pure2{},pure4{};ed::cp::union_model automatic_expected{};uint64_t source_depth{};
  CHECK(ed::depth(ed::rf::initial().tree,source_depth)&&source_depth==4&&pure2.initialize(9,2)&&pure4.initialize(8,4)&&ed::automatic(automatic_expected));
  char directory[]="/tmp/ogi-endpoint-depth-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(i){ed::rt::dt::fc::model m{};m.nodes=2;m.name[1]='a';ed::rt::dt::fc::add(m,0,1,0,-0.0f);if(!ed::rt::dt::fc::emit(m,g,{.memory=&memory},e))return 1;}
    else if(!ed::rt::ac::ct::emit(g,{.memory=&memory},e))return 1;if(!save_native(g,paths[i],writer,e))return 1;}
  science(paths[0],9,2,storage_backend::chain,1);science(paths[0],9,2,storage_backend::cdra,4);
  science(paths[0],8,4,storage_backend::chain,1);science(paths[0],8,4,storage_backend::cdra,4);science(paths[0],8,4,storage_backend::cdra,4,true);
  singleton(paths[1]);automatic(paths[0]);for(const auto* p:paths)CHECK(!unlink(p));CHECK(!rmdir(directory));
  if(!failures)puts("independent actual endpoint depths/radii, fixed-fullradius equivalence, heterogeneous P1P4/checkpoints and source-free payload science pass");return failures?1:0;}
