#include "optimizer_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace oa=optimizer_all_test;
namespace wr=weighted_radii_test;
namespace ac=all_collect_test;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"optimizer routing science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct inventory { larch3::object_handle held[16]{}; };
struct observation {
  uint64_t baseline{},alternatives{},adds{},refreshes{},next{},objective{},idle{};
  bool proper{},whole{},terminal{};
};
larch3::workspace_options options(unsigned workers){auto out=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);
  out.aggregate_bytes=2048*mib;out.merge_bytes=32*mib;out.output_bytes=16*mib;out.controller_bytes=16*mib;out.working_bytes=8*mib;return out;}
bool open(larch3::workspace& w,const char* first,const char* second,larch3::merger_handle& merger,inventory& held,error& e){
  larch3::object_handle a{},b{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report add{};
  if(!w.load("input",first,a,e)||!w.begin_merger("builder",a,merger,begin,e))return false;
  if(second&&(!w.load("exterior",second,b,e)||!w.add_merger(merger,b,add,e)||!w.drop_graph(b,e)))return false;
  if(!w.drop_graph(a,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,first,held.held[i],e))return false;}return true;
}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof(frozen.metrics))&&
    !memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof(frozen.genomes));}
larch3::automatic_run_options policy(unsigned workers,bool proper,bool refresh,bool drift){larch3::automatic_run_options out{};auto& p=out.rounds;
  out.total_iterations=proper?3:1;p.sample_seed=1979;p.source_bytes=p.initial_tree_bytes=32*mib;p.max_iterations=1;p.patience=10;
  p.selection.switch_after=proper?1:__UINT64_MAX__;if(proper)p.selection.min_leaves=p.selection.max_leaves=3;
  p.selection.selection_seed=1979;p.selection.radius=2;p.selection.pair_cap=64;
  p.radii.max_stages=2;p.radii.refresh_whole=refresh;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
  p.radii.scoring.parsimony_coefficient=1;p.radii.scoring.novelty_coefficient=0;p.radii.scoring.query_bytes=0;
  p.radii.scoring.delta_ceiling=-1;p.radii.scoring.max_moves=proper?1:0;p.radii.scoring.scan_lanes=workers;p.explicit_scan_lanes=true;
  if(!proper)p.move_policy=larch3::automatic_move_policy::all_profitable;
  if(drift){auto& d=out.drift;d.enabled=true;d.mode=larch3::automatic_drift_mode::walk_only;d.sample_seed=1979;d.objective_source_bytes=32*mib;
    d.walk={2,64,1,1979,0,0};d.walk.initial_temperature=d.walk.cooling_rate=1;d.fanout.pair_cap=64;d.fanout.max_moves=1;d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;}
  return out;
}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,unsigned workers,FILE* output,error& e,uint64_t committed=1){
  larch3::dispatch_result d{};if(!f.begin(text(command),e)||f.refine(workers,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"optimizer routing command %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}
  CHECK(d.committed_commands==committed);return true;
}
bool find(FILE* file,const char* tag,char (&line)[32768]){if(fflush(file)||fseek(file,0,SEEK_SET))return false;const auto size=strlen(tag);
  while(fgets(line,sizeof line,file)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,size)&&line[size]==' ')return true;}return false;}
bool number(const char* line,const char* key,uint64_t expected){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;
  p+=strlen(pattern);if(*p<'0'||*p>'9')return false;char* end{};const auto value=strtoull(p,&end,10);return value==expected&&(!*end||*end==' '||*end=='\n')&&!strstr(end,pattern);}
void routing(const char* line,bool proper,bool refresh){CHECK(number(line,"switch_after",proper?1:__UINT64_MAX__)&&number(line,"min_leaves",proper?3:2)&&
  number(line,"max_leaves",proper?3:__UINT64_MAX__)&&number(line,"refresh_enabled",refresh));}
void state(larch3::workspace& w,larch3::merger_handle merger,bool proper,bool refresh,bool drift,const observation& expected,error& e){
  larch3::resident_merger_optimize_status_report r{};REQUIRE(w.inspect_merger_automatic(merger,r,e));const auto& p=r.state.operation;const auto& progress=r.state.progress;
  CHECK(r.initialized&&!r.stale&&r.ready&&r.usable&&p.rounds.selection.switch_after==(proper?1:__UINT64_MAX__)&&p.rounds.selection.min_leaves==(proper?3u:2u)&&
    p.rounds.selection.max_leaves==(proper?3:__UINT64_MAX__)&&p.rounds.radii.refresh_whole==refresh&&p.drift.enabled==drift&&
    progress.next_iteration==expected.next&&progress.completed_iterations==expected.next&&progress.terminal==expected.terminal&&!progress.failed&&
    progress.objective_observed&&progress.best_observed_objective==expected.objective&&progress.idle_iterations==expected.idle&&!progress.pending_resume);
}
void payload(larch3::workspace& w,larch3::merger_handle merger,const inventory& held,const char* saved,bool proper,const ac::projection* expected,error& e){
  for(auto h:held.held)REQUIRE(w.drop_graph(h,e));larch3::object_handle output{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",merger,output,published,e)&&w.retire_merger(merger,retired,e));const auto* g=w.graph_view(output,e);REQUIRE(g);
  memory_budget scratch{16*mib},writer{8*mib};if(proper)CHECK(g->nodes.size()==9&&g->edges.size()==10&&g->mutations.size()==4&&wr::science(*g,oa::proper_expected(),scratch,e));
  else CHECK(expected&&ac::science(*g,*expected));CHECK(!scratch.current());native_save_metrics metrics{};REQUIRE(w.save_graph(output,saved,writer,e,metrics));CHECK(!writer.current());
}
void compare_files(const char* a,const char* b){memory_budget ma{32*mib},mb{32*mib},scratch{16*mib};error e{};
  {input_source ia,ib;graph ga{},gb{};load_options oa{.memory=&ma},ob{.memory=&mb};REQUIRE(ia.open(a,{},ma,e)&&ib.open(b,{},mb,e)&&
    load_native(ia.view(),oa,ga,e)&&finalize_graph(ga,oa,e)&&load_native(ib.view(),ob,gb,e)&&finalize_graph(gb,ob,e));
    CHECK(validate_semantics(ga,{.memory=&scratch},e)&&validate_semantics_dense(ga,{.memory=&scratch},e)&&validate_semantics(gb,{.memory=&scratch},e)&&
      validate_semantics_dense(gb,{.memory=&scratch},e)&&larch3_test::same_graph(ga,gb));}CHECK(!ma.current()&&!mb.current()&&!scratch.current());
}
void run(const char* first,const char* second,const char* directory,unsigned ordinal,unsigned workers,bool proper,bool refresh,bool drift){
  oa::trajectory oracle{};if(!proper)REQUIRE(oa::ladder(refresh,2,oracle));
  memory_budget typed_memory{64*mib},script_memory{64*mib},parse{16*mib};error e{};observation observed[3]{};char saved[2][512]{};
  for(unsigned i=0;i<2;++i)snprintf(saved[i],sizeof saved[i],"%s/output-%u-%u.pb",directory,ordinal,i);
  const auto config=policy(workers,proper,refresh,drift);const unsigned iterations=proper?3:1;
  {larch3::workspace w{typed_memory,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,first,second,merger,held,e));
    const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);fitch_test::frozen frozen{*original};const auto current=typed_memory.current();
    for(unsigned i=0;i<iterations;++i){larch3::resident_merger_auto_chunk_report r{};REQUIRE(i?w.step_merger_automatic(merger,1,r,e):w.begin_merger_automatic(merger,12,config,r,e));
      const auto& n=r.work.rounds;const auto& common=n.last.last.common;const auto& row=common.rows[0];auto& seen=observed[i];
      seen={n.baseline_added,n.alternatives_added,n.public_add_attempts,n.refresh_completed,r.after.next_iteration,r.after.best_observed_objective,r.after.idle_iterations,row.proper,row.whole,r.after.terminal};
      CHECK(r.admitted&&r.completed&&r.first_iteration==i&&!r.resumed_previous&&r.after.next_iteration==i+1&&r.run_completed==(i+1==iterations)&&
        n.completed_iterations==1&&n.iterations[0].iteration==i&&n.iterations[0].selection_iteration==i&&n.completed_stages==2&&!r.work.attempted_drifts&&
        !r.work.completed_drifts&&!r.work.escapes&&!r.after.pending_resume&&n.initial.rows[0].id==12+i*2);
      if(proper){CHECK(n.initial.rows[0].score==1&&n.initial.rows[0].ua_score==1&&seen.objective==1&&seen.idle==i&&seen.baseline==2&&!seen.alternatives&&!seen.refreshes&&
          row.before_switch==!i&&row.whole==!i&&row.proper==bool(i)&&common.baseline_score[0].score==(i?0u:1u)&&common.baseline_score[0].ua_score==(i?0u:1u));
        if(i)CHECK(row.extracted&&row.validated&&row.boundary_entries==1&&row.selection.selected_node==2&&row.selection.selected_leaves==3&&!row.selection.rng_draws&&
          common.fragment_baselines_added==1&&!common.whole_baselines_added&&!n.last.source_generation[0]&&!n.last.refresh_attempts);
      }else{CHECK(seen.baseline==oracle.baselines&&seen.alternatives==oracle.alternatives&&seen.refreshes==oracle.refreshes&&seen.objective==oracle.pre_objective&&seen.whole&&!seen.proper);
        for(unsigned s=0;s<2;++s){const auto& actual=n.last.stages[s];const auto& want=oracle.stages[s];CHECK(actual.radius==want.radius&&actual.pairs==want.pairs&&actual.scored_pairs==want.valid&&
            actual.alternatives_added==want.profitable&&actual.source_generation[0]==(refresh?s:0));}
        CHECK(n.last.last.common.phase.jobs[0].search.baseline_score==oracle.stages[1].baseline&&n.last.last.common.phase.jobs[0].search.baseline_ua_score==oracle.stages[1].ua);
        if(refresh)CHECK(n.last.last_refresh.complete&&n.last.last_refresh.rows[0].id==13&&n.last.last_refresh.rows[0].assigned&&n.last.last_refresh.rows[0].controlled);
      }
      state(w,merger,proper,refresh,drift,seen,e);CHECK(w.object_count()==16&&typed_memory.current()==current&&unchanged(frozen,*original));}
    payload(w,merger,held,saved[0],proper,proper?nullptr:&oracle.output,e);
  }CHECK(!typed_memory.current());
  {larch3::workspace w{script_memory,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,first,second,merger,held,e));
    const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);fitch_test::frozen frozen{*original};const auto current=script_memory.current();larch3::command_frontend front{parse};
    for(unsigned i=0;i<iterations;++i){char command[2048]{};if(!i)snprintf(command,sizeof command,
        "%s(builder,1979,12,%u,sampling(minimum,33554432,33554432),rounds(%s%u,10,2,64,%u,execution(%u,1,0,0,%srouting(%u,%u)))%s);",
        drift?"merger_optimize_drift_begin":"merger_optimize_begin",proper?3:0,proper?"":"all_profitable,",iterations,proper?3:0,workers,
        drift?"scoring(1,0,0),":"",proper?1:0,unsigned(refresh),drift?",drift(walk_only,uniform,final,1,0,0,1000,1000000,1)":"");
      else strcpy(command,"merger_optimize_step(builder,1);");
      FILE* output=tmpfile();REQUIRE(output&&submit(front,w,command,workers,output,e));char line[32768]{};
      REQUIRE(find(output,i?"merger_optimize_step":drift?"merger_optimize_drift_begin":"merger_optimize_begin",line));const auto& seen=observed[i];routing(line,proper,refresh);
      CHECK(number(line,"first_iteration",i)&&number(line,"completed",1)&&number(line,"baseline_added",seen.baseline)&&number(line,"alternatives_added",seen.alternatives)&&
        number(line,"public_add_attempts",seen.adds)&&number(line,"run_completed",seen.terminal)&&number(line,drift?"normal_last_proper":"last_proper",seen.proper)&&
        number(line,drift?"normal_last_whole":"last_whole",seen.whole)&&number(line,"resumed_previous",0));
      REQUIRE(find(output,"optimizer_iteration",line));CHECK(number(line,"iteration",i)&&number(line,"selection_iteration",i)&&number(line,"pre_objective",seen.objective));
      REQUIRE(find(output,"optimizer_progress",line));routing(line,proper,refresh);CHECK(number(line,"next_iteration",seen.next)&&number(line,"idle_iterations",seen.idle));fclose(output);
      state(w,merger,proper,refresh,drift,seen,e);output=tmpfile();REQUIRE(output&&submit(front,w,"merger_optimize_status(builder);",workers,output,e,0));
      REQUIRE(find(output,"merger_optimize_status",line));routing(line,proper,refresh);fclose(output);
      CHECK(w.object_count()==16&&script_memory.current()==current&&unchanged(frozen,*original));}
    payload(w,merger,held,saved[1],proper,proper?nullptr:&oracle.output,e);
  }CHECK(!script_memory.current()&&!parse.current());compare_files(saved[0],saved[1]);CHECK(!unlink(saved[0])&&!unlink(saved[1]));
}
}
int main(){char directory[]="/tmp/ogi-optimizer-routing-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/input-%u.pb",directory,i);memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    const bool okay=i<2?fc::emit(oa::proper_source(i+1),g,{.memory=&source},e):ac::ct::emit(g,{.memory=&source},e);
    if(!okay||!save_native(g,paths[i],writer,e))return 1;}
  run(paths[0],paths[1],directory,0,1,true,false,false);run(paths[0],paths[1],directory,1,4,true,true,true);
  run(paths[2],nullptr,directory,2,1,false,false,false);run(paths[2],nullptr,directory,3,4,false,true,false);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("saved routing policies, delayed proper boundaries, real refresh toggle and detached scientific outputs pass");return failures?1:0;
}
