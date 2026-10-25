#include "optimizer_all_fixture.hpp"
#include "optimizer_uniform_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace oa=optimizer_all_test;namespace ac=all_collect_test;namespace uf=optimizer_uniform_all_test;
namespace fc=final_context_test;namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"scripted ALL science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct inventory{larch3::object_handle held[16]{};};
larch3::workspace_options options(unsigned workers){auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,inventory& held,error& e){
  larch3::object_handle g{};larch3::resident_merger_begin_report began{};
  if(!w.load("input",path,g,e)||!w.begin_merger("builder",g,merger,began,e)||!w.drop_graph(g,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return w.object_count()==16;}
bool submit(larch3::command_frontend& front,larch3::workspace& w,const char* command,unsigned workers,FILE* output,error& e,uint64_t count=1){
  larch3::dispatch_result dispatched{};
  if(!front.begin(text(command),e)||front.refine(workers,e)!=larch3::parse_status::ready||!front.dispatch(w,output,dispatched,e)){
    fprintf(stderr,"ALL script failure code=%u offset=%llu message=%s command=%s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}
  CHECK(dispatched.committed_commands==count);return true;}
bool find(FILE* f,const char* tag,uint64_t ordinal,char (&line)[16384]){
  if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto size=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,size)&&line[size]==' '&&!ordinal--)return true;}return false;}
const char* value(const char* line,const char* key){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);return p?p+strlen(pattern):nullptr;}
bool number(const char* line,const char* key,uint64_t expected){const auto* p=value(line,key);if(!p||*p<'0'||*p>'9')return false;
  char* end{};const auto n=strtoull(p,&end,10);return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
bool real(const char* line,const char* key,double expected){const auto* p=value(line,key);if(!p)return false;char* end{};const auto n=strtod(p,&end);
  return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
bool unique(const char* line,const char* key){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);return p&&!strstr(p+strlen(pattern),pattern);}

// Eight named leaves form four equal-color pairs. Exactly the three non-A
// pairs improve the fixed-A star, twice each by directed SPR. One radius2
// stage therefore proves ALL>4 without relying on disabled radius refresh.
fc::model star(unsigned families=0){fc::model m{};m.nodes=10+2*families;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=8+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,0,root,0,-0.0f);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}
      else fc::add(m,root,2+i,clade++,float(i+2));}
    fc::add(m,graft,2+2*color,0,1);fc::add(m,graft,3+2*color,1,1);}return m;}
oa::wt::model star_tree(){const auto source=star();oa::wt::model m{};m.root=0;m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=n==0?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;
    for(unsigned s=0;s<3;++s)m.nodes[n].bases[s]=source.state[n][s];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};
    m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return m;}
void literals(){auto m=star_tree();uint64_t score{},ua{};int32_t assigned[oa::wt::capacity][3]{};REQUIRE(m.score(score,ua,assigned));CHECK(score==6&&!ua);
  oa::wt::pair pairs[oa::wt::pair_capacity]{};size_t count{};REQUIRE(m.enumerate(2,pairs,count));CHECK(count==56);
  constexpr uint64_t indexes[]{16,23,32,39,48,55},src[]{4,5,6,7,8,9},dst[]{5,4,7,6,9,8};uint64_t profitable{};
  for(uint64_t i=0;i<count;++i){CHECK(pairs[i].valid);if(pairs[i].score>=6)continue;REQUIRE(profitable<6);
    CHECK(i==indexes[profitable]&&pairs[i].src==src[profitable]&&pairs[i].dst==dst[profitable]&&pairs[i].score==5&&!pairs[i].ua);++profitable;}
  CHECK(profitable==6&&star(3).nodes==16&&star(3).edges==39&&star(2).nodes==14&&star(2).edges==29);
  uint64_t mutations{};const auto all=star(3);for(uint64_t e=0;e<all.edges;++e)for(unsigned s=0;s<3;++s)mutations+=all.state[all.arcs[e].parent][s]!=all.state[all.arcs[e].child][s];CHECK(mutations==21);
  oa::trajectory refreshed{};REQUIRE(oa::ladder(true,3,refreshed));CHECK(oa::same(refreshed.output,oa::refresh_expected())&&refreshed.output.nodes==19&&refreshed.output.count==31&&refreshed.output.mutations==20);
  CHECK(uf::literals());}
constexpr const char* modes[]{"minimum","minimum_uniform","all_uniform","edge_weight_uniform","rf_maxsum_uniform","minimum_ua_free_uniform"};
larch3::automatic_round_options policy(unsigned mode,unsigned workers,uint64_t iterations=1,uint64_t stages=1,bool all=true){
  larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=iterations;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;
  p.selection.switch_after=__UINT64_MAX__;p.selection.selection_seed=1979;p.selection.radius=2;p.selection.pair_cap=64;
  p.radii.max_stages=stages;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
  p.radii.scoring.delta_ceiling=-1;p.radii.scoring.max_moves=all?0:4;p.radii.scoring.scan_lanes=workers;p.radii.scoring.query_bytes=0;
  if(all)p.move_policy=larch3::automatic_move_policy::all_profitable;
  if(mode==1||mode>=3)p.sampling_policy=minimum_sampling_policy::full_minimum_trees;
  if(mode==2)p.sampling_domain=tree_sampling_domain::all_uniform;
  if(mode==3)p.sampling_domain=tree_sampling_domain::minimum_edge_weight;
  if(mode==4)p.sampling_domain=tree_sampling_domain::maximum_rf_sum;
  if(mode==5)p.root_policy=mutation_record_root_policy::exclude_ua;return p;}
void all_fields(const char* row,uint64_t profitable,uint64_t records,uint64_t replays,bool maximum=true){
  CHECK(number(row,"move_policy",1)&&unique(row,"move_policy")&&
    number(row,"last_all_profitable_pairs",profitable)&&number(row,"last_all_selected_records",records)&&
    number(row,"last_all_replay_batches_attempted",replays)&&number(row,"last_all_replay_batches_verified",replays)&&
    number(row,"last_all_replay_batches_completed",replays));
  if(maximum)CHECK(number(row,"max_moves",0)&&unique(row,"max_moves"));else CHECK(!value(row,"max_moves"));
  if(replays)CHECK(number(row,"last_all_replay_ordinal",replays-1));else CHECK(!value(row,"last_all_replay_ordinal"));}
void source_free(larch3::workspace& w,larch3::merger_handle merger,const inventory& held,larch3::command_frontend* front,
                 unsigned workers,const char* directory,const fc::model* model,const ac::projection* projection,error& e){
  static unsigned sequence{};char saved[600]{},command[2048]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,sequence++);
  for(auto h:held.held)REQUIRE(w.drop_graph(h,e));CHECK(!w.object_count());
  larch3::object_handle output{},restored{};
  if(front){snprintf(command,sizeof command,"merger_publish(owned,builder);merger_retire(builder);save(owned,\"%s\");load(restored,\"%s\");drop(owned);validate(restored);",saved,saved);
    REQUIRE(submit(*front,w,command,workers,nullptr,e,6)&&w.lookup("restored",restored,e));}
  else{larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};memory_budget writer{8*mib};native_save_metrics encoded{};
    REQUIRE(w.publish_merger_prepared("owned",merger,output,published,e)&&w.retire_merger(merger,retired,e)&&!retired.released.current_bytes&&
      w.save_graph(output,saved,writer,e,encoded)&&w.load("restored",saved,restored,e)&&w.drop_graph(output,e));CHECK(!writer.current()&&encoded.encoded_bytes==encoded.bytes_written);}
  const auto* graph=w.graph_view(restored,e);REQUIRE(graph);memory_budget scratch{16*mib};
  CHECK(model?wr::science(*graph,*model,scratch,e,'h'):projection&&ac::science(*graph,*projection)&&
    validate_semantics(*graph,{.memory=&scratch},e)&&validate_semantics_dense(*graph,{.memory=&scratch},e));
  CHECK(w.object_count()==1&&!scratch.current()&&!unlink(saved));}
void paired_star(const char* path,const char* directory,unsigned mode,uint64_t count,unsigned workers,bool all=true){
  memory_budget native_memory{64*mib},script_memory{64*mib},parse{16*mib};error e{};larch3::resident_merger_auto_rounds_report native{};const auto expected=star(all?3:2);
  {larch3::workspace w{native_memory,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));auto p=policy(mode,workers,1,1,all);
    REQUIRE(w.collect_merger_auto_rounds(merger,12,count,p,native,e));const auto& c=native.last.last.common;
    CHECK(native.completed&&native.completed_iterations==1&&native.baseline_added==count&&native.alternatives_added==(all?6:4)*count&&
      native.status.nodes==expected.nodes&&native.status.edges==expected.edges&&c.phase.jobs[0].search.profitable_pairs==6&&c.phase.jobs[0].search.ranked_moves==6&&
      native.initial.rows[0].sampling.selected_mutations==6&&native.initial.rows[0].score==6&&!native.initial_source.current_bytes&&w.object_count()==16);
    if(all)CHECK(!native.last.last.evaluated[0]&&!native.last.last.selected_count[0]&&c.replay_batches_completed==6);
    else CHECK(native.last.last.selected_count[0]==4&&native.last.last.evaluated[0]==6);
    source_free(w,merger,held,nullptr,workers,directory,&expected,nullptr,e);}
  CHECK(!native_memory.current());
  {larch3::workspace w{script_memory,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));const auto current=script_memory.current(),reserved=w.reserved_bytes();
    larch3::command_frontend front{parse};char command[1024]{},row[16384]{};
    snprintf(command,sizeof command,"const unit=1048576;merger_optimize(builder,1900+79,3*4,%llu,sampling(%s,(16+16)*unit,32*unit),rounds(%s1,4,1,8*(4+4),%s));",
      static_cast<unsigned long long>(count),modes[mode],all?"all_profitable,":"",all?"1-1":"4");
    FILE* output=tmpfile();REQUIRE(output&&submit(front,w,command,workers,output,e));REQUIRE(find(output,"merger_optimize",0,row));
    CHECK(number(row,"count",count)&&number(row,"completed_iterations",1)&&number(row,"alternatives_added",(all?6:4)*count)&&
      number(row,"cumulative_graphs_added",native.merge.graphs_added)&&number(row,"cumulative_source_nodes",native.merge.source_nodes)&&
      number(row,"cumulative_source_edges",native.merge.source_edges)&&number(row,"sampling_domain",uint64_t(native.operation.sampling_domain))&&
      number(row,"sampling_policy",uint64_t(native.operation.sampling_policy))&&number(row,"initial_source_current_bytes",0));
    if(all)all_fields(row,6*count,6*count,6);else CHECK(!value(row,"move_policy")&&!value(row,"last_all_profitable_pairs")&&number(row,"max_moves",4));
    if(mode==3)CHECK(real(row,"observed_sampled_edge_weight",44)&&real(row,"best_sampled_edge_weight",44)&&real(row,"last_initial_strict_minimum_edge_weight",44));
    if(mode==4)CHECK(number(row,"observed_sampled_rf_sum",0)&&number(row,"best_sampled_rf_sum",0)&&number(row,"last_initial_rf_represented_trees",1));
    if(mode==5)CHECK(number(row,"root_policy",1)&&number(row,"last_initial_minimum_mutations_including_ua",6));
    REQUIRE(find(output,"merger_optimize_iteration",0,row));CHECK(number(row,"sampled_mutations_0",6)&&number(row,"fitch_score_0",6));
    if(all)CHECK(number(row,"move_policy",1));else CHECK(!value(row,"move_policy"));
    for(uint64_t i=0;i<count;++i){REQUIRE(find(output,"merger_optimize_initial",i,row));CHECK(number(row,"id",12+i)&&number(row,"sampled_mutations",6)&&number(row,"fitch_score",6)&&number(row,"sample_rng_draws",0));}
    REQUIRE(find(output,"merger_optimize_stage",0,row));CHECK(number(row,"pairs",56*count)&&number(row,"scored_pairs",56*count)&&number(row,"scan_queries",57*count));
    if(all){CHECK(number(row,"evaluated",0)&&number(row,"negative",0)&&number(row,"selected",0)&&number(row,"evaluation_batches",0)&&number(row,"import_batches",6));all_fields(row,6*count,6*count,6,false);}
    fclose(output);CHECK(w.object_count()==16&&script_memory.current()==current&&w.reserved_bytes()==reserved);source_free(w,merger,held,&front,workers,directory,&expected,nullptr,e);}
  CHECK(!script_memory.current()&&!parse.current());}
void source_all(const char* path,const char* directory){memory_budget native_memory{64*mib},main{64*mib},parse{16*mib};error e{};const auto expected=uf::merged(uf::rule::uniform);
  {larch3::workspace w{native_memory,options(4)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));auto p=policy(2,4);
    larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(merger,3,4,p,r,e));CHECK(r.completed&&!r.alternatives_added&&r.baseline_added==4&&
      r.initial.preparation.all_trees==4&&r.initial.preparation.count_scope==tree_count_scope::all&&r.observed_pre_iteration_objective==0);
    for(unsigned i=0;i<4;++i){uf::mt::tree literal{};REQUIRE(uf::oracle(3+i,uf::rule::uniform,literal));CHECK(literal.cost==3&&
      uf::mt::observations(r.initial.rows[i].sampling,literal)&&r.initial.rows[i].score==0);}source_free(w,merger,held,nullptr,4,directory,&expected,nullptr,e);}
  CHECK(!native_memory.current());
  {larch3::workspace w{main,options(4)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));larch3::command_frontend front{parse};FILE* output=tmpfile();REQUIRE(output);
    REQUIRE(submit(front,w,"merger_optimize(builder,1979,3,4,sampling(all_uniform,33554432,33554432),rounds(all_profitable,1,4,1,64,0));",4,output,e));char row[16384]{};
    REQUIRE(find(output,"merger_optimize",0,row));CHECK(number(row,"sampling_domain",uint64_t(tree_sampling_domain::all_uniform))&&number(row,"last_initial_all_trees",4)&&
      number(row,"last_initial_minimum_trees",0)&&number(row,"alternatives_added",0)&&number(row,"baseline_added",4));all_fields(row,0,0,0);
    for(unsigned i=0;i<4;++i){REQUIRE(find(output,"merger_optimize_initial",i,row));CHECK(number(row,"id",3+i)&&number(row,"sampled_mutations",3)&&number(row,"fitch_score",0));}
    fclose(output);source_free(w,merger,held,&front,4,directory,&expected,nullptr,e);}
  CHECK(!main.current()&&!parse.current());}
void refresh(const char* path,const char* directory,unsigned workers){memory_budget native_memory{64*mib},main{64*mib},parse{16*mib};error e{};const auto expected=oa::refresh_expected();
  {larch3::workspace w{native_memory,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));auto p=policy(0,workers,1,3);
    larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(merger,12,1,p,r,e));CHECK(r.completed&&r.alternatives_added==4&&r.refresh_completed==2&&r.observed_pre_iteration_objective==5);
    source_free(w,merger,held,nullptr,workers,directory,nullptr,&expected,e);}
  {larch3::workspace w{main,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));larch3::command_frontend front{parse};FILE* output=tmpfile();REQUIRE(output);
    REQUIRE(submit(front,w,"merger_optimize(builder,1979,12,1,sampling(minimum,33554432,33554432),rounds(all_profitable,1,4,3,64,0));",workers,output,e));char row[16384]{};
    REQUIRE(find(output,"merger_optimize",0,row));CHECK(number(row,"alternatives_added",4)&&number(row,"refresh_completed",2)&&number(row,"observed_pre_iteration_objective",5));all_fields(row,0,0,0);
    REQUIRE(find(output,"merger_optimize_refresh_input",0,row));CHECK(number(row,"id",14)&&number(row,"sampled_mutations",2)&&number(row,"fitch_score",2));
    fclose(output);source_free(w,merger,held,&front,workers,directory,nullptr,&expected,e);}
  CHECK(!native_memory.current()&&!main.current()&&!parse.current());}
void session(const char* path,const char* directory,unsigned workers){memory_budget main{64*mib},parse{16*mib};error e{};const auto expected=oa::refresh_expected();
  {larch3::workspace w{main,options(workers)};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));larch3::command_frontend front{parse};char row[16384]{};
    FILE* output=tmpfile();REQUIRE(output&&submit(front,w,"merger_optimize_begin(builder,1979,12,0,sampling(minimum,33554432,33554432),rounds(all_profitable,4,1,2,64,0));",workers,output,e));
    REQUIRE(find(output,"merger_optimize_begin",0,row));CHECK(number(row,"alternatives_added",4));all_fields(row,2,2,2);
    larch3::resident_merger_optimize_status_report state{};REQUIRE(w.inspect_merger_automatic(merger,state,e));CHECK(state.state.operation.rounds.move_policy==larch3::automatic_move_policy::all_profitable&&
      state.state.operation.rounds.radii.scoring.max_moves==0&&state.state.operation.rounds.radii.scoring.scan_lanes==workers&&state.state.progress.next_iteration==1);
    fclose(output);output=tmpfile();REQUIRE(output&&submit(front,w,"merger_optimize_step(builder,1+1);",workers,output,e));
    REQUIRE(find(output,"merger_optimize_step",0,row));CHECK(number(row,"first_iteration",1)&&number(row,"completed_iterations",2)&&number(row,"run_completed",1));all_fields(row,0,0,0);
    for(unsigned i=0;i<2;++i){REQUIRE(find(output,"optimizer_iteration",i,row));CHECK(number(row,"iteration",1+i)&&number(row,"start",14+2*i)&&number(row,"pre_objective",2)&&number(row,"move_policy",1));}
    REQUIRE(w.inspect_merger_automatic(merger,state,e));CHECK(state.state.progress.next_iteration==3&&state.state.progress.terminal&&state.state.progress.patience_triggered&&state.state.progress.public_add_attempts==10);
    fclose(output);output=tmpfile();REQUIRE(output&&submit(front,w,"merger_optimize_status(builder);",workers,output,e,0));
    REQUIRE(find(output,"optimizer_progress",0,row));CHECK(number(row,"next_iteration",3)&&number(row,"terminal",1)&&number(row,"patience_triggered",1)&&number(row,"move_policy",1)&&number(row,"max_moves",0));
    fclose(output);output=tmpfile();REQUIRE(output&&submit(front,w,"merger_optimize_begin(builder,1979,12,2,sampling(minimum,33554432,33554432),rounds(all_profitable,1,1,1,64,2));",workers,output,e));
    REQUIRE(find(output,"merger_optimize_begin",0,row));CHECK(number(row,"last_proper",1)&&number(row,"last_selected_leaves",2)&&number(row,"baseline_added",1)&&number(row,"alternatives_added",0));all_fields(row,0,0,0);
    REQUIRE(w.inspect_merger_automatic(merger,state,e));CHECK(state.state.operation.rounds.selection.min_leaves==2&&state.state.operation.rounds.selection.max_leaves==2&&
      state.state.operation.rounds.radii.scoring.max_moves==0&&state.state.operation.rounds.move_policy==larch3::automatic_move_policy::all_profitable);
    fclose(output);source_free(w,merger,held,&front,workers,directory,nullptr,&expected,e);}
  CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-all-script-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i==0?fc::emit(star(),g,{.memory=&memory},e):i==1?ac::ct::emit(g,{.memory=&memory},e):fc::emit(uf::source(),g,{.memory=&memory},e);
    if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  paired_star(paths[0],directory,0,1,1);paired_star(paths[0],directory,1,4,4);paired_star(paths[0],directory,0,1,1,false);
  paired_star(paths[0],directory,2,1,1);paired_star(paths[0],directory,3,1,4);paired_star(paths[0],directory,4,1,4);paired_star(paths[0],directory,5,1,1);
  source_all(paths[2],directory);refresh(paths[1],directory,1);refresh(paths[1],directory,4);session(paths[1],directory,1);session(paths[1],directory,4);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("authored ALL six-directed16/39/21 vsK4, source-policy orthogonality, refreshed19/31/20, saved chunks/status and source-free payload pass");return failures?1:0;}
