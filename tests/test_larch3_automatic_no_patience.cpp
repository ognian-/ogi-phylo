#include "automatic_repeated_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rt=repeated_drift_test;namespace rf=weighted_refresh_test;namespace wt=radius_walk_test;
namespace cp=checkpoint_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"automatic optional patience science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model source(){fc::model m{};m.nodes=4;for(unsigned n=1;n<4;++n)m.state[n][0]=1;m.name[2]='a';m.name[3]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;}
rf::named_tree tree(){rf::named_tree out{};auto& m=out.tree;m.slots=m.count=m.source_nodes=4;m.edge_slots=3;
  for(uint64_t n=0;n<4;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;if(n)m.nodes[n].bases[0]=1;}
  out.names[2]='a';out.names[3]='b';constexpr uint64_t parent[]{0,1,1};constexpr float weight[]{-0.0f,2,3};
  for(uint64_t e=0;e<3;++e){const auto n=e+1;m.edges[e]={parent[e],n,weight[e],true};m.nodes[n].parent=parent[e];m.nodes[n].incoming=e;
    m.nodes[parent[e]].children[m.nodes[parent[e]].degree++]=n;}return out;}
cp::union_model expected(uint64_t iterations){cp::union_model out{};const auto m=tree();for(uint64_t i=0;i<=iterations;++i)if(!rt::add_named(out,m))return {};return out;}
void literals(){const auto m=tree();uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(m.tree.score(score,ua,assigned));CHECK(score==1&&ua==1);
  for(uint64_t src=1;src<4;++src)for(uint64_t dst=0;dst<4;++dst)CHECK(!m.tree.valid(src,dst));
  const auto ten=expected(10),two=expected(2);CHECK(ten.nodes==4&&ten.edges==3&&ten.mutations()==1&&ten.inputs==11&&ten.source_nodes==44&&ten.source_edges==33&&
    two.nodes==4&&two.edges==3&&two.mutations()==1&&two.inputs==3&&two.source_nodes==12&&two.source_edges==9);}
struct inventory{larch3::object_handle held[16]{};};
larch3::workspace_options options(){auto p=larch3_test::options(storage_backend::cdra,4);p.aggregate_bytes=2048*mib;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,g,e)||!w.begin_merger("builder",g,h,begin,e)||!w.drop_graph(g,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return w.object_count()==16;}
larch3::automatic_run_options policy(uint64_t patience){larch3::automatic_run_options p{};p.total_iterations=10;auto& r=p.rounds;r.sample_seed=1979;r.patience=patience;r.max_iterations=1;
  r.source_bytes=r.initial_tree_bytes=32*mib;r.root_policy=mutation_record_root_policy::exclude_ua;r.sampling_policy=minimum_sampling_policy::full_minimum_trees;
  r.selection.switch_after=__UINT64_MAX__;r.selection.selection_seed=1979;r.selection.radius=2;r.selection.pair_cap=64;
  r.radii.max_stages=1;r.radii.refresh_whole=true;r.radii.refresh_seed=1979;r.radii.refresh_source_bytes=32*mib;r.radii.scoring.delta_ceiling=-1;r.radii.scoring.scan_lanes=4;
  if(!patience){auto& d=p.drift;d.enabled=true;d.mode=larch3::automatic_drift_mode::walk_only;d.sample_seed=1979;d.objective_source_bytes=32*mib;
    d.walk={2,64,1,1979,0,0};d.walk.selection=radius_spr_walk_selection::random_uniform;d.walk.initial_temperature=d.walk.cooling_rate=1;
    d.fanout.pair_cap=64;d.fanout.max_moves=1;d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;}return p;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool equal=frozen.count==fitch_test::frozen::size(g);if(equal)frozen.transfer(g,nullptr,equal);
  return equal&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
void history(const merge_metrics& m,uint64_t iterations){const auto out=expected(iterations);CHECK(m.graphs_added==out.inputs&&m.add_calls==out.inputs&&m.add_successes==out.inputs&&!m.add_failures&&
  m.source_nodes==out.source_nodes&&m.source_edges==out.source_edges&&m.duplicate_nodes==3*iterations&&m.duplicate_edges==3*iterations);}
void legacy_native(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,error& e){const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),reserved=w.reserved_bytes();
  auto p=policy(0).rounds;larch3::resident_merger_auto_rounds_report r{};CHECK(!w.collect_merger_auto_rounds(h,12,1,p,r,e)&&e.code==errc::resource_limit&&
    !r.attempted&&!r.initial.attempted&&!r.public_add_attempts&&!r.baseline_added&&!r.alternatives_added&&r.merge.graphs_added==1&&main.current()==current&&
    main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==reserved&&w.object_count()==16);}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* output,error& e,uint64_t count=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"automatic optional patience command error %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}CHECK(d.committed_commands==count);return true;}
void legacy_script(larch3::command_frontend& f,larch3::workspace& w,larch3::merger_handle h,memory_budget& main,error& e){const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),reserved=w.reserved_bytes();
  const char* command="merger_optimize(builder,1979,12,1,sampling(minimum_ua_free_uniform,33554432,33554432),rounds(1,0,1,64,1));";
  REQUIRE(f.begin(text(command),e));larch3::dispatch_result d{};const bool accepted=f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,d,e);
  CHECK(!accepted&&!d.committed_commands&&e.code!=errc::none&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&
    w.reserved_bytes()==reserved&&w.object_count()==16);larch3::resident_merger_optimize_status_report s{};REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(!s.initialized&&s.ready&&s.usable);}
void native(const larch3::resident_merger_auto_chunk_report& r,uint64_t patience,uint64_t first,uint64_t count,uint64_t cap){const auto next=first+count;const bool stopped=patience&&next==2,terminal=stopped||next==10;
  const auto& a=r.after;const auto& work=r.work;const auto& n=work.rounds;
  CHECK(r.admitted&&r.completed&&!r.cancelled&&r.problem==errc::none&&r.start==12&&r.count==1&&r.first_iteration==first&&r.before.next_iteration==first&&!r.resumed_previous&&
    r.operation.total_iterations==10&&r.operation.rounds.max_iterations==cap&&r.operation.rounds.patience==patience&&r.run_completed==terminal&&r.chunk_limit_reached==!terminal&&
    a.initialized&&!a.failed&&a.terminal==terminal&&a.objective_observed&&a.next_iteration==next&&a.attempted_iterations==next&&a.completed_iterations==next&&
    !a.best_observed_objective&&a.idle_iterations==next-1&&a.public_add_attempts==next&&!a.pending_resume&&a.patience_triggered==stopped&&a.iteration_limit_reached==(next==10)&&
    n.attempted&&n.completed&&!n.cancelled&&n.count==1&&n.start==12&&n.attempted_iterations==count&&n.completed_iterations==count&&n.objective_observed&&
    !n.observed_pre_iteration_objective&&!n.best_observed_objective&&n.idle_iterations==next-1&&n.baseline_added==count&&!n.alternatives_added&&n.public_add_attempts==count&&
    work.public_add_attempts==count&&!work.attempted_drifts&&!work.completed_drifts&&!work.escapes&&!work.resumed_iterations&&!work.objective.attempted&&
    !work.objective.source.current_bytes&&!work.objective.controller.current_bytes);
  for(uint64_t i=0;i<count;++i){const auto global=first+i;const auto& t=n.iterations[i];CHECK(t.iteration==global&&t.start==12+global&&t.attempted&&t.prepared&&t.collector_entered&&
    t.completed&&t.objective_observed&&!t.observed_pre_iteration_objective&&!t.best_observed_objective&&t.idle_iterations==global&&t.initial_sampled_mutations[0]==1&&
    t.initial_score[0]==1&&t.initial_ua_score[0]==1&&t.initial_minimum_trees==1&&t.initial_count_scope==tree_count_scope::minimum&&
    t.baseline_added==1&&!t.alternatives_added&&t.public_add_attempts==1);}
  for(unsigned i=0;i<4;++i){CHECK(!work.attempted_per_trigger[i]&&!work.completed_per_trigger[i]&&!work.attempt_limit_reached[i]);
    for(unsigned j=0;j<4;++j)CHECK(!work.attempts[i][j].attempted);const auto& row=work.last[i];CHECK(row.status==sampling_job_status::pending&&!row.accepted_steps&&
      !row.endpoint_added&&!row.checkpoint_added&&!row.fanout_ranked&&!row.fanout_added);}
  const auto& initial=n.initial;const auto& row=initial.rows[0];const auto& common=n.last.last.common;
  CHECK(initial.complete&&initial.preparation.prepared&&!initial.preparation.minimum_mutations&&initial.preparation.minimum_mutations_including_ua==1&&
    initial.preparation.minimum_trees==1&&initial.preparation.count_scope==tree_count_scope::minimum&&initial.preparation.root_policy==mutation_record_root_policy::exclude_ua&&
    row.id==12+next-1&&row.sampling.selected_mutations==1&&row.score==1&&row.ua_score==1&&n.status.nodes==4&&n.status.edges==3&&
    !n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes&&!common.controller.current_bytes&&!common.working[0].current_bytes&&!common.assigned[0].current_bytes&&
    !common.extracted[0].current_bytes&&!n.last.refresh_source.current_bytes&&!n.last.last.parallel.working.current_bytes&&!n.last.last.parallel.scoring.current_bytes);
  history(n.merge,next);}
void inspect(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,uint64_t patience,const larch3::automatic_run_progress& expected,error& e){
  const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),current=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_optimize_status_report s{};
  REQUIRE(w.inspect_merger_automatic(h,s,e));const auto& p=s.state.operation;const auto& a=s.state.progress;
  CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.current_revision==a.mutation_revision&&s.state.start==12&&s.state.count==1&&p.total_iterations==10&&p.rounds.patience==patience&&
    p.rounds.sample_seed==1979&&p.rounds.root_policy==mutation_record_root_policy::exclude_ua&&p.rounds.sampling_policy==minimum_sampling_policy::full_minimum_trees&&
    p.rounds.radii.scoring.scan_lanes==4&&p.drift.enabled==!patience&&(!p.drift.enabled||p.drift.mode==larch3::automatic_drift_mode::walk_only)&&
    a.next_iteration==expected.next_iteration&&a.terminal==expected.terminal&&!a.failed&&a.objective_observed&&!a.best_observed_objective&&a.idle_iterations==expected.idle_iterations&&
    a.attempted_iterations==expected.attempted_iterations&&a.completed_iterations==expected.completed_iterations&&a.public_add_attempts==expected.public_add_attempts&&
    a.patience_triggered==expected.patience_triggered&&a.iteration_limit_reached==expected.iteration_limit_reached&&!a.pending_resume&&
    main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&main.current()==current&&w.reserved_bytes()==reserved);}
bool find(FILE* f,const char* tag,uint64_t ordinal,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto size=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,size)&&line[size]==' '&&!ordinal--)return true;}return false;}
const char* value(const char* line,const char* key){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);return p?p+strlen(needle):nullptr;}
bool number(const char* line,const char* key,uint64_t expected){const auto* p=value(line,key);if(!p||*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);
  return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
uint64_t rows(FILE* f){if(fflush(f)||fseek(f,0,SEEK_SET))return __UINT64_MAX__;char line[16384]{};uint64_t n{};while(fgets(line,sizeof line,f)){CHECK(strchr(line,'\n'));++n;}return n;}
void progress(const char* line,uint64_t patience,const larch3::automatic_run_progress& a){CHECK(number(line,"initialized",1)&&number(line,"next_iteration",a.next_iteration)&&
  number(line,"total_iterations",10)&&number(line,"terminal",a.terminal)&&number(line,"failed",0)&&number(line,"objective_observed",1)&&number(line,"best_objective",0)&&
  number(line,"idle_iterations",a.idle_iterations)&&number(line,"patience",patience)&&number(line,"patience_triggered",a.patience_triggered)&&
  number(line,"iteration_limit_reached",a.iteration_limit_reached)&&number(line,"pending_resume",0)&&number(line,"attempted_iterations",a.attempted_iterations)&&
  number(line,"completed_iterations",a.completed_iterations)&&number(line,"public_add_attempts",a.public_add_attempts)&&number(line,"scan_lanes",4)&&number(line,"root_policy",1));}
void drift_policy(FILE* f,char (&line)[16384]){REQUIRE(find(f,"optimizer_drift_policy",0,line));CHECK(number(line,"enabled",1)&&number(line,"drift_mode",1)&&
  number(line,"baseline_emitted",0)&&number(line,"fanout_enabled",0)&&number(line,"sample_seed",1979)&&number(line,"move_seed",1979)&&number(line,"max_steps",1)&&number(line,"max_attempts",1));}
void response(FILE* f,uint64_t patience,uint64_t first,uint64_t count,uint64_t cap,const larch3::automatic_run_progress& a,bool begin){char line[16384]{};
  REQUIRE(find(f,begin?(!patience?"merger_optimize_drift_begin":"merger_optimize_begin"):"merger_optimize_step",0,line));
  CHECK(number(line,"admitted",1)&&number(line,"completed",1)&&number(line,"first_iteration",first)&&number(line,"chunk_max_iterations",cap)&&
    number(line,"run_completed",a.terminal)&&number(line,"chunk_limit_reached",!a.terminal)&&number(line,"resumed_previous",0)&&number(line,"attempted_iterations",count)&&
    number(line,"completed_iterations",count)&&number(line,"baseline_added",count)&&number(line,"alternatives_added",0)&&number(line,"public_add_attempts",count)&&
    number(line,"root_policy",1)&&number(line,"last_initial_minimum_mutations_including_ua",1));
  REQUIRE(find(f,"optimizer_progress",0,line));progress(line,patience,a);
  for(uint64_t i=0;i<count;++i){const auto global=first+i;REQUIRE(find(f,"optimizer_iteration",i,line));CHECK(number(line,"iteration",global)&&number(line,"start",12+global)&&
    number(line,"completed",1)&&number(line,"objective_observed",1)&&number(line,"pre_objective",0)&&number(line,"best_objective",0)&&number(line,"idle_iterations",global)&&
    number(line,"baseline_added",1)&&number(line,"alternatives_added",0)&&number(line,"public_add_attempts",1)&&number(line,"root_policy",1));}
  if(!patience){drift_policy(f,line);REQUIRE(find(f,"optimizer_drift_summary",0,line));CHECK(number(line,"attempted_drifts",0)&&number(line,"completed_drifts",0)&&
    number(line,"escapes",0)&&number(line,"resumed_iterations",0)&&number(line,"normal_public_add_attempts",count)&&number(line,"normal_baseline_added",count)&&
    number(line,"normal_alternatives_added",0)&&number(line,"drift_public_add_attempts",0)&&number(line,"drift_baseline_added",0)&&number(line,"drift_endpoint_added",0)&&
    number(line,"drift_checkpoint_added",0)&&number(line,"drift_alternatives_added",0)&&number(line,"public_add_attempts",count));}
  CHECK(!find(f,"optimizer_drift_attempt",0,line)&&rows(f)==count+(patience?2u:4u));}
void response_status(FILE* f,uint64_t patience,const larch3::automatic_run_progress& a){char line[16384]{};REQUIRE(find(f,"merger_optimize_status",0,line));
  CHECK(number(line,"initialized",1)&&number(line,"stale",0)&&number(line,"ready",1)&&number(line,"usable",1)&&number(line,"start",12)&&number(line,"count",1)&&number(line,"root_policy",1));
  REQUIRE(find(f,"optimizer_progress",0,line));progress(line,patience,a);if(!patience)drift_policy(f,line);
  CHECK(!find(f,"optimizer_drift_summary",0,line)&&!find(f,"optimizer_drift_attempt",0,line)&&rows(f)==(patience?2u:3u));}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,larch3::command_frontend* f,const char* directory,uint64_t iterations,error& e){
  static unsigned sequence{};char saved[600]{},command[2048]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,sequence++);for(auto g:held.held)REQUIRE(w.drop_graph(g,e));
  larch3::object_handle restored{};
  if(f){snprintf(command,sizeof command,"merger_publish(owned,builder);merger_retire(builder);save(owned,\"%s\");load(restored,\"%s\");drop(owned);validate(restored);",saved,saved);
    REQUIRE(submit(*f,w,command,nullptr,e,6)&&w.lookup("restored",restored,e));}
  else{larch3::object_handle g{};larch3::resident_merger_prepared_publish_report pub{};larch3::resident_merger_retire_report retired{};memory_budget writer{8*mib};native_save_metrics encoded{};
    REQUIRE(w.publish_merger_prepared("owned",h,g,pub,e)&&w.retire_merger(h,retired,e)&&!retired.released.current_bytes&&w.save_graph(g,saved,writer,e,encoded)&&
      w.load("restored",saved,restored,e)&&w.drop_graph(g,e));CHECK(!writer.current()&&encoded.encoded_bytes==encoded.bytes_written);}
  const auto* g=w.graph_view(restored,e);REQUIRE(g);const auto out=expected(iterations);memory_budget scratch{16*mib};CHECK(out.matches(*g)&&validate_semantics(*g,{.memory=&scratch},e)&&
    validate_semantics_dense(*g,{.memory=&scratch},e)&&!scratch.current()&&w.object_count()==1&&!unlink(saved));}
void paired(const char* path,const char* directory,uint64_t patience){memory_budget typed_memory{64*mib},script_memory{64*mib},parse{16*mib};error e{};
  const auto p=policy(patience);const uint64_t caps[4]{1,4,4,1};const unsigned chunks=patience?2:4;const uint64_t total=patience?2u:10u;
  larch3::automatic_run_progress after[4]{};
  {larch3::workspace w{typed_memory,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);
    fitch_test::frozen frozen{*original};const auto current=typed_memory.current(),reserved=w.reserved_bytes();if(!patience)legacy_native(w,h,typed_memory,e);
    larch3::resident_merger_auto_chunk_report r{};uint64_t first{};
    for(unsigned i=0;i<chunks;++i){if(!i)REQUIRE(w.begin_merger_automatic(h,12,p,r,e));else REQUIRE(w.step_merger_automatic(h,caps[i],r,e));
      const uint64_t count=patience?1:caps[i];native(r,patience,first,count,caps[i]);inspect(w,h,typed_memory,patience,r.after,e);after[i]=r.after;first+=count;}
    CHECK(first==total&&after[chunks-1].terminal&&after[chunks-1].public_add_attempts==total&&unchanged(frozen,*original)&&
      w.object_count()==16&&typed_memory.current()==current&&w.reserved_bytes()==reserved);source_free(w,h,held,nullptr,directory,total,e);
  }CHECK(!typed_memory.current());
  {larch3::workspace w{script_memory,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);
    fitch_test::frozen frozen{*original};const auto current=script_memory.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};if(!patience)legacy_script(f,w,h,script_memory,e);
    uint64_t first{};char command[1536]{};
    for(unsigned i=0;i<chunks;++i){if(!i){snprintf(command,sizeof command,
        "const unit=1048576;%s(builder,1970+9,3*4,0,sampling(minimum_ua_free_uniform,32*unit,32*unit),rounds(2*5,%llu,1,8*8,0)%s);",
        patience?"merger_optimize_begin":"merger_optimize_drift_begin",static_cast<unsigned long long>(patience),
        patience?"":",drift(walk_only,uniform,final,1,0,0,1000,1000000,1)");}
      else snprintf(command,sizeof command,"merger_optimize_step(builder,%s);",caps[i]==4?"2+2":"1");
      const uint64_t count=patience?1:caps[i];FILE* output=tmpfile();REQUIRE(output&&submit(f,w,command,output,e));response(output,patience,first,count,caps[i],after[i],!i);fclose(output);
      inspect(w,h,script_memory,patience,after[i],e);const auto allocations=script_memory.allocation_count(),copies=script_memory.tracked_copy_bytes();output=tmpfile();
      REQUIRE(output&&submit(f,w,"merger_optimize_status(builder);",output,e,0));response_status(output,patience,after[i]);fclose(output);
      CHECK(script_memory.allocation_count()==allocations&&script_memory.tracked_copy_bytes()==copies&&w.object_count()==16&&script_memory.current()==current&&w.reserved_bytes()==reserved);first+=count;}
    CHECK(first==total&&unchanged(frozen,*original));source_free(w,h,held,&f,directory,total,e);
  }CHECK(!script_memory.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-automatic-no-patience-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(source(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  paired(path,directory,0);paired(path,directory,1);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("saved automatic P0 reachesTOTAL10/idle9 with no configured drift work; P1 stops2, legacy one-shot rejects0, and typed/script owned payloads pass");return failures?1:0;}
