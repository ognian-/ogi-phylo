#include "automatic_repeated_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace cp=checkpoint_test;namespace wt=radius_walk_test;namespace rf=weighted_refresh_test;
namespace rt=repeated_drift_test;namespace dt=automatic_rounds_drift_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"script walk-only science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
enum class family{tiny,empty,proper};
fc::model source(family which){fc::model m{};
  if(which==family::tiny)m=weighted_radii_test::tiny();else if(which==family::proper)m=fc::four();
  else{m.nodes=4;m.name[2]='a';m.name[3]='b';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);}
  for(uint64_t n=1;n<m.nodes;++n){m.state[n][0]=1;m.state[n][1]=m.state[n][2]=0;}return m;}
struct expectation{cp::union_model all{};cp::step steps[3]{};uint64_t accepted{},emitted{},rng{},spent{};
  bool initialize(family which,bool checkpoints,bool legacy){const auto literal=source(which);rf::named_tree raw{},initial{};
    if(!dt::literal_tree(literal,raw.tree))return false;for(uint64_t n=0;n<literal.nodes;++n)raw.names[n]=literal.name[n];
    if(!rf::canonical_fitch(raw,initial)||!rt::add_named(all,raw))return false;
    if(which!=family::proper)for(unsigned i=0;i<2;++i)if(!rt::add_named(all,initial))return false;
    if(legacy&&!rt::add_named(all,initial))return false;
    const uint64_t limit=which==family::proper?1:3,cap=which==family::proper?64:8;const radius_spr_walk_options walk{2,cap,limit,2718};rng=wt::keyed(2718,12);
    for(uint64_t k=0;k<limit;++k){auto& s=steps[k];if(!cp::advance(initial.tree,rng,spent,walk,s)||!s.scan.complete)return false;
      if(s.scan.committed){++accepted;if(checkpoints){if(!rt::add_named(all,initial))return false;++emitted;}}
      if(!s.scan.eligible||s.blocked)break;}
    if(!checkpoints&&accepted){if(!rt::add_named(all,initial))return false;++emitted;}return true;}
};
void literals(){expectation final{},checkpoints{},empty{};REQUIRE(final.initialize(family::tiny,false,false)&&checkpoints.initialize(family::tiny,true,false)&&empty.initialize(family::empty,false,false));
  constexpr uint64_t indexes[]{3,1,5};for(unsigned i=0;i<3;++i)CHECK(final.steps[i].scan.chosen==indexes[i]&&final.steps[i].score==1&&final.steps[i].ua==1);
  CHECK(final.accepted==3&&final.emitted==1&&final.all.nodes==6&&final.all.edges==5&&final.all.mutations()==1&&
    checkpoints.accepted==3&&checkpoints.emitted==3&&checkpoints.all.nodes==10&&checkpoints.all.edges==15&&checkpoints.all.mutations()==3&&
    !empty.accepted&&!empty.emitted&&empty.all.nodes==4&&empty.all.edges==3&&empty.all.mutations()==1&&empty.all.inputs==3);
  for(uint64_t a=0;a<final.all.edges;++a){const auto& arc=final.all.arcs[a];CHECK(fc::bits(arc.weight)==fc::bits(final.all.roles[arc.parent].kind==node_kind::ua?-0.0f:1.0f));}}
struct inventory{larch3::object_handle held[16]{};};
larch3::workspace_options options(unsigned workers){auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,inventory& held,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,g,e)||!w.begin_merger("builder",g,merger,r,e)||!w.drop_graph(g,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return w.object_count()==16;}
larch3::automatic_run_options policy(family which,bool checkpoints,bool weighted,bool ua_free,bool legacy,unsigned workers){
  larch3::automatic_run_options out{};out.total_iterations=3;auto& p=out.rounds;p.sample_seed=2718;p.max_iterations=p.patience=1;p.source_bytes=p.initial_tree_bytes=32*mib;
  p.selection.selection_seed=2718;p.selection.radius=2;p.selection.pair_cap=which==family::proper?64:8;
  if(which==family::proper){p.selection.min_leaves=p.selection.max_leaves=3;}else p.selection.switch_after=__UINT64_MAX__;
  p.radii.max_stages=1;p.radii.refresh_whole=true;p.radii.refresh_seed=2718;p.radii.refresh_source_bytes=32*mib;p.radii.scoring.delta_ceiling=-1;p.radii.scoring.scan_lanes=workers;
  if(ua_free){p.root_policy=mutation_record_root_policy::exclude_ua;p.sampling_policy=minimum_sampling_policy::full_minimum_trees;}
  auto& d=out.drift;d.enabled=true;d.every_step=checkpoints;d.sample_seed=2718;d.objective_source_bytes=32*mib;
  if(!legacy)d.mode=larch3::automatic_drift_mode::walk_only;
  d.walk={2,p.selection.pair_cap,which==family::proper?1u:3u,2718,0,0};d.walk.selection=weighted?radius_spr_walk_selection::random_weighted:radius_spr_walk_selection::random_uniform;
  d.walk.initial_temperature=1;d.walk.cooling_rate=.5;d.fanout.pair_cap=8;d.fanout.max_moves=1;d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;return out;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,unsigned workers,FILE* output,error& e,uint64_t count=1){larch3::dispatch_result r{};
  if(!f.begin(text(command),e)||f.refine(workers,e)!=larch3::parse_status::ready||!f.dispatch(w,output,r,e)){
    fprintf(stderr,"walk-only command error %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}CHECK(r.committed_commands==count);return true;}
bool find(FILE* f,const char* tag,uint64_t ordinal,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto length=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,length)&&line[length]==' '&&!ordinal--)return true;}return false;}
const char* value(const char* line,const char* key){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);return p?p+strlen(pattern):nullptr;}
bool number(const char* line,const char* key,uint64_t expected){const auto* p=value(line,key);if(!p||*p<'0'||*p>'9')return false;char* end{};const auto v=strtoull(p,&end,10);return v==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
void configuration(const larch3::resident_merger_optimize_status_report& s,const larch3::automatic_run_options& p){const auto& r=s.state.operation;const auto& d=r.drift;
  CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.state.count==1&&s.state.start==8&&r.total_iterations==3&&
    r.rounds.root_policy==p.rounds.root_policy&&r.rounds.sampling_policy==p.rounds.sampling_policy&&r.rounds.radii.scoring.scan_lanes==p.rounds.radii.scoring.scan_lanes&&
    d.mode==p.drift.mode&&d.every_step==p.drift.every_step&&d.walk.selection==p.drift.walk.selection&&d.walk.max_steps==p.drift.walk.max_steps&&
    d.sample_seed==2718&&d.walk.move_seed==2718&&d.walk.radius==2&&d.walk.pair_cap==p.drift.walk.pair_cap&&d.walk.initial_temperature==1&&d.walk.cooling_rate==.5);}
void policy_row(FILE* output,bool checkpoints,bool weighted,bool legacy,char (&line)[16384]){REQUIRE(find(output,"optimizer_drift_policy",0,line));
  CHECK(number(line,"enabled",1)&&number(line,"every_step",checkpoints)&&number(line,"selection",weighted)&&number(line,"sample_seed",2718)&&number(line,"move_seed",2718));
  if(legacy){CHECK(!value(line,"drift_mode")&&!value(line,"baseline_emitted")&&!value(line,"fanout_enabled"));
    constexpr const char* old="optimizer_drift_policy builder enabled=1 every_step=0 selection=0 sample_seed=2718 move_seed=2718 radius=2 pair_cap=8 max_steps=3 accept_threshold=0 worsening_budget=0 max_attempts=1 objective_source_bytes=33554432 fanout_radius_policy=1 fanout_radius=2 fanout_pair_cap=8 fanout_max_moves=1 fanout_acceptance=0 fanout_mode=0 initial_temperature=1 cooling_rate=0.5\n";CHECK(!strcmp(line,old));}
  else CHECK(number(line,"drift_mode",1)&&number(line,"baseline_emitted",0)&&number(line,"fanout_enabled",0)&&!value(line,"fanout_radius_policy")&&
    !value(line,"fanout_radius")&&!value(line,"fanout_pair_cap")&&!value(line,"fanout_max_moves")&&!value(line,"fanout_acceptance")&&!value(line,"fanout_mode"));}
void source_free(larch3::workspace& w,larch3::merger_handle merger,const inventory& held,larch3::command_frontend* front,unsigned workers,
                 const char* directory,const cp::union_model& expected,error& e){static unsigned sequence{};char saved[600]{},command[2048]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,sequence++);
  for(auto h:held.held)REQUIRE(w.drop_graph(h,e));larch3::object_handle restored{};
  if(front){snprintf(command,sizeof command,"merger_publish(owned,builder);merger_retire(builder);save(owned,\"%s\");load(restored,\"%s\");drop(owned);validate(restored);",saved,saved);
    REQUIRE(submit(*front,w,command,workers,nullptr,e,6)&&w.lookup("restored",restored,e));}
  else{larch3::object_handle g{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};memory_budget writer{8*mib};native_save_metrics saved_metrics{};
    REQUIRE(w.publish_merger_prepared("owned",merger,g,p,e)&&w.retire_merger(merger,retired,e)&&!retired.released.current_bytes&&w.save_graph(g,saved,writer,e,saved_metrics)&&
      w.load("restored",saved,restored,e)&&w.drop_graph(g,e));CHECK(!writer.current()&&saved_metrics.encoded_bytes==saved_metrics.bytes_written);}
  const auto* g=w.graph_view(restored,e);REQUIRE(g);memory_budget scratch{16*mib};CHECK(expected.matches(*g)&&validate_semantics(*g,{.memory=&scratch},e)&&
    validate_semantics_dense(*g,{.memory=&scratch},e)&&w.object_count()==1&&!scratch.current()&&!unlink(saved));}
void paired(const char* path,const char* directory,family which,bool checkpoints,bool weighted,bool ua_free,unsigned workers,bool legacy=false){
  expectation expected{};REQUIRE(expected.initialize(which,checkpoints,legacy));const auto p=policy(which,checkpoints,weighted,ua_free,legacy,workers);
  memory_budget native_memory{64*mib},main{64*mib},parse{16*mib};error e{};larch3::resident_merger_auto_chunk_report native{};
  {larch3::workspace w{native_memory,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));
    larch3::resident_merger_auto_chunk_report first{};REQUIRE(w.begin_merger_automatic(merger,8,p,first,e)&&w.step_merger_automatic(merger,1,native,e));const auto& t=native.work.attempts[0][0];const auto& row=native.work.last[0];
    CHECK(native.completed&&native.run_completed&&native.after.next_iteration==2&&native.after.terminal&&native.after.patience_triggered&&!native.after.pending_resume&&
      native.after.public_add_attempts==2+expected.emitted+uint64_t(legacy)&&t.iteration==1&&t.start==12&&t.entry_objective==1&&t.post_objective==1&&
      !t.escaped&&!t.resumed&&t.baseline_added==uint64_t(legacy)&&!t.alternatives_added&&t.public_add_attempts==expected.emitted+uint64_t(legacy)&&
      t.endpoint_added==(checkpoints?0:expected.emitted)&&t.checkpoint_added==(checkpoints?expected.emitted:0)&&row.accepted_steps==expected.accepted&&row.final_rng_state==expected.rng&&
      row.initial_score==1&&row.score==1&&row.initial_ua_score==1&&row.ua_score==1&&!row.fanout_added&&!row.fanout_ranked&&
      row.fanout_status==(legacy?sampling_job_status::succeeded:sampling_job_status::pending));
    if(ua_free)CHECK(first.work.rounds.observed_pre_iteration_objective==0&&first.work.rounds.initial.rows[0].sampling.selected_mutations==1&&first.work.rounds.initial.rows[0].score==1&&
      t.sampling_minimum_mutations==0&&t.minimum_trees==1&&native.after.best_observed_objective==0);
    const auto& m=native.work.rounds.merge;CHECK(m.graphs_added==expected.all.inputs&&m.source_nodes==expected.all.source_nodes&&m.source_edges==expected.all.source_edges&&m.fragment_calls==(which==family::proper?2u:0u));
    if(which==family::proper)CHECK(m.fragment_local_nodes==10&&m.fragment_internal_edges==8&&m.fragment_context_attachments==2);
    source_free(w,merger,held,nullptr,workers,directory,expected.all,e);}
  CHECK(!native_memory.current());
  {larch3::workspace w{main,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));const auto current=main.current(),reserved=w.reserved_bytes();
    larch3::command_frontend front{parse};char command[1536]{},line[16384]{};
    snprintf(command,sizeof command,"const seed=2700+18;const unit=1048576;merger_optimize_drift_begin(builder,seed,4+4,%u,sampling(%s,32*unit,2*16*unit),rounds(3,1,1,%s,%u),drift(%s%s,%s,%u,0,0,2*500,5*100000,1));",
      which==family::proper?3u:0u,ua_free?"minimum_ua_free_uniform":"minimum",which==family::proper?"8*8":"2*4",which==family::proper?3u:0u,
      legacy?"":"walk_only,",weighted?"weighted":"uniform",checkpoints?"checkpoints":"final",which==family::proper?1u:3u);
    FILE* output=tmpfile();REQUIRE(output&&submit(front,w,command,workers,output,e));policy_row(output,checkpoints,weighted,legacy,line);
    larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(merger,status,e));configuration(status,p);CHECK(status.state.progress.next_iteration==1&&!status.state.progress.terminal);
    fclose(output);output=tmpfile();REQUIRE(output&&submit(front,w,"merger_optimize_step(builder,2-1);",workers,output,e));policy_row(output,checkpoints,weighted,legacy,line);
    REQUIRE(find(output,"merger_optimize_step",0,line));CHECK(number(line,"first_iteration",1)&&number(line,"run_completed",1)&&number(line,"normal_last_proper",which==family::proper));
    REQUIRE(find(output,"optimizer_progress",0,line));CHECK(number(line,"next_iteration",2)&&number(line,"terminal",1)&&number(line,"patience_triggered",1)&&
      number(line,"best_objective",ua_free?0:1)&&number(line,"public_add_attempts",native.after.public_add_attempts));
    REQUIRE(find(output,"optimizer_drift_summary",0,line));CHECK(number(line,"normal_baseline_added",1)&&number(line,"drift_baseline_added",legacy)&&
      number(line,"drift_endpoint_added",checkpoints?0:expected.emitted)&&number(line,"drift_checkpoint_added",checkpoints?expected.emitted:0)&&number(line,"drift_alternatives_added",0));
    REQUIRE(find(output,"optimizer_drift_attempt",0,line));CHECK(number(line,"iteration",1)&&number(line,"start",12)&&number(line,"entry_objective",1)&&number(line,"post_objective",1)&&
      number(line,"baseline_added",legacy)&&number(line,"endpoint_added",checkpoints?0:expected.emitted)&&number(line,"checkpoint_added",checkpoints?expected.emitted:0)&&
      number(line,"public_add_attempts",expected.emitted+uint64_t(legacy))&&number(line,"escaped",0));
    if(ua_free)CHECK(number(line,"root_policy",1)&&number(line,"sampling_minimum_mutations",0));
    REQUIRE(w.inspect_merger_automatic(merger,status,e));configuration(status,p);CHECK(status.state.progress.next_iteration==2&&status.state.progress.terminal&&
      status.state.progress.public_add_attempts==native.after.public_add_attempts&&w.object_count()==16&&main.current()==current&&w.reserved_bytes()==reserved);
    fclose(output);output=tmpfile();const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
    REQUIRE(output&&submit(front,w,"merger_optimize_status(builder);",workers,output,e,0));policy_row(output,checkpoints,weighted,legacy,line);
    CHECK(main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&main.current()==current);
    fclose(output);source_free(w,merger,held,&front,workers,directory,expected.all,e);}
  CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-pure-drift-script-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(source(family(i)),g,{.memory=&memory},e)||!save_native(g,paths[i],writer,e))return 1;}
  paired(paths[0],directory,family::tiny,false,false,false,1);paired(paths[0],directory,family::tiny,true,false,false,4);
  paired(paths[0],directory,family::tiny,true,false,true,4);paired(paths[0],directory,family::tiny,false,false,false,1,true);
  paired(paths[1],directory,family::empty,false,true,false,4);paired(paths[2],directory,family::proper,false,false,false,1);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("script pure drift policy, accepted-only literal final/checkpoints, zero-add and full-UA gates, proper prefixes and owned typed/script payload pass");return failures?1:0;}
