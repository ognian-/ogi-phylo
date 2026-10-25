#include "optimizer_all_fixture.hpp"
#include "automatic_repeated_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace oa=optimizer_all_test;namespace ac=all_collect_test;namespace rf=weighted_refresh_test;
namespace wt=radius_walk_test;namespace cp=checkpoint_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"ALL plus drift science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct oracle {
  ac::projection prefix{},output{};uint64_t pre[4]{},sampled[4]{},fitch[4]{},alternatives[4]{};cp::step drift{};
  uint64_t rng{},spent{};
  bool initialize(){prefix=oa::base();rf::named_tree raw{},tree{};
    for(unsigned iteration=0;iteration<4;++iteration){pre[iteration]=oa::minimum(prefix);
      if(!oa::minimum_tree(prefix,raw)||!rf::canonical_fitch(raw,tree))return false;sampled[iteration]=pre[iteration];
      uint64_t ua{};int32_t assigned[wt::capacity][3]{};if(!tree.tree.score(fitch[iteration],ua,assigned)||ua||!oa::add_tree(tree,prefix))return false;
      wt::pair pairs[wt::pair_capacity]{};size_t count{};if(!tree.tree.enumerate(2,pairs,count))return false;
      for(uint64_t i=0;i<count;++i)if(pairs[i].valid&&pairs[i].score<fitch[iteration]){auto changed=tree;changed.tree.apply(pairs[i].src,pairs[i].dst);
        if(!oa::add_tree(changed,prefix))return false;++alternatives[iteration];}}
    if(!oa::minimum_tree(prefix,raw)||!rf::canonical_fitch(raw,tree))return false;
    output=prefix;rng=wt::keyed(2718,12);if(!cp::advance(tree.tree,rng,spent,{2,64,1,2718,0,0},drift)||!drift.scan.committed)return false;
    return oa::add_tree(tree,output);
  }
};
ac::projection literal(){auto out=oa::refresh_expected();
  // a->c suppresses the old real root. Its new UA bridge has weight+1,
  // unlike the preserved -0 UA edge of the earlier direct R3 witness.
  constexpr ac::arc additions[]{{0,21,1},{21,22,1},{21,15,1},{22,2,1},{22,7,1}};
  for(auto a:additions)out.add(a);out.finish();return out;}
void literals(){oracle expected{};REQUIRE(expected.initialize());constexpr uint64_t pre[]{5,3,2,2},fitch[]{4,3,2,2},alternatives[]{2,2,0,0};
  for(unsigned i=0;i<4;++i)CHECK(expected.pre[i]==pre[i]&&expected.sampled[i]==pre[i]&&expected.fitch[i]==fitch[i]&&expected.alternatives[i]==alternatives[i]);
  CHECK(oa::same(expected.prefix,oa::refresh_expected())&&oa::same(expected.output,literal())&&expected.output.nodes==21&&expected.output.count==36&&expected.output.mutations==21&&
    expected.drift.scan.count==20&&expected.drift.scan.scored==12&&expected.drift.scan.eligible==4&&expected.drift.scan.ordinal==1&&expected.drift.scan.chosen==2&&
    expected.drift.scan.pairs[2].src==2&&expected.drift.scan.pairs[2].dst==5&&expected.drift.score==2&&!expected.drift.ua&&
    expected.drift.scan.initial_rng==12148330096570671141ULL&&expected.rng==5102300842184318010ULL&&!expected.spent&&oa::minimum(expected.output)==2);
  // Both variable sites require a mutation in every tree. The drift adds
  // genuine topology diversity at this lower bound; no escape is expected.
}
struct inventory{larch3::object_handle held[16]{};};
larch3::workspace_options options(unsigned workers){auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report b{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,b,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return w.object_count()==16;}
larch3::automatic_run_options policy(unsigned workers,bool counted,bool ua_free,bool pure){larch3::automatic_run_options p{};p.total_iterations=5;auto& r=p.rounds;
  r.move_policy=larch3::automatic_move_policy::all_profitable;r.sample_seed=2718;r.max_iterations=r.patience=1;r.source_bytes=r.initial_tree_bytes=32*mib;
  r.selection.switch_after=__UINT64_MAX__;r.selection.selection_seed=2718;r.selection.radius=2;r.selection.pair_cap=64;
  r.radii.max_stages=1;r.radii.refresh_whole=true;r.radii.refresh_seed=2718;r.radii.refresh_source_bytes=32*mib;
  r.radii.scoring.delta_ceiling=-1;r.radii.scoring.max_moves=0;r.radii.scoring.query_bytes=0;r.radii.scoring.scan_lanes=workers;
  if(counted)r.sampling_policy=minimum_sampling_policy::full_minimum_trees;if(ua_free)r.root_policy=mutation_record_root_policy::exclude_ua;
  auto& d=p.drift;d.enabled=true;d.sample_seed=2718;d.objective_source_bytes=32*mib;d.walk={2,64,1,2718,0,0};
  d.walk.initial_temperature=d.walk.cooling_rate=1;d.fanout.pair_cap=64;d.fanout.max_moves=1;d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;
  if(pure)d.mode=larch3::automatic_drift_mode::walk_only;return p;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,unsigned workers,FILE* output,error& e,uint64_t count=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(workers,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"ALL/drift command error %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}CHECK(d.committed_commands==count);return true;}
bool find(FILE* f,const char* tag,uint64_t ordinal,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' '&&!ordinal--)return true;}return false;}
const char* value(const char* line,const char* key){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);return p?p+strlen(needle):nullptr;}
bool number(const char* line,const char* key,uint64_t expected){const auto* p=value(line,key);if(!p||*p<'0'||*p>'9')return false;char* end{};const auto actual=strtoull(p,&end,10);
  return actual==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,larch3::command_frontend* front,unsigned workers,const char* directory,error& e){
  static unsigned sequence{};char saved[600]{},command[2048]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,sequence++);
  for(auto g:held.held)REQUIRE(w.drop_graph(g,e));larch3::object_handle restored{};
  if(front){snprintf(command,sizeof command,"merger_publish(owned,builder);merger_retire(builder);save(owned,\"%s\");load(restored,\"%s\");drop(owned);validate(restored);",saved,saved);
    REQUIRE(submit(*front,w,command,workers,nullptr,e,6)&&w.lookup("restored",restored,e));}
  else{larch3::object_handle g{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};memory_budget writer{8*mib};native_save_metrics encoded{};
    REQUIRE(w.publish_merger_prepared("owned",h,g,p,e)&&w.retire_merger(h,retired,e)&&!retired.released.current_bytes&&w.save_graph(g,saved,writer,e,encoded)&&
      w.load("restored",saved,restored,e)&&w.drop_graph(g,e));CHECK(!writer.current()&&encoded.encoded_bytes==encoded.bytes_written);}
  const auto* g=w.graph_view(restored,e);REQUIRE(g);memory_budget scratch{16*mib};CHECK(ac::science(*g,literal())&&validate_semantics(*g,{.memory=&scratch},e)&&
    validate_semantics_dense(*g,{.memory=&scratch},e)&&w.object_count()==1&&!scratch.current()&&!unlink(saved));}
void configuration(const larch3::resident_merger_optimize_status_report& s,unsigned workers,bool counted,bool ua_free,bool pure,uint64_t next){
  const auto& p=s.state.operation;CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.state.start==4&&s.state.count==1&&p.total_iterations==5&&
    p.rounds.move_policy==larch3::automatic_move_policy::all_profitable&&p.rounds.radii.scoring.max_moves==0&&p.rounds.radii.scoring.scan_lanes==workers&&
    p.rounds.sampling_policy==(counted?minimum_sampling_policy::full_minimum_trees:minimum_sampling_policy::local_edges)&&
    p.rounds.root_policy==(ua_free?mutation_record_root_policy::exclude_ua:mutation_record_root_policy::include_ua)&&
    p.drift.enabled&&p.drift.mode==(pure?larch3::automatic_drift_mode::walk_only:larch3::automatic_drift_mode::walk_fanout)&&p.drift.fanout.max_moves==1&&
    s.state.progress.next_iteration==next&&s.state.progress.terminal==(next==4)&&!s.state.progress.failed&&!s.state.progress.pending_resume);}
void paired(const char* path,const char* directory,unsigned workers,bool counted,bool ua_free,bool pure){
  oracle expected{};REQUIRE(expected.initialize());memory_budget native_memory{64*mib},main{64*mib},parse{16*mib};error e{};
  const uint64_t baseline=pure?0:1,public_adds=pure?9:10;const auto p=policy(workers,counted,ua_free,pure);
  {larch3::workspace w{native_memory,options(workers)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));
    larch3::resident_merger_auto_chunk_report first{},last{};REQUIRE(w.begin_merger_automatic(h,4,p,first,e));
    CHECK(first.completed&&first.after.next_iteration==1&&first.after.public_add_attempts==3&&first.after.best_observed_objective==5&&!first.work.attempted_drifts&&
      first.work.rounds.iterations[0].alternatives_added==2&&first.work.rounds.initial.rows[0].sampling.selected_mutations==5&&first.work.rounds.initial.rows[0].score==4);
    REQUIRE(w.step_merger_automatic(h,3,last,e));const auto& work=last.work;const auto& r=work.rounds;const auto& t=work.attempts[2][0];const auto& row=work.last[0];
    CHECK(last.completed&&last.run_completed&&last.first_iteration==1&&last.after.next_iteration==4&&last.after.terminal&&last.after.patience_triggered&&!last.after.iteration_limit_reached&&
      !last.after.pending_resume&&last.after.best_observed_objective==2&&last.after.idle_iterations==1&&last.after.public_add_attempts==public_adds&&
      r.completed_iterations==3&&r.baseline_added==3&&r.alternatives_added==2&&r.public_add_attempts==5&&work.public_add_attempts==5+baseline+1&&
      work.attempted_drifts==1&&work.completed_drifts==1&&!work.escapes&&!work.resumed_iterations&&work.attempt_limit_reached[2]);
    for(unsigned i=0;i<3;++i){const auto global=i+1;const auto& it=r.iterations[i];CHECK(it.iteration==global&&it.start==4+global&&it.observed_pre_iteration_objective==expected.pre[global]&&
      it.initial_sampled_mutations[0]==expected.sampled[global]&&it.initial_score[0]==expected.fitch[global]&&it.alternatives_added==expected.alternatives[global]&&
      it.baseline_added==1&&it.initial_minimum_trees==uint64_t(counted)&&it.initial_count_scope==(counted?tree_count_scope::minimum:tree_count_scope::none));}
    CHECK(t.iteration==3&&t.start==12&&t.count==1&&t.entry_observed&&t.post_observed&&t.completed&&t.entry_objective==2&&t.post_objective==2&&!t.escaped&&!t.resumed&&
      t.source_nodes==19&&t.source_edges==31&&t.source_mutations==20&&t.post_nodes==21&&t.post_edges==36&&t.post_mutations==21&&
      t.baseline_added==baseline&&t.endpoint_added==1&&!t.checkpoint_added&&!t.alternatives_added&&t.public_add_attempts==baseline+1&&t.minimum_trees==uint64_t(counted));
    CHECK(row.id==12&&row.status==sampling_job_status::succeeded&&row.initial_score==2&&row.score==2&&!row.initial_ua_score&&!row.ua_score&&row.accepted_steps==1&&
      row.neutral_commits==1&&!row.profitable_commits&&!row.worsening_commits&&!row.worsening_spent&&row.rng_draws==1&&row.final_rng_state==expected.rng&&
      row.last.chosen_index==2&&row.last.chosen_ordinal==1&&row.last.src==2&&row.last.dst==5&&row.endpoint_added==1&&!row.checkpoint_added&&!row.fanout_ranked&&!row.fanout_added);
    if(pure)CHECK(row.fanout_status==sampling_job_status::pending&&!row.fanout_depth_known);
    else CHECK(row.fanout_status==sampling_job_status::succeeded&&row.fanout_depth_known&&row.fanout_endpoint_depth==3&&row.fanout_effective_radius==6);
    CHECK(r.merge.graphs_added==public_adds+1&&r.merge.source_nodes==11+10*public_adds&&r.merge.source_edges==12+9*public_adds&&
      r.merge.duplicate_nodes==r.merge.source_nodes-r.merge.graphs_added-20&&r.merge.duplicate_edges==r.merge.source_edges-36&&
      !r.initial_source.current_bytes&&!r.initial_trees[0].current_bytes&&!r.last.last.common.controller.current_bytes&&!r.last.last.common.working[0].current_bytes&&
      !r.last.last.common.assigned[0].current_bytes&&!work.objective.source.current_bytes&&!work.objective.controller.current_bytes&&w.object_count()==16);
    larch3::resident_merger_optimize_status_report s{};REQUIRE(w.inspect_merger_automatic(h,s,e));configuration(s,workers,counted,ua_free,pure,4);
    source_free(w,h,held,nullptr,workers,directory,e);}
  CHECK(!native_memory.current());
  {larch3::workspace w{main,options(workers)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto current=main.current(),reserved=w.reserved_bytes();
    larch3::command_frontend front{parse};char command[1536]{},line[16384]{};
    snprintf(command,sizeof command,"const unit=1048576;merger_optimize_drift_begin(builder,2700+18,2*2,0,sampling(%s,32*unit,32*unit),rounds(all_profitable,5,1,1,8*8,0),drift(%suniform,final,1,0,0,1000,1000000,1));",
      ua_free?"minimum_ua_free_uniform":counted?"minimum_uniform":"minimum",pure?"walk_only,":"");
    FILE* output=tmpfile();REQUIRE(output&&submit(front,w,command,workers,output,e));REQUIRE(find(output,"merger_optimize_drift_begin",0,line));
    CHECK(number(line,"move_policy",1)&&number(line,"max_moves",0)&&number(line,"last_all_profitable_pairs",2)&&number(line,"last_all_selected_records",2)&&
      number(line,"last_all_replay_batches_completed",2));
    larch3::resident_merger_optimize_status_report s{};REQUIRE(w.inspect_merger_automatic(h,s,e));configuration(s,workers,counted,ua_free,pure,1);CHECK(s.state.progress.public_add_attempts==3);
    fclose(output);output=tmpfile();REQUIRE(output&&submit(front,w,"merger_optimize_step(builder,1+2);",workers,output,e));
    REQUIRE(find(output,"merger_optimize_step",0,line));CHECK(number(line,"first_iteration",1)&&number(line,"completed_iterations",3)&&number(line,"run_completed",1)&&
      number(line,"move_policy",1)&&number(line,"max_moves",0)&&number(line,"last_all_profitable_pairs",0)&&number(line,"last_all_selected_records",0)&&
      number(line,"last_all_replay_batches_attempted",0)&&!value(line,"last_all_replay_ordinal"));
    REQUIRE(find(output,"optimizer_progress",0,line));CHECK(number(line,"next_iteration",4)&&number(line,"terminal",1)&&number(line,"patience_triggered",1)&&
      number(line,"best_objective",2)&&number(line,"public_add_attempts",public_adds)&&number(line,"move_policy",1)&&number(line,"max_moves",0));
    for(unsigned i=0;i<3;++i){REQUIRE(find(output,"optimizer_iteration",i,line));CHECK(number(line,"iteration",i+1)&&number(line,"start",5+i)&&
      number(line,"pre_objective",expected.pre[i+1])&&number(line,"alternatives_added",expected.alternatives[i+1])&&number(line,"move_policy",1));}
    REQUIRE(find(output,"optimizer_drift_policy",0,line));
    if(pure)CHECK(number(line,"drift_mode",1)&&number(line,"baseline_emitted",0)&&number(line,"fanout_enabled",0)&&!value(line,"fanout_max_moves"));
    else CHECK(!value(line,"drift_mode")&&number(line,"fanout_max_moves",1));
    REQUIRE(find(output,"optimizer_drift_summary",0,line));CHECK(number(line,"normal_baseline_added",3)&&number(line,"normal_alternatives_added",2)&&
      number(line,"drift_baseline_added",baseline)&&number(line,"drift_endpoint_added",1)&&number(line,"drift_alternatives_added",0));
    REQUIRE(find(output,"optimizer_drift_attempt",0,line));CHECK(number(line,"iteration",3)&&number(line,"start",12)&&number(line,"entry_objective",2)&&number(line,"post_objective",2)&&
      number(line,"baseline_added",baseline)&&number(line,"endpoint_added",1)&&number(line,"public_add_attempts",baseline+1)&&number(line,"escaped",0));
    if(ua_free)CHECK(number(line,"root_policy",1)&&number(line,"sampling_minimum_mutations",2));
    REQUIRE(w.inspect_merger_automatic(h,s,e));configuration(s,workers,counted,ua_free,pure,4);CHECK(s.state.progress.public_add_attempts==public_adds&&
      w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved);
    fclose(output);output=tmpfile();const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
    REQUIRE(output&&submit(front,w,"merger_optimize_status(builder);",workers,output,e,0));REQUIRE(find(output,"optimizer_progress",0,line));
    CHECK(number(line,"move_policy",1)&&number(line,"max_moves",0)&&number(line,"next_iteration",4)&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);
    fclose(output);source_free(w,h,held,&front,workers,directory,e);}
  CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-all-drift-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!ac::ct::emit(g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  paired(path,directory,1,false,false,true);paired(path,directory,4,true,false,false);paired(path,directory,4,true,true,true);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("positive ALL prefix plus independent pure/fanout drift, literal21/36/21, chunk/cursor and owned typed/script payload pass");return failures?1:0;}
