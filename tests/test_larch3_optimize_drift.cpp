#include "optimize_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace od=optimize_drift_test;namespace rt=repeated_drift_test;namespace cp=checkpoint_test;namespace wr=weighted_radii_test;
namespace {
int failures{};void check(bool good,int line){if(!good){fprintf(stderr,"scripted drift science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct inventory{larch3::object_handle held[16]{};};
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,merger,r,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return true;}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&saved.live==g.memory->current()&&!memcmp(&saved.metrics,&g.metrics,sizeof(saved.metrics))&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof(saved.genomes));}
larch3::automatic_run_options policy(bool uniform_minimum,bool weighted,bool checkpoints){larch3::automatic_run_options out{};out.total_iterations=3;auto& p=out.rounds;
  p.sample_seed=1979;p.source_bytes=p.initial_tree_bytes=32*mib;p.max_iterations=p.patience=1;
  p.selection={.switch_after=0,.min_leaves=3,.max_leaves=3,.selection_seed=1979,.radius=2,.pair_cap=64};
  p.radii.max_stages=1;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;p.radii.scoring.delta_ceiling=-1;
  if(uniform_minimum)p.sampling_policy=minimum_sampling_policy::full_minimum_trees;auto& d=out.drift;d.enabled=true;d.every_step=checkpoints;d.sample_seed=1979;d.objective_source_bytes=32*mib;
  d.walk={2,64,1,1979,0,0};d.walk.selection=weighted?radius_spr_walk_selection::random_weighted:radius_spr_walk_selection::random_uniform;
  d.walk.initial_temperature=1;d.walk.cooling_rate=.5;d.fanout.pair_cap=64;d.fanout.max_moves=1;d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;return out;}
void submit(larch3::workspace& w,memory_budget& parse,unsigned workers,const char* command,uint64_t commands,error& e,const char* suffix=nullptr){
  larch3::command_frontend front{parse};larch3::dispatch_result r{};REQUIRE(front.begin(text(command),e));if(suffix){CHECK(front.refine(workers,e)==larch3::parse_status::need_input);REQUIRE(front.append(text(suffix),e));}
  REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,r,e));CHECK(r.committed_commands==commands);
  REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,r,e));CHECK(r.committed_commands==commands);
}
void configuration(const larch3::resident_merger_optimize_status_report& r,const larch3::automatic_run_options& p,unsigned workers){const auto& a=r.state.operation;const auto& d=a.drift;
  CHECK(r.initialized&&!r.stale&&r.ready&&r.usable&&r.state.count==1&&r.state.start==13&&a.total_iterations==3&&a.rounds.sample_seed==1979&&a.rounds.source_bytes==32*mib&&
    a.rounds.selection.switch_after==0&&a.rounds.selection.min_leaves==3&&a.rounds.selection.max_leaves==3&&a.rounds.radii.scoring.scan_lanes==workers&&
    a.rounds.radii.scoring.parsimony_coefficient==1&&!a.rounds.radii.scoring.novelty_coefficient&&a.rounds.radii.scoring.delta_ceiling==-1&&a.rounds.sampling_policy==p.rounds.sampling_policy&&
    d.enabled&&d.every_step==p.drift.every_step&&d.max_attempts==1&&d.sample_seed==1979&&d.objective_source_bytes==32*mib&&d.walk.radius==2&&d.walk.pair_cap==64&&d.walk.max_steps==1&&
    d.walk.move_seed==1979&&!d.walk.accept_threshold&&!d.walk.worsening_budget&&d.walk.selection==p.drift.walk.selection&&d.walk.initial_temperature==1&&d.walk.cooling_rate==.5&&
    d.fanout.max_moves==1&&d.fanout.pair_cap==64&&d.fanout_radius==larch3::fanout_radius_policy::endpoint_depth);
}
void positive(const char* path,const char* saved,storage_backend backing,unsigned workers,bool scripted,bool counted,bool weighted,bool checkpoints){
  cp::union_model expected{};REQUIRE(od::escaped(expected));memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));const auto* source=w.graph_view(held.held[0],e);REQUIRE(source&&source->memory==&main);
    fitch_test::frozen frozen{*source};const auto current=main.current();auto p=policy(counted,weighted,checkpoints);larch3::resident_merger_auto_chunk_report first{},escape{},resume{};
    if(scripted){char command[1024]{};snprintf(command,sizeof command,"const unit=1048576;merger_optimize_drift_begin(builder,1900+79,10+3,3,sampling(%s,32*unit",counted?"minimum_uniform":"minimum");
      char suffix[512]{};snprintf(suffix,sizeof suffix,",2*16*unit),rounds(3,1,1,8*8,3),drift(%s,%s,1,0,0,2*500,5*100000,1));",weighted?"weighted":"uniform",checkpoints?"checkpoints":"final");
      submit(w,parse,workers,command,1,e,suffix);
    }else REQUIRE(w.begin_merger_automatic(merger,13,p,first,e));
    larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(merger,status,e));configuration(status,p,workers);
    CHECK(status.state.progress.next_iteration==1&&!status.state.progress.terminal&&!status.state.progress.pending_resume&&status.state.progress.best_observed_objective==5&&!status.state.progress.idle_iterations&&
      status.status.nodes==13&&status.status.edges==17&&w.object_count()==16);
    if(scripted)submit(w,parse,workers,"merger_optimize_step(builder,1);",1,e);else REQUIRE(w.step_merger_automatic(merger,1,escape,e));
    REQUIRE(w.inspect_merger_automatic(merger,status,e));CHECK(status.state.progress.next_iteration==2&&status.state.progress.pending_resume&&!status.state.progress.terminal&&
      status.state.progress.best_observed_objective==5&&!status.state.progress.idle_iterations&&status.state.progress.public_add_attempts==5&&status.status.nodes==19&&status.status.edges==33);
    if(!scripted){const auto& t=escape.work.attempts[0][0];const auto& row=escape.work.last[0];CHECK(first.completed&&first.work.rounds.observed_pre_iteration_objective==5&&first.work.rounds.initial.rows[0].score==4&&
      escape.completed&&escape.first_iteration==1&&escape.work.attempted_drifts==1&&escape.work.completed_drifts==1&&escape.work.escapes==1&&!escape.work.resumed_iterations&&
      t.iteration==1&&t.start==17&&t.entry_objective==5&&t.post_objective==2&&t.escaped&&!t.resumed&&t.source_nodes==13&&t.source_edges==17&&t.source_mutations==14&&t.post_nodes==19&&t.post_edges==33&&t.post_mutations==21&&
      row.id==17&&row.initial_score==4&&row.score==4&&row.accepted_steps==1&&row.neutral_commits==1&&!row.worsening_spent&&row.rng_draws==1&&row.final_rng_state==13472683869518630433ULL&&
      row.last.chosen_index==2&&row.last.chosen_ordinal==1&&row.last.src==2&&row.last.dst==5&&row.fanout_effective_radius==8&&row.fanout_added==1&&
      row.endpoint_added==uint64_t(!checkpoints)&&row.checkpoint_added==uint64_t(checkpoints)&&row.last.temperature==(weighted?1.:0.)&&row.last.cooling_step==0);
    }
    if(scripted){submit(w,parse,workers,"merger_optimize_status(builder);",0,e);submit(w,parse,workers,"merger_optimize_step(builder,2-1);",1,e);}
    else REQUIRE(w.step_merger_automatic(merger,1,resume,e));REQUIRE(w.inspect_merger_automatic(merger,status,e));
    CHECK(status.state.progress.next_iteration==3&&status.state.progress.terminal&&status.state.progress.iteration_limit_reached&&!status.state.progress.pending_resume&&
      status.state.progress.best_observed_objective==2&&!status.state.progress.idle_iterations&&status.state.progress.public_add_attempts==6&&unchanged(frozen,*source)&&main.current()==current);
    if(!scripted)CHECK(resume.resumed_previous&&!resume.work.attempted_drifts&&!resume.work.resumed_iterations&&resume.work.rounds.iterations[0].iteration==2&&
      resume.work.rounds.iterations[0].start==15&&resume.work.rounds.observed_pre_iteration_objective==2&&resume.work.rounds.initial.rows[0].score==2&&!escape.work.attempts[0][0].resumed);
    for(auto h:held.held)REQUIRE(w.drop_graph(h,e));larch3::object_handle output{};larch3::resident_merger_prepared_publish_report publication{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("owned",merger,output,publication,e)&&w.retire_merger(merger,retired,e));const auto* g=w.graph_view(output,e);REQUIRE(g);
    CHECK(expected.matches(*g)&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));
    CHECK(publication.common.merge.graphs_added==4&&publication.common.merge.source_nodes==41&&publication.common.merge.source_edges==39&&
      publication.common.merge.fragment_calls==3&&publication.common.merge.fragment_local_nodes==15&&publication.common.merge.fragment_internal_edges==12&&publication.common.merge.fragment_context_attachments==3);
    // Public history counts complete real-node occurrences + fragment locals;
    // individual merge_node source_count is not part of graph's public wire.
    CHECK(publication.common.merge.duplicate_nodes==34&&publication.common.merge.duplicate_edges==21&&
      41-4+15-(g->nodes.size()-1)==34&&39+12+3-g->edges.size()==21);
    char command[1200]{};snprintf(command,sizeof command,"save(owned,\"%s\");load(restored,\"%s\");",saved,saved);submit(w,parse,workers,command,2,e);larch3::object_handle restored{};
    REQUIRE(w.lookup("restored",restored,e));CHECK(expected.matches(*w.graph_view(restored,e))&&!unlink(saved));
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());
}
void exhausted(const char* path,const char* saved,bool scripted){memory_budget main{64*mib},parse{16*mib},scratch{16*mib},writer{8*mib};error e{};
  auto o=larch3_test::options(storage_backend::chain,4);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));auto p=policy(false,true,true);
    p.rounds.selection.switch_after=__UINT64_MAX__;p.rounds.selection.min_leaves=larch3::automatic_clade_options{}.min_leaves;p.rounds.selection.max_leaves=larch3::automatic_clade_options{}.max_leaves;p.drift.max_attempts=2;
    larch3::resident_merger_auto_chunk_report first{},last{};
    if(scripted)submit(w,parse,4,"merger_optimize_drift_begin(builder,1979,13,0,sampling(minimum,33554432,33554432),rounds(3,1,1,64,0),drift(weighted,checkpoints,1,0,0,1000,500000,2));",1,e);
    else REQUIRE(w.begin_merger_automatic(merger,13,p,first,e));
    if(scripted)submit(w,parse,4,"merger_optimize_step(builder,1);",1,e);else REQUIRE(w.step_merger_automatic(merger,1,last,e));
    larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(merger,status,e));CHECK(status.state.progress.terminal&&status.state.progress.patience_triggered&&
      !status.state.progress.failed&&!status.state.progress.pending_resume&&status.state.progress.next_iteration==2&&status.state.progress.best_observed_objective==0&&status.state.progress.idle_iterations==1&&status.state.progress.public_add_attempts==6);
    if(!scripted)CHECK(last.completed&&last.run_completed&&last.work.attempted_drifts==2&&last.work.completed_drifts==2&&!last.work.escapes&&last.work.attempt_limit_reached[0]&&
      last.work.attempts[0][0].start==18&&last.work.attempts[0][1].start==19&&last.work.attempts[0][0].entry_objective==0&&last.work.attempts[0][1].post_objective==0&&
      !last.work.last[0].worsening_spent&&!last.work.last[0].score&&last.work.last[0].accepted_steps==1&&last.work.last[0].last.temperature==1&&last.work.last[0].last.cooling_step==0);
    for(auto h:held.held)REQUIRE(w.drop_graph(h,e));larch3::object_handle output{};larch3::resident_merger_prepared_publish_report pub{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("owned",merger,output,pub,e)&&w.retire_merger(merger,retired,e));const auto* g=w.graph_view(output,e);REQUIRE(g);
    CHECK(!g->mutations.size()&&!g->alleles.size()&&pub.common.merge.graphs_added==7&&pub.common.merge.source_nodes==42&&pub.common.merge.source_edges==35);
    for(uint64_t n=0;n<g->nodes.size();++n)CHECK(!g->nodes[n].genome.count);CHECK(validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));REQUIRE(save_native(*g,saved,writer,e));
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());
}
bool same_file(const char* a,const char* b){FILE* left=fopen(a,"rb"),*right=fopen(b,"rb");if(!left||!right){if(left)fclose(left);if(right)fclose(right);return false;}
  bool same=true;for(;;){const int x=fgetc(left),y=fgetc(right);if(x!=y){same=false;break;}if(x==EOF)break;}same=same&&!ferror(left)&&!ferror(right);fclose(left);fclose(right);return same;}
} // namespace
int main(){CHECK(od::literals());char directory[]="/tmp/ogi-optimize-drift-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{},saved[512]{},left[512]{},right[512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?final_context_test::emit(weighted_radii_test::tiny(),g,{.memory=&source},e):all_collect_test::ct::emit(g,{.memory=&source},e))||!save_native(g,paths[i],writer,e))return 1;}
  snprintf(saved,sizeof saved,"%s/owned.pb",directory);for(unsigned flags=0;flags<4;++flags){const bool weighted=flags&1,checkpoints=flags&2;
    const auto storage=weighted?storage_backend::cdra:storage_backend::chain;const auto workers=checkpoints?4u:1u;
    positive(paths[0],saved,storage,workers,false,weighted,weighted,checkpoints);positive(paths[0],saved,storage,workers,true,weighted,weighted,checkpoints);}
  snprintf(left,sizeof left,"%s/typed.pb",directory);snprintf(right,sizeof right,"%s/scripted.pb",directory);exhausted(paths[1],left,false);exhausted(paths[1],right,true);CHECK(same_file(left,right)&&!unlink(left)&&!unlink(right));
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("authored drift policy binding, actual escape/pending resume, exhausted attempts and source-free canonical payloads pass");return failures?1:0;
}
