#include "automatic_repeated_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rt=repeated_drift_test;namespace rf=weighted_refresh_test;namespace wt=radius_walk_test;
namespace cp=checkpoint_test;namespace ac=all_collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"random script science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
constexpr uint64_t attempts[]{2,3,7,8,11,16,21,30,32,37},sources[]{6,6,9,7,7,7,9,4,8,8},destinations[]{9,8,5,2,4,2,6,9,2,1},
  scores[]{4,4,4,4,3,4,4,2,5,5},ua_scores[]{0,0,0,0,0,0,0,0,1,1};
// Literal independent App153 stream. Each alternative applies to a fresh copy
// of the assigned parent tree; topology/genome/partition/weight union is pure.
bool expected(bool alternatives,cp::union_model& out){out=rt::base();const auto baseline=rf::initial();
  if(alternatives)for(unsigned n=0;n<10;++n){auto changed=baseline;if(!changed.tree.valid(sources[n],destinations[n]))return false;
    changed.tree.apply(sources[n],destinations[n]);uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};
    if(!changed.tree.score(score,ua,assigned)||score!=scores[n]||ua!=ua_scores[n]||!rt::add_named(out,changed))return false;}
  if(alternatives&&(out.nodes!=32||out.edges!=61||out.mutations()!=36))return false;
  return rt::add_named(out,baseline)&&out.nodes==(alternatives?33u:14u)&&out.edges==(alternatives?64u:19u)&&out.mutations()==(alternatives?37u:15u);}
void literals(){cp::union_model all{},baseline{};REQUIRE(expected(true,all)&&expected(false,baseline));
  CHECK(all.inputs==12&&all.source_nodes==121&&all.source_edges==111&&baseline.inputs==2&&baseline.source_nodes==21&&baseline.source_edges==21&&
    sources[3]==sources[5]&&destinations[3]==destinations[5]);
  // The two stored DE worlds cost5/8. Snapshot genome order puts AAA first;
  // source seed1975/id12 draws the even value below, independently selecting5.
  ac::projection raw{};for(auto a:ac::base)raw.add(a);raw.finish();uint64_t worlds{},costs[16]{};
  const uint64_t draw=larch3_test::avalanche((1975^larch3_test::avalanche(12+0x9e3779b97f4a7c15ULL))+0x9e3779b97f4a7c15ULL);
  CHECK(ac::world_scores(raw,0,costs,worlds)&&worlds==2&&costs[0]==5&&costs[1]==8&&draw==4845963460270374814ULL&&!(draw%2));}
struct inventory{larch3::object_handle held[16]{};unsigned size{};};
larch3::workspace_options options(unsigned workers,bool poison=false){auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);
  o.aggregate_bytes=2048*mib;if(poison)o.max_nodes=32;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e,unsigned count=16){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e))return false;
  for(unsigned n=0;n<count;++n){char name[32]{};snprintf(name,sizeof name,"held%u",n);if(!w.load(name,path,held.held[n],e))return false;++held.size;}return w.object_count()==count;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,unsigned workers,FILE* output,error& e,uint64_t count=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(workers,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"random script error %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}CHECK(d.committed_commands==count);return true;}
bool find(FILE* f,const char* tag,uint64_t ordinal,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' '&&!ordinal--)return true;}return false;}
const char* value(const char* line,const char* key){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);return p?p+strlen(needle):nullptr;}
bool number(const char* line,const char* key,uint64_t expected){const auto* p=value(line,key);if(!p||*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);
  return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
bool unique(const char* line,const char* key){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);return p&&!strstr(p+strlen(needle),needle);}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool equal=frozen.count==fitch_test::frozen::size(g);if(equal)frozen.transfer(g,nullptr,equal);
  return equal&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
larch3::random_round_options policy(bool alternatives,bool counted,bool all){larch3::random_round_options p{};p.sample_seed=all?1975:1979;p.move_seed=1979;
  p.max_iterations=p.patience=1;p.max_alternatives=alternatives?10:1;p.total_attempts=alternatives?100:1;p.source_bytes=p.tree_bytes=32*mib;
  if(counted)p.sampling_policy=minimum_sampling_policy::full_minimum_trees;if(all)p.sampling_domain=tree_sampling_domain::all_local;return p;}
void command(char (&buffer)[1536],bool alternatives,bool counted,bool all,bool following=false){snprintf(buffer,sizeof buffer,
  "const unit=1048576;merger_optimize_random(builder,1970+%u,2000-21,3*4,sampling(%s,32*unit,32*unit),random(1,1,%u,%u));%s",
  all?5u:9u,all?"all_local":counted?"minimum_uniform":"minimum",alternatives?10u:1u,alternatives?100u:1u,following?"drop(held0);":"");}
void history(const merge_metrics& m,const cp::union_model& out){CHECK(m.graphs_added==out.inputs&&m.add_calls==out.inputs&&m.add_successes==out.inputs&&!m.add_failures&&
  m.source_nodes==out.source_nodes&&m.source_edges==out.source_edges&&m.duplicate_nodes==out.source_nodes-out.inputs-(out.nodes-1)&&m.duplicate_edges==out.source_edges-out.edges);}
void native(const larch3::resident_merger_random_rounds_report& r,bool alternatives,bool counted,bool all,const cp::union_model& out){const auto& last=r.last;const auto& prep=last.initial.preparation;
  CHECK(r.admitted&&r.attempted&&r.completed&&!r.cancelled&&r.completed_iterations==1&&r.attempted_iterations==1&&r.iteration_limit_reached&&!r.patience_triggered&&
    r.attempted_pairs==(alternatives?37u:1u)&&r.rejected_pairs==(alternatives?27u:1u)&&r.generated==(alternatives?10u:0u)&&r.alternatives_added==r.generated&&
    r.baseline_added==1&&r.public_add_attempts==r.generated+1&&r.observed_pre_iteration_objective==(all?4u:5u)&&r.best_observed_objective==(all?4u:5u)&&
    r.iterations[0].initial_sampled_mutations==5&&r.iterations[0].initial_score==4&&!r.iterations[0].initial_ua_score&&r.iterations[0].sample_id==12&&
    prep.minimum_mutations==5&&prep.minimum_trees==uint64_t(counted)&&prep.count_scope==(counted?tree_count_scope::minimum:tree_count_scope::none)&&
    last.initial.rows[0].sampling.rng_draws==uint64_t(all)&&last.initial.rows[0].sampling.choice_groups==uint64_t(all)&&
    last.better==(alternatives?2u:0u)&&last.ties==(alternatives?6u:0u)&&last.worse==(alternatives?2u:0u)&&last.baseline.verified&&last.baseline.added&&
    !last.source.current_bytes&&!last.tree.current_bytes&&!last.working.current_bytes&&!last.assigned.current_bytes&&!last.controller.current_bytes);
  for(unsigned i=0;alternatives&&i<10;++i){const auto& a=last.alternatives[i];CHECK(a.id==13+i&&a.ordinal==i&&a.attempt==attempts[i]&&a.src==sources[i]&&a.dst==destinations[i]&&
    a.score==scores[i]&&a.ua_score==ua_scores[i]&&a.generated&&a.add_attempted&&a.added&&a.status==scored_spr_status::scored);}
  history(r.merge,out);}
void response(FILE* f,const larch3::resident_merger_random_rounds_report& r){char line[16384]{};const auto& p=r.operation;const auto& last=r.last;
  REQUIRE(find(f,"merger_optimize_random",0,line));
  CHECK(number(line,"sample_seed",p.sample_seed)&&number(line,"move_seed",p.move_seed)&&number(line,"start",r.start)&&number(line,"count",1)&&
    number(line,"max_iterations",p.max_iterations)&&number(line,"patience",p.patience)&&number(line,"max_alternatives",p.max_alternatives)&&number(line,"total_attempts",p.total_attempts)&&
    number(line,"sampling_domain",uint64_t(p.sampling_domain))&&number(line,"sampling_policy",uint64_t(p.sampling_policy))&&number(line,"root_policy",uint64_t(p.root_policy))&&
    number(line,"attempted_pairs",r.attempted_pairs)&&number(line,"rejected_pairs",r.rejected_pairs)&&number(line,"generated",r.generated)&&number(line,"alternatives_added",r.alternatives_added)&&
    number(line,"baseline_added",r.baseline_added)&&number(line,"public_add_attempts",r.public_add_attempts)&&number(line,"observed_pre_iteration_objective",r.observed_pre_iteration_objective)&&
    number(line,"best_observed_objective",r.best_observed_objective)&&number(line,"idle_iterations",r.idle_iterations)&&number(line,"initial_rng_state",r.initial_rng_state)&&
    number(line,"final_rng_state",r.final_rng_state)&&number(line,"rng_draws",r.rng_draws)&&number(line,"admitted",r.admitted)&&number(line,"completed",r.completed)&&
    number(line,"phase",uint64_t(r.status.phase))&&number(line,"problem",uint64_t(r.problem))&&number(line,"completed_iterations",r.completed_iterations)&&
    unique(line,"sampling_domain")&&unique(line,"max_alternatives")&&!value(line,"max_moves"));
  for(uint64_t i=0;i<r.attempted_iterations;++i){const auto& t=r.iterations[i];REQUIRE(find(f,"merger_optimize_random_iteration",i,line));
    CHECK(number(line,"index",i)&&number(line,"iteration",t.iteration)&&number(line,"sample_id",t.sample_id)&&number(line,"initial_sampled_mutations",t.initial_sampled_mutations)&&
      number(line,"initial_score",t.initial_score)&&number(line,"initial_ua_score",t.initial_ua_score)&&number(line,"observed_pre_iteration_objective",t.observed_pre_iteration_objective)&&
      number(line,"best_observed_objective",t.best_observed_objective)&&number(line,"idle_iterations",t.idle_iterations)&&number(line,"attempted_pairs",t.attempted_pairs)&&
      number(line,"rejected_pairs",t.rejected_pairs)&&number(line,"generated",t.generated)&&number(line,"alternatives_added",t.alternatives_added)&&number(line,"baseline_added",t.baseline_added)&&
      number(line,"public_add_attempts",t.public_add_attempts)&&number(line,"initial_rng_state",t.initial_rng_state)&&number(line,"final_rng_state",t.final_rng_state)&&number(line,"rng_draws",t.rng_draws));}
  REQUIRE(find(f,"merger_optimize_random_initial",0,line));const auto& initial=last.initial;const auto& row=initial.rows[0];
  CHECK(number(line,"id",row.id)&&number(line,"minimum_mutations",initial.preparation.minimum_mutations)&&
    number(line,"minimum_mutations_including_ua",initial.preparation.minimum_mutations_including_ua)&&number(line,"sampled_mutations",row.sampling.selected_mutations)&&
    number(line,"fitch_score",row.score)&&number(line,"fitch_ua_score",row.ua_score));
  REQUIRE(find(f,"merger_optimize_random_proposal",0,line));const auto& proposal=last.last_proposal;
  CHECK(number(line,"attempt",proposal.attempt)&&number(line,"src",proposal.src)&&number(line,"dst",proposal.dst)&&number(line,"initial_rng_state",proposal.initial_rng_state)&&
    number(line,"final_rng_state",proposal.final_rng_state)&&number(line,"rng_draws",proposal.rng_draws)&&number(line,"status",uint64_t(proposal.status)));
  for(uint64_t i=0;i<last.generated;++i){const auto& a=last.alternatives[i];REQUIRE(find(f,"merger_optimize_random_alternative",i,line));
    CHECK(number(line,"id",a.id)&&number(line,"ordinal",a.ordinal)&&number(line,"attempt",a.attempt)&&number(line,"src",a.src)&&number(line,"dst",a.dst)&&
      number(line,"generated",a.generated)&&number(line,"score",a.score)&&number(line,"ua_score",a.ua_score)&&number(line,"add_attempted",a.add_attempted)&&number(line,"added",a.added)&&
      number(line,"status",uint64_t(a.status))&&number(line,"problem",uint64_t(a.problem)));}
  REQUIRE(find(f,"merger_optimize_random_baseline",0,line));const auto& b=last.baseline;CHECK(number(line,"attempted",b.attempted)&&number(line,"verified",b.verified)&&
    number(line,"score",b.score)&&number(line,"ua_score",b.ua_score)&&number(line,"add_attempted",b.add_attempted)&&number(line,"added",b.added)&&number(line,"problem",uint64_t(b.problem)));
  REQUIRE(find(f,"merger_optimize_random_memory",0,line));
  CHECK(number(line,"source_current_bytes",0)&&number(line,"tree_current_bytes",0)&&number(line,"working_current_bytes",0)&&number(line,"assigned_current_bytes",0)&&
    number(line,"controller_current_bytes",0)&&number(line,"source_limit_bytes",last.source.limit_bytes)&&number(line,"tree_limit_bytes",last.tree.limit_bytes));
  REQUIRE(!fflush(f)&&!fseek(f,0,SEEK_SET));uint64_t rows{};while(fgets(line,sizeof line,f)){CHECK(strchr(line,'\n'));++rows;}CHECK(rows==5+r.attempted_iterations+last.generated);
}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,larch3::command_frontend* f,unsigned workers,const char* directory,const cp::union_model& expected,error& e){
  static unsigned sequence{};char saved[600]{},commands[2048]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,sequence++);
  for(unsigned i=0;i<held.size;++i)REQUIRE(w.drop_graph(held.held[i],e));larch3::object_handle restored{};
  if(f){snprintf(commands,sizeof commands,"merger_publish(owned,builder);merger_retire(builder);save(owned,\"%s\");load(restored,\"%s\");drop(owned);validate(restored);",saved,saved);
    REQUIRE(submit(*f,w,commands,workers,nullptr,e,6)&&w.lookup("restored",restored,e));}
  else{larch3::object_handle g{};larch3::resident_merger_prepared_publish_report pub{};larch3::resident_merger_retire_report retired{};memory_budget writer{8*mib};native_save_metrics encoded{};
    REQUIRE(w.publish_merger_prepared("owned",h,g,pub,e)&&w.retire_merger(h,retired,e)&&!retired.released.current_bytes&&w.save_graph(g,saved,writer,e,encoded)&&
      w.load("restored",saved,restored,e)&&w.drop_graph(g,e));CHECK(!writer.current()&&encoded.encoded_bytes==encoded.bytes_written);}
  const auto* g=w.graph_view(restored,e);REQUIRE(g);memory_budget scratch{16*mib};CHECK(expected.matches(*g)&&validate_semantics(*g,{.memory=&scratch},e)&&
    validate_semantics_dense(*g,{.memory=&scratch},e)&&!scratch.current()&&w.object_count()==1&&!unlink(saved));}
void paired(const char* path,const char* directory,unsigned workers,bool alternatives,bool counted=false,bool all=false){cp::union_model out{};REQUIRE(expected(alternatives,out));
  memory_budget typed_memory{64*mib},script_memory{64*mib},parse{16*mib};error e{};larch3::resident_merger_random_rounds_report result{};
  {larch3::workspace w{typed_memory,options(workers)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.held[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=typed_memory.current(),reserved=w.reserved_bytes();
    REQUIRE(w.collect_merger_random_rounds(h,12,policy(alternatives,counted,all),result,e));native(result,alternatives,counted,all,out);
    CHECK(unchanged(frozen,*source)&&w.object_count()==16&&typed_memory.current()==current&&w.reserved_bytes()==reserved);
    source_free(w,h,held,nullptr,workers,directory,out,e);}CHECK(!typed_memory.current());
  {larch3::workspace w{script_memory,options(workers)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.held[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=script_memory.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};char commands[1536]{};
    command(commands,alternatives,counted,all);FILE* output=tmpfile();REQUIRE(output&&submit(f,w,commands,workers,output,e));response(output,result);fclose(output);
    larch3::merger_stats status{};REQUIRE(w.inspect_merger(h,status,e));CHECK(status.nodes==out.nodes&&status.edges==out.edges&&unchanged(frozen,*source)&&
      w.object_count()==16&&script_memory.current()==current&&w.reserved_bytes()==reserved);
    source_free(w,h,held,&f,workers,directory,out,e);}CHECK(!script_memory.current()&&!parse.current());}
void preserve_prior(larch3::workspace& w,larch3::merger_handle h,const inventory& held,larch3::object_handle prior,const char* directory,error& e){
  static unsigned sequence{};char saved[600]{};snprintf(saved,sizeof saved,"%s/prior-%u.pb",directory,sequence++);larch3::resident_merger_retire_report retired{};
  REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);for(unsigned i=0;i<held.size;++i)REQUIRE(w.drop_graph(held.held[i],e));
  memory_budget writer{8*mib},scratch{16*mib};native_save_metrics encoded{};larch3::object_handle restored{};
  REQUIRE(w.save_graph(prior,saved,writer,e,encoded)&&w.load("restored",saved,restored,e)&&w.drop_graph(prior,e));const auto* source=w.graph_view(restored,e);REQUIRE(source);
  const auto base=rt::base();CHECK(base.matches(*source)&&validate_semantics(*source,{.memory=&scratch},e)&&validate_semantics_dense(*source,{.memory=&scratch},e)&&
    !writer.current()&&!scratch.current()&&w.object_count()==1&&!unlink(saved));}
void failed_prefix(const char* path,const char* directory){memory_budget typed_memory{64*mib},script_memory{64*mib},parse{16*mib};error e{};
  larch3::resident_merger_random_rounds_report result{};
  {larch3::workspace w{typed_memory,options(1,true)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e,15));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));
    const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};const auto current=typed_memory.current(),reserved=w.reserved_bytes();
    CHECK(!w.collect_merger_random_rounds(h,12,policy(true,false,false),result,e)&&e.code==errc::resource_limit&&result.admitted&&!result.completed&&
      result.attempted_iterations==1&&!result.completed_iterations&&!result.objective_observed&&result.attempted_pairs==37&&result.rejected_pairs==27&&
      result.generated==10&&result.alternatives_added==10&&!result.baseline_added&&result.public_add_attempts==11&&result.last.baseline.verified&&
      result.last.baseline.add_attempted&&!result.last.baseline.added&&result.merge.graphs_added==11&&result.merge.add_calls==12&&result.merge.add_failures==1&&
      result.status.phase==larch3::merger_phase::failed&&result.status.nodes<=32&&!result.last.source.current_bytes&&!result.last.tree.current_bytes&&
      !result.last.working.current_bytes&&!result.last.assigned.current_bytes&&!result.last.controller.current_bytes);
    for(unsigned n=0;n<10;++n){const auto& a=result.last.alternatives[n];CHECK(a.generated&&a.added&&a.id==13+n&&a.attempt==attempts[n]&&
      a.src==sources[n]&&a.dst==destinations[n]&&a.score==scores[n]&&a.ua_score==ua_scores[n]);}
    CHECK(unchanged(frozen,*original)&&w.object_count()==16&&typed_memory.current()==current&&w.reserved_bytes()==reserved);preserve_prior(w,h,held,prior,directory,e);
  }CHECK(!typed_memory.current());
  // This writer sees only a copied failed report after all native owners die.
  FILE* copied=tmpfile();REQUIRE(copied&&larch3::write_merger_optimize_random_response(copied,"builder",result));response(copied,result);fclose(copied);
  {larch3::workspace w{script_memory,options(1,true)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e,15));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));
    const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};const auto current=script_memory.current(),reserved=w.reserved_bytes();
    larch3::command_frontend f{parse};char commands[1536]{};command(commands,true,false,false,true);FILE* output=tmpfile();REQUIRE(output);
    larch3::dispatch_result d{};REQUIRE(f.begin(text(commands),e)&&f.refine(1,e)==larch3::parse_status::ready);
    CHECK(!f.dispatch(w,output,d,e)&&e.code==errc::resource_limit&&d.committed_commands==1);CHECK(!fflush(output)&&!fseek(output,0,SEEK_END)&&!ftell(output));fclose(output);
    larch3::merger_stats status{};REQUIRE(w.inspect_merger(h,status,e));larch3::object_handle still_held{};
    CHECK(status.phase==larch3::merger_phase::failed&&status.nodes<=32&&status.problem==result.status.problem&&w.lookup("held0",still_held,e)&&
      unchanged(frozen,*original)&&w.object_count()==16&&script_memory.current()==current&&w.reserved_bytes()==reserved);
    preserve_prior(w,h,held,prior,directory,e);
  }CHECK(!script_memory.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-random-script-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};if(!ac::ct::emit(source,{.memory=&memory},e)||!save_native(source,path,writer,e))return 1;}
  paired(path,directory,1,true);paired(path,directory,4,true,true);paired(path,directory,1,false);paired(path,directory,1,false,false,true);failed_prefix(path,directory);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("script random outer typed/literal payloads, selected source objectives, native baseline-last failure and source-free ownership pass");return failures?1:0;}
