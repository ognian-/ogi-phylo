#include "automatic_repeated_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace dt=automatic_rounds_drift_test;namespace rt=repeated_drift_test;
namespace cp=checkpoint_test;namespace wt=radius_walk_test;namespace ac=all_collect_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr auto only=larch3::automatic_drift_mode::walk_only;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"walk-only drift science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct inventory{larch3::object_handle held[16]{};};
fc::model tiny(){auto out=weighted_radii_test::tiny();for(uint64_t n=1;n<out.nodes;++n)out.state[n][0]=1;return out;}
larch3::workspace_options options(unsigned workers,bool indexed=false){auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);o.aggregate_bytes=2048*mib;
  if(indexed)o.radius_scoring=working_fitch_scoring::affected_ancestors;return o;}
larch3::automatic_round_options normal(uint64_t iterations){larch3::automatic_round_options p{};
  p.selection={.iteration=7,.switch_after=100,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};
  p.radii.scoring.parsimony_coefficient=p.radii.scoring.novelty_coefficient=0;p.radii.scoring.query_bytes=0;
  p.radii.max_stages=1;p.sample_seed=1979;p.max_iterations=iterations;p.patience=1;p.source_bytes=p.initial_tree_bytes=32*mib;return p;}
larch3::automatic_drift_options drift(bool checkpoints,bool blocked=false,bool no_eligible=false){larch3::automatic_drift_options d{};
  d.enabled=true;d.mode=only;d.every_step=checkpoints;d.sample_seed=1979;d.objective_source_bytes=32*mib;
  d.walk=no_eligible?radius_spr_walk_options{1,4,3,2718}:blocked?radius_spr_walk_options{3,64,1,2718,1,0}:radius_spr_walk_options{2,8,3,2718};
  d.fanout={2,8,1};return d;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,inventory& held,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report b{};
  if(!w.load("input",path,g,e)||!w.begin_merger("builder",g,merger,b,e)||!w.drop_graph(g,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool equal=frozen.count==fitch_test::frozen::size(g);if(equal)frozen.transfer(g,nullptr,equal);
  return equal&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof(frozen.metrics))&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof(frozen.genomes));}
struct expected {
  cp::union_model prefix{},all{};wt::model rows[4]{};cp::step steps[4][3]{};
  uint64_t accepted[4]{},attempted[4]{},rng[4]{},spent[4]{},score[4]{},ua[4]{};
  uint64_t emitted{},entry{},entry_ua{};
  bool initialize(bool six,bool checkpoints,uint64_t id,uint64_t count,const radius_spr_walk_options& walk){
    wt::model initial{};if(!dt::literal_tree(six?dt::six():tiny(),initial))return false;int32_t assigned[wt::capacity][3]{};
    if(!initial.score(entry,entry_ua,assigned)||!prefix.add(initial,six))return false;
    for(uint64_t i=0;i<2*count;++i)if(!prefix.add(initial,six))return false;all=prefix;
    for(uint64_t i=0;i<count;++i){rows[i]=initial;rng[i]=wt::keyed(walk.move_seed,id+i);
      for(uint64_t k=0;k<walk.max_steps;++k){auto& step=steps[i][k];if(!cp::advance(rows[i],rng[i],spent[i],walk,step)||!step.scan.complete)return false;
        ++attempted[i];score[i]=step.score;ua[i]=step.ua;
        if(step.scan.committed){++accepted[i];if(checkpoints){if(!all.add(rows[i],six))return false;++emitted;}}
        if(step.blocked||!step.scan.eligible)break;}
      if(!checkpoints&&accepted[i]){if(!all.add(rows[i],six))return false;++emitted;}}
    return true;
  }
};
void literals(){static_assert(larch3::automatic_drift_options{}.mode==larch3::automatic_drift_mode::walk_fanout);
  expected final{},checkpoints{},blocked{},empty{};const auto walk=drift(false).walk;
  REQUIRE(final.initialize(false,false,12,1,walk)&&checkpoints.initialize(false,true,12,1,walk)&&
    blocked.initialize(true,false,12,1,drift(false,true).walk)&&empty.initialize(false,true,12,1,drift(true,false,true).walk));
  constexpr uint64_t indexes[]{3,1,5},src[]{3,3,5},dst[]{5,4,4};
  for(unsigned k=0;k<3;++k){const auto& s=final.steps[0][k];CHECK(s.scan.chosen==indexes[k]&&s.scan.pairs[s.scan.chosen].src==src[k]&&
      s.scan.pairs[s.scan.chosen].dst==dst[k]&&s.scan.committed&&s.score==1&&s.ua==1);}
  CHECK(final.accepted[0]==3&&final.emitted==1&&final.all.nodes==6&&final.all.edges==5&&final.all.mutations()==1&&
    checkpoints.accepted[0]==3&&checkpoints.emitted==3&&checkpoints.all.nodes==10&&checkpoints.all.edges==15&&checkpoints.all.mutations()==3&&
    !blocked.emitted&&blocked.steps[0][0].blocked&&blocked.steps[0][0].scan.chosen==17&&blocked.rng[0]==5102300842184318010ULL&&
    !empty.emitted&&!empty.steps[0][0].scan.eligible&&!empty.steps[0][0].scan.draws);
  // The third accepted move returns to the original topology. Its four
  // non-UA weights are all1; final-only must retain their actual new minima.
  for(uint64_t e=0;e<final.all.edges;++e){const auto& a=final.all.arcs[e];CHECK(fc::bits(a.weight)==fc::bits(final.all.roles[a.parent].kind==node_kind::ua?-0.0f:1.0f));}
  CHECK(dt::minimum(final.all)==1&&dt::minimum(checkpoints.all)==1&&dt::global_witness());}
void source_free(larch3::workspace& w,larch3::merger_handle merger,const inventory& held,const char* directory,
                 const cp::union_model* expected,const ac::projection* projection,error& e){
  static unsigned sequence{};char saved[600]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,sequence++);
  for(auto h:held.held)REQUIRE(w.drop_graph(h,e));larch3::object_handle g{},restored{};
  larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",merger,g,published,e)&&w.retire_merger(merger,retired,e));CHECK(!retired.released.current_bytes);
  memory_budget writer{8*mib},scratch{16*mib};native_save_metrics encoded{};
  REQUIRE(w.save_graph(g,saved,writer,e,encoded)&&w.load("restored",saved,restored,e)&&w.drop_graph(g,e));const auto* output=w.graph_view(restored,e);REQUIRE(output);
  CHECK((expected?expected->matches(*output):projection&&ac::science(*output,*projection))&&validate_semantics(*output,{.memory=&scratch},e)&&
    validate_semantics_dense(*output,{.memory=&scratch},e)&&encoded.encoded_bytes==encoded.bytes_written&&!writer.current()&&!scratch.current()&&w.object_count()==1&&!unlink(saved));}
void no_fanout(const larch3::resident_auto_drift_row& row){CHECK(!row.fanout_ranked&&!row.fanout_added&&row.fanout_status==sampling_job_status::pending&&
  row.fanout_problem==errc::none&&!row.fanout_problem_offset&&!row.fanout_depth_known&&!row.fanout_endpoint_depth&&!row.fanout_effective_radius);}
void retired(const larch3::resident_merger_auto_drift_report& r,uint64_t count){const auto& c=r.rounds.last.last.common;
  CHECK(!r.rounds.initial_source.current_bytes&&!c.controller.current_bytes&&!r.rounds.last.refresh_source.current_bytes&&
    !r.objective.source.current_bytes&&!r.objective.controller.current_bytes);
  for(uint64_t i=0;i<count;++i)CHECK(!r.rounds.initial_trees[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes);}
void history(const merge_metrics& m,const cp::union_model& expected){CHECK(m.graphs_added==expected.inputs&&m.add_calls==expected.inputs&&m.add_successes==expected.inputs&&!m.add_failures&&
  m.source_nodes==expected.source_nodes&&m.source_edges==expected.source_edges&&m.duplicate_nodes==expected.source_nodes-expected.inputs-(expected.nodes-1)&&m.duplicate_edges==expected.source_edges-expected.edges);}
void ordinary_control(const char* path,const char* directory,uint64_t start,uint64_t count,unsigned workers,const cp::union_model& prefix){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));
    larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(merger,start,count,normal(2),r,e));
    CHECK(r.completed_iterations==2&&r.baseline_added==2*count&&!r.alternatives_added&&r.public_add_attempts==2*count);history(r.merge,prefix);
    source_free(w,merger,held,directory,&prefix,nullptr,e);}CHECK(!main.current());}
void bounded(const char* path,const char* directory,unsigned workers,uint64_t count,bool checkpoints,bool blocked=false,bool no_eligible=false,bool cursor=false,bool indexed=false){
  const uint64_t start=count==1?8u:0u,id=start+4*count;auto d=drift(checkpoints,blocked,no_eligible);expected want{};
  REQUIRE(want.initialize(blocked,checkpoints,id,count,d.walk));
  if(!want.emitted)ordinary_control(path,directory,start,count,workers,want.prefix);
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(workers,indexed)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));
    const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);fitch_test::frozen frozen{*original};const auto current=main.current(),reserve=w.reserved_bytes();
    larch3::resident_merger_auto_drift_report result{};
    if(cursor){larch3::automatic_run_options p{};p.rounds=normal(1);p.drift=d;p.total_iterations=3;larch3::resident_merger_auto_chunk_report first{},last{};
      REQUIRE(w.begin_merger_automatic(merger,start,p,first,e));CHECK(first.after.next_iteration==1&&!first.after.terminal&&!first.work.attempted_drifts);
      larch3::resident_merger_optimize_status_report status{};const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
      REQUIRE(w.inspect_merger_automatic(merger,status,e));CHECK(status.state.operation.drift.mode==only&&status.state.progress.next_iteration==1&&
        main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&main.current()==current);
      REQUIRE(w.step_merger_automatic(merger,1,last,e));CHECK(last.after.next_iteration==2&&last.after.terminal&&last.after.patience_triggered&&
        !last.after.pending_resume&&!last.after.failed&&last.after.public_add_attempts==2+want.emitted&&last.run_completed);
      result=last.work;
    }else REQUIRE(w.collect_merger_auto_rounds(merger,start,count,normal(3),d,result,e));
    const auto trigger=cursor?0u:1u;const auto& trace=result.attempts[trigger][0];const auto& r=result.rounds;
    CHECK(result.operation.mode==only&&r.completed&&r.patience_triggered&&!r.iteration_limit_reached&&r.completed_iterations==(cursor?1u:2u)&&
      r.baseline_added==(cursor?1:2)*count&&!r.alternatives_added&&result.attempted_drifts==1&&result.completed_drifts==1&&!result.escapes&&!result.resumed_iterations&&
      result.public_add_attempts==(cursor?1:2)*count+want.emitted&&trace.iteration==1&&trace.start==id&&trace.count==count&&trace.completed&&trace.walk_completed&&
      trace.entry_observed&&trace.post_observed&&trace.entry_objective==want.entry&&trace.post_objective==want.entry&&!trace.escaped&&!trace.resumed&&
      !trace.baseline_added&&!trace.alternatives_added&&trace.public_add_attempts==want.emitted&&trace.endpoint_added==(checkpoints?0:want.emitted)&&
      trace.checkpoint_added==(checkpoints?want.emitted:0)&&trace.temporary_allocations&&trace.temporary_tracked_copy_bytes&&result.objective.completed);
    for(uint64_t i=0;i<count;++i){const auto& row=result.last[i];const auto& final=want.steps[i][want.attempted[i]-1];
      CHECK(row.id==id+i&&row.status==sampling_job_status::succeeded&&row.problem==errc::none&&row.score_known&&row.initial_score==want.entry&&
        row.initial_ua_score==want.entry_ua&&row.score==want.score[i]&&row.ua_score==want.ua[i]&&row.accepted_steps==want.accepted[i]&&
        row.final_rng_state==want.rng[i]&&row.worsening_spent==want.spent[i]&&row.no_eligible==!final.scan.eligible&&row.budget_blocked==final.blocked&&
        row.endpoint_added==uint64_t(!checkpoints&&want.accepted[i])&&row.checkpoint_added==(checkpoints?want.accepted[i]:0));no_fanout(row);
      CHECK(row.last.scan.index.prepared==indexed);
      if(indexed)CHECK(row.last.scan.index.queries==final.scan.scored&&row.last.scan.index.query_attempts==final.scan.scored&&
        row.last.scan.index.active_nodes==6&&row.last.scan.index.active_sites==1&&row.last.scan.index.mask_bytes);
      if(final.scan.chosen!=wt::none)CHECK(row.last.chosen_index==final.scan.chosen&&row.last.chosen_ordinal==final.scan.ordinal&&
        row.last.src==final.scan.pairs[final.scan.chosen].src&&row.last.dst==final.scan.pairs[final.scan.chosen].dst);}
    history(r.merge,want.all);CHECK(r.status.nodes==want.all.nodes&&r.status.edges==want.all.edges&&w.object_count()==16&&main.current()==current&&
      w.reserved_bytes()==reserve&&unchanged(frozen,*original));retired(result,count);source_free(w,merger,held,directory,&want.all,nullptr,e);
  }CHECK(!main.current());}
void global(const char* path,const char* directory,unsigned workers,bool checkpoints,bool default_mode=false){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));
    auto d=drift(checkpoints);d.walk={3,64,1,2718,0,0};d.fanout={8,64,1};if(default_mode)d.mode=larch3::automatic_drift_mode::walk_fanout;
    larch3::resident_merger_auto_drift_report r{};REQUIRE(w.collect_merger_auto_rounds(merger,18,1,normal(4),d,r,e));const auto& t=r.attempts[2][0];const auto& row=r.last[0];
    const uint64_t additions=default_mode?7:5;CHECK(r.rounds.completed_iterations==4&&r.rounds.iteration_limit_reached&&!r.rounds.patience_triggered&&r.attempted_drifts==1&&
      r.completed_drifts==1&&r.escapes==1&&r.resumed_iterations==1&&r.public_add_attempts==additions&&t.entry_objective==4&&t.post_objective==(default_mode?2u:3u)&&
      t.escaped&&t.resumed&&t.baseline_added==uint64_t(default_mode)&&t.alternatives_added==uint64_t(default_mode)&&t.public_add_attempts==(default_mode?3u:1u)&&
      row.id==24&&row.accepted_steps==1&&row.score==3&&!row.ua_score&&row.last.chosen_index==8&&row.last.src==4&&row.last.dst==7&&
      row.endpoint_added==uint64_t(!checkpoints)&&row.checkpoint_added==uint64_t(checkpoints)&&r.rounds.merge.graphs_added==1+additions&&
      r.rounds.merge.source_nodes==11+10*additions&&r.rounds.merge.source_edges==12+9*additions);
    if(!default_mode)no_fanout(row);else CHECK(row.fanout_ranked==1&&row.fanout_added==1);
    const auto expected=default_mode?weighted_refresh_test::complete():weighted_radii_test::fixed_expected(1);
    CHECK(expected.nodes==(default_mode?19u:17u)&&expected.count==(default_mode?31u:26u)&&expected.mutations==(default_mode?20u:18u));
    retired(r,1);source_free(w,merger,held,directory,nullptr,&expected,e);
  }CHECK(!main.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-walk-only-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i==2?ac::ct::emit(g,{.memory=&memory},e):fc::emit(i?dt::six():tiny(),g,{.memory=&memory},e);
    if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  bounded(paths[0],directory,1,1,false);bounded(paths[0],directory,4,1,true);bounded(paths[0],directory,4,4,false);bounded(paths[0],directory,4,4,true);
  bounded(paths[0],directory,4,4,true,false,true);bounded(paths[1],directory,1,1,false,true);bounded(paths[1],directory,4,1,true,true);
  bounded(paths[0],directory,1,1,false,false,false,true);bounded(paths[0],directory,4,1,true,false,false,true);
  bounded(paths[0],directory,1,1,false,false,false,false,true);
  global(paths[2],directory,1,false);global(paths[2],directory,4,true);global(paths[2],directory,1,false,true);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("accepted-only pure drift, exact final/checkpoint weights, zero-add ordinary controls, native chunks and source-free P1/P4 science pass");return failures?1:0;}
