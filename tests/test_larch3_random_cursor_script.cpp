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
namespace cp=checkpoint_test;namespace ac=all_collect_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"random cursor script science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
uint64_t keyed(uint64_t seed,uint64_t id){uint64_t x=seed+0x9e3779b97f4a7c15ULL*(id+1);
  x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
uint64_t draw(uint64_t& state,uint64_t bound,uint64_t& draws){const auto threshold=(uint64_t{0}-bound)%bound;
  for(;;){if(!state)state=0x9e3779b97f4a7c15ULL;state^=state>>12;state^=state<<25;state^=state>>27;++draws;
    const uint64_t value=state*2685821657736338717ULL;if(value>=threshold)return value%bound;}}
fc::model quiet_source(){fc::model m{};m.nodes=4;for(unsigned n=1;n<4;++n)m.state[n][0]=1;m.name[2]='a';m.name[3]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;}
rf::named_tree quiet_tree(){rf::named_tree out{};auto& m=out.tree;m.slots=m.count=m.source_nodes=4;m.edge_slots=3;
  for(uint64_t n=0;n<4;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;if(n)m.nodes[n].bases[0]=1;}
  out.names[2]='a';out.names[3]='b';constexpr uint64_t parent[]{0,1,1};constexpr float weight[]{-0.0f,2,3};
  for(uint64_t e=0;e<3;++e){const auto n=e+1;m.edges[e]={parent[e],n,weight[e],true};m.nodes[n].parent=parent[e];m.nodes[n].incoming=e;m.nodes[parent[e]].children[m.nodes[parent[e]].degree++]=n;}return out;}
cp::union_model quiet_expected(uint64_t iterations){cp::union_model out{};auto m=quiet_tree();if(!rt::add_named(out,m))return {};
  for(uint64_t i=0;i<iterations;++i){for(unsigned n=0;n<10;++n){auto alt=m;if(!rt::random_apply(alt.tree,2,3)||!rt::add_named(out,alt))return {};}
    if(!rt::add_named(out,m))return {};m.tree.edges[1].weight=m.tree.edges[2].weight=1;}return out;}
struct quiet_truth{uint64_t final[10]{},src[10]{},dst[10]{},pairs[10]{};
  uint64_t total(uint64_t next)const{uint64_t n{};for(uint64_t i=0;i<next;++i)n+=pairs[i];return n;}
  bool initialize(){const auto m=quiet_tree();uint64_t state=keyed(1979,12);
    for(unsigned i=0;i<10;++i){uint64_t draws{},accepted{};for(unsigned n=0;n<100&&accepted<10;++n){src[i]=1+draw(state,3,draws);dst[i]=draw(state,4,draws);++pairs[i];if(rt::random_valid(m.tree,src[i],dst[i]))++accepted;}
      if(accepted!=10||draws!=2*pairs[i])return false;final[i]=state;}return true;}
};
constexpr uint64_t attempts[2][10]{{2,3,7,8,10,11,15,16,18,21},{9,11,12,16,17,19,20,22,23,24}},
  sources[2][10]{{6,6,9,7,6,7,8,7,8,9},{5,8,7,8,5,2,5,6,2,4}},destinations[2][10]{{9,8,5,2,7,4,9,2,9,6},{9,2,6,1,6,7,2,1,5,1}},
  scores[2][10]{{4,4,4,4,4,3,4,4,4,4},{4,3,3,3,4,4,3,4,3,3}},ua_scores[2][10]{};
rf::named_tree second_tree(){rf::named_tree out{};auto& m=out.tree;m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  constexpr uint64_t parent[]{0,1,1,3,3,4,4,7,7};constexpr float weight[]{-0.0f,2,3,1,1,1,1,8,9};constexpr uint8_t names[]{0,0,'a',0,0,'c','b',0,'d','e'};
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:names[n]?node_kind::leaf:node_kind::inner;out.names[n]=names[n];}
  m.nodes[8].bases[1]=1;constexpr unsigned colored[]{4,6,7,9};for(auto n:colored)m.nodes[n].bases[0]=m.nodes[n].bases[1]=1;
  for(uint64_t e=0;e<9;++e){const auto n=e+1;m.edges[e]={parent[e],n,weight[e],true};m.nodes[n].parent=parent[e];m.nodes[n].incoming=e;m.nodes[parent[e]].children[m.nodes[parent[e]].degree++]=n;}return out;}
// Reuse the native cursor's two literal CURRENT generations. Every directed
// alternative starts from that generation's frozen parent tree, never the last
// alternative. Genomes/partitions/weights use only pure Sankoff/union math.
bool positive_expected(unsigned iterations,cp::union_model& out){if(!iterations||iterations>2)return false;out=rt::base();
  for(unsigned i=0;i<iterations;++i){const auto base=i?second_tree():rf::initial();for(unsigned n=0;n<10;++n){auto changed=base;
    if(!rt::random_apply(changed.tree,sources[i][n],destinations[i][n]))return false;uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};
    if(!changed.tree.score(score,ua,assigned)||score!=scores[i][n]||ua!=ua_scores[i][n]||!rt::add_named(out,changed))return false;}if(!rt::add_named(out,base))return false;}return true;}
void literals(){quiet_truth truth{};REQUIRE(truth.initialize());CHECK(keyed(1979,12)==15525607012204094028ULL&&truth.final[0]==5516841673101089582ULL&&
  truth.final[4]==4616319079944411423ULL&&truth.final[8]==17714961090650387346ULL&&truth.final[9]==13765646740078806686ULL);
  const auto q=quiet_expected(10);cp::union_model first{},all{};REQUIRE(positive_expected(1,first)&&positive_expected(2,all));
  CHECK(q.nodes==4&&q.edges==3&&q.mutations()==1&&q.inputs==111&&q.source_nodes==444&&q.source_edges==333&&first.nodes==25&&first.edges==45&&first.mutations()==27&&
    all.nodes==40&&all.edges==82&&all.mutations()==42&&all.inputs==23&&all.source_nodes==231&&all.source_edges==210);}
struct inventory{larch3::object_handle held[16]{};};
larch3::workspace_options options(unsigned workers){auto p=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);p.aggregate_bytes=2048*mib;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e))return false;
  for(unsigned n=0;n<16;++n){char name[24]{};snprintf(name,sizeof name,"held%u",n);if(!w.load(name,path,held.held[n],e))return false;}return w.object_count()==16;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,unsigned workers,FILE* output,error& e,uint64_t count=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(workers,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"random cursor command error %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}CHECK(d.committed_commands==count);return true;}
bool find(FILE* f,const char* tag,uint64_t ordinal,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' '&&!ordinal--)return true;}return false;}
const char* value(const char* line,const char* key){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);return p?p+strlen(needle):nullptr;}
bool number(const char* line,const char* key,uint64_t expected){const auto* p=value(line,key);if(!p||*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);
  return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool equal=frozen.count==fitch_test::frozen::size(g);if(equal)frozen.transfer(g,nullptr,equal);
  return equal&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
larch3::random_run_options profile(bool positive){larch3::random_run_options p{};p.total_iterations=positive?2:10;p.rounds.sample_seed=p.rounds.move_seed=1979;
  p.rounds.patience=positive?4:0;p.rounds.source_bytes=p.rounds.tree_bytes=32*mib;
  if(positive)p.rounds.sampling_policy=minimum_sampling_policy::full_minimum_trees;else p.rounds.root_policy=mutation_record_root_policy::exclude_ua;return p;}
void begin_command(char (&buffer)[1536],bool positive){snprintf(buffer,sizeof buffer,
  "const unit=1048576;merger_optimize_random_begin(builder,1970+9,2000-21,3*4,sampling(%s,32*unit,32*unit),random(%s,%u,10,100));",
  positive?"minimum_uniform":"minimum_ua_free",positive?"1+1":"2*5",positive?4u:0u);}
void history(const merge_metrics& m,const cp::union_model& out){CHECK(m.graphs_added==out.inputs&&m.add_calls==out.inputs&&m.add_successes==out.inputs&&!m.add_failures&&
  m.source_nodes==out.source_nodes&&m.source_edges==out.source_edges&&m.duplicate_nodes==out.source_nodes-out.inputs-(out.nodes-1)&&m.duplicate_edges==out.source_edges-out.edges);}
void native(const larch3::resident_merger_random_chunk_report& r,bool positive,uint64_t first,uint64_t count,const quiet_truth& truth){const auto next=first+count;const auto& a=r.after;
  const auto total=positive?2u:10u;const auto rng=positive?(next==1?11330314386948589888ULL:2940876657738626175ULL):truth.final[next-1];
  CHECK(r.admitted&&r.completed&&!r.cancelled&&r.start==12&&r.first_iteration==first&&r.before.next_iteration==first&&r.resumed_previous==bool(first)&&
    r.run_completed==(next==total)&&r.chunk_limit_reached==(next<total)&&r.operation.total_iterations==total&&r.operation.rounds.patience==(positive?4u:0u)&&
    a.initialized&&!a.failed&&a.terminal==(next==total)&&a.next_iteration==next&&a.completed_iterations==next&&a.attempted_iterations==next&&a.objective_observed&&
    a.initial_rng_state==keyed(1979,12)&&a.final_rng_state==rng&&a.iteration_limit_reached==(next==total)&&!a.patience_triggered&&
    a.generated==10*next&&a.alternatives_added==a.generated&&a.baseline_added==next&&a.public_add_attempts==11*next&&
    a.attempted_pairs==(positive?(next==1?21u:45u):truth.total(next))&&a.rejected_pairs==a.attempted_pairs-10*next&&
    a.rng_draws==2*a.attempted_pairs&&a.observed_pre_iteration_objective==(positive?(next==1?5u:3u):0)&&
    a.best_observed_objective==a.observed_pre_iteration_objective&&a.idle_iterations==(positive?0:next-1));
  const auto& w=r.work;CHECK(w.completed&&w.completed_iterations==count&&w.attempted_iterations==count&&w.start==12&&w.count==1&&w.baseline_added==count&&
    w.generated==10*count&&w.public_add_attempts==11*count);
  for(uint64_t i=0;i<count;++i){const auto global=first+i;const auto& t=w.iterations[i];CHECK(t.iteration==global&&t.sample_id==12+11*global&&t.completed&&t.prepared&&
    t.objective_observed&&t.initial_sampled_mutations==(positive?(global?3u:5u):1)&&t.initial_score==(positive?(global?3u:4u):1)&&t.initial_ua_score==uint64_t(!positive)&&
    t.observed_pre_iteration_objective==(positive?(global?3u:5u):0)&&t.best_observed_objective==t.observed_pre_iteration_objective&&t.idle_iterations==(positive?0:global)&&
    t.final_rng_state==(positive?(global?2940876657738626175ULL:11330314386948589888ULL):truth.final[global])&&t.rng_draws==(positive?(global?48u:42u):2*truth.pairs[global]));}
  const auto& last=w.last;const auto& initial=last.initial;const auto& row=initial.rows[0];CHECK(last.completed&&row.id==12+11*(next-1)&&row.sampling.selected_mutations==(positive?(next==1?5u:3u):1)&&
    row.score==(positive?(next==1?4u:3u):1)&&row.ua_score==uint64_t(!positive)&&initial.preparation.minimum_mutations==(positive?(next==1?5u:3u):0)&&
    initial.preparation.minimum_mutations_including_ua==(positive?(next==1?5u:3u):1)&&initial.preparation.root_policy==(positive?mutation_record_root_policy::include_ua:mutation_record_root_policy::exclude_ua)&&
    !last.source.current_bytes&&!last.tree.current_bytes&&!last.working.current_bytes&&!last.assigned.current_bytes&&!last.controller.current_bytes);
  if(positive)for(unsigned n=0;n<10;++n){const auto& alt=last.alternatives[n];const auto i=next-1;CHECK(alt.id==13+11*i+n&&alt.ordinal==n&&alt.attempt==attempts[i][n]&&
    alt.src==sources[i][n]&&alt.dst==destinations[i][n]&&alt.score==scores[i][n]&&alt.ua_score==ua_scores[i][n]&&alt.generated&&alt.added);}
  cp::union_model out{};if(positive)REQUIRE(positive_expected(unsigned(next),out));else out=quiet_expected(next);history(w.merge,out);CHECK(w.status.nodes==out.nodes&&w.status.edges==out.edges);}
void progress(const char* line,const larch3::random_run_progress& p,uint64_t side){CHECK(number(line,"side",side)&&number(line,"initialized",p.initialized)&&
  number(line,"terminal",p.terminal)&&number(line,"failed",p.failed)&&number(line,"objective_observed",p.objective_observed)&&number(line,"patience_triggered",p.patience_triggered)&&
  number(line,"iteration_limit_reached",p.iteration_limit_reached)&&number(line,"next_iteration",p.next_iteration)&&number(line,"attempted_iterations",p.attempted_iterations)&&
  number(line,"completed_iterations",p.completed_iterations)&&number(line,"attempted_pairs",p.attempted_pairs)&&number(line,"rejected_pairs",p.rejected_pairs)&&
  number(line,"generated",p.generated)&&number(line,"alternatives_added",p.alternatives_added)&&number(line,"baseline_added",p.baseline_added)&&number(line,"public_add_attempts",p.public_add_attempts)&&
  number(line,"initial_rng_state",p.initial_rng_state)&&number(line,"final_rng_state",p.final_rng_state)&&number(line,"rng_draws",p.rng_draws)&&
  number(line,"observed_pre_iteration_objective",p.observed_pre_iteration_objective)&&number(line,"best_observed_objective",p.best_observed_objective)&&
  number(line,"idle_iterations",p.idle_iterations)&&number(line,"mutation_revision",p.mutation_revision));}
uint64_t rows(FILE* f){if(fflush(f)||fseek(f,0,SEEK_SET))return __UINT64_MAX__;char line[16384]{};uint64_t n{};while(fgets(line,sizeof line,f)){CHECK(strchr(line,'\n'));++n;}return n;}
void response(FILE* f,const larch3::resident_merger_random_chunk_report& r,bool begin){char line[16384]{};const auto& p=r.operation;const auto& w=r.work;const auto& last=w.last;
  REQUIRE(find(f,begin?"merger_optimize_random_begin":"merger_optimize_random_step",0,line));
  CHECK(number(line,"start",12)&&number(line,"total_iterations",p.total_iterations)&&number(line,"first_iteration",r.first_iteration)&&number(line,"max_iterations",p.rounds.max_iterations)&&
    number(line,"patience",p.rounds.patience)&&number(line,"sample_seed",1979)&&number(line,"move_seed",1979)&&number(line,"sampling_domain",uint64_t(p.rounds.sampling_domain))&&
    number(line,"sampling_policy",uint64_t(p.rounds.sampling_policy))&&number(line,"root_policy",uint64_t(p.rounds.root_policy))&&number(line,"chunk_limit_reached",r.chunk_limit_reached)&&
    number(line,"run_completed",r.run_completed)&&number(line,"resumed_previous",r.resumed_previous)&&number(line,"attempted_iterations",w.attempted_iterations)&&
    number(line,"completed_iterations",w.completed_iterations)&&number(line,"attempted_pairs",w.attempted_pairs)&&number(line,"rejected_pairs",w.rejected_pairs)&&
    number(line,"generated",w.generated)&&number(line,"alternatives_added",w.alternatives_added)&&number(line,"baseline_added",w.baseline_added)&&number(line,"public_add_attempts",w.public_add_attempts));
  REQUIRE(find(f,"merger_optimize_random_progress",0,line));progress(line,r.before,0);REQUIRE(find(f,"merger_optimize_random_progress",1,line));progress(line,r.after,1);
  for(uint64_t i=0;i<w.attempted_iterations;++i){const auto& t=w.iterations[i];REQUIRE(find(f,"merger_optimize_random_iteration",i,line));CHECK(number(line,"index",i)&&
    number(line,"iteration",t.iteration)&&number(line,"sample_id",t.sample_id)&&number(line,"initial_sampled_mutations",t.initial_sampled_mutations)&&number(line,"initial_score",t.initial_score)&&
    number(line,"initial_ua_score",t.initial_ua_score)&&number(line,"observed_pre_iteration_objective",t.observed_pre_iteration_objective)&&number(line,"best_observed_objective",t.best_observed_objective)&&
    number(line,"idle_iterations",t.idle_iterations)&&number(line,"attempted_pairs",t.attempted_pairs)&&number(line,"rejected_pairs",t.rejected_pairs)&&number(line,"generated",t.generated)&&
    number(line,"baseline_added",t.baseline_added)&&number(line,"alternatives_added",t.alternatives_added)&&number(line,"initial_rng_state",t.initial_rng_state)&&
    number(line,"final_rng_state",t.final_rng_state)&&number(line,"rng_draws",t.rng_draws));}
  REQUIRE(find(f,"merger_optimize_random_initial",0,line));const auto& initial=last.initial;const auto& row=initial.rows[0];CHECK(number(line,"id",row.id)&&
    number(line,"minimum_mutations",initial.preparation.minimum_mutations)&&number(line,"minimum_mutations_including_ua",initial.preparation.minimum_mutations_including_ua)&&
    number(line,"sampled_mutations",row.sampling.selected_mutations)&&number(line,"fitch_score",row.score)&&number(line,"fitch_ua_score",row.ua_score));
  REQUIRE(find(f,"merger_optimize_random_proposal",0,line));const auto& proposal=last.last_proposal;CHECK(number(line,"attempt",proposal.attempt)&&number(line,"src",proposal.src)&&
    number(line,"dst",proposal.dst)&&number(line,"initial_rng_state",proposal.initial_rng_state)&&number(line,"final_rng_state",proposal.final_rng_state)&&number(line,"rng_draws",proposal.rng_draws)&&
    number(line,"status",uint64_t(proposal.status)));
  for(uint64_t i=0;i<last.generated;++i){const auto& a=last.alternatives[i];REQUIRE(find(f,"merger_optimize_random_alternative",i,line));CHECK(number(line,"id",a.id)&&
    number(line,"ordinal",a.ordinal)&&number(line,"attempt",a.attempt)&&number(line,"src",a.src)&&number(line,"dst",a.dst)&&number(line,"score",a.score)&&number(line,"ua_score",a.ua_score)&&
    number(line,"generated",a.generated)&&number(line,"add_attempted",a.add_attempted)&&number(line,"added",a.added)&&number(line,"status",uint64_t(a.status)));}
  REQUIRE(find(f,"merger_optimize_random_baseline",0,line));CHECK(number(line,"verified",last.baseline.verified)&&number(line,"score",last.baseline.score)&&
    number(line,"ua_score",last.baseline.ua_score)&&number(line,"add_attempted",last.baseline.add_attempted)&&number(line,"added",last.baseline.added));
  REQUIRE(find(f,"merger_optimize_random_memory",0,line));CHECK(number(line,"source_current_bytes",0)&&number(line,"tree_current_bytes",0)&&number(line,"working_current_bytes",0)&&
    number(line,"assigned_current_bytes",0)&&number(line,"controller_current_bytes",0));CHECK(rows(f)==7+w.attempted_iterations+last.generated);}
void response_status(FILE* f,const larch3::resident_merger_random_status_report& s){char line[16384]{};const auto& state=s.state;const auto& p=state.operation;
  REQUIRE(find(f,"merger_optimize_random_status",0,line));CHECK(number(line,"initialized",s.initialized)&&number(line,"stale",s.stale)&&number(line,"ready",s.ready)&&number(line,"usable",s.usable)&&
    number(line,"current_revision",s.current_revision)&&number(line,"start",state.start)&&number(line,"total_iterations",p.total_iterations)&&number(line,"max_iterations",p.rounds.max_iterations)&&
    number(line,"sampling_domain",uint64_t(p.rounds.sampling_domain))&&number(line,"sampling_policy",uint64_t(p.rounds.sampling_policy))&&number(line,"root_policy",uint64_t(p.rounds.root_policy))&&
    number(line,"sample_seed",p.rounds.sample_seed)&&number(line,"move_seed",p.rounds.move_seed)&&number(line,"patience",p.rounds.patience)&&number(line,"max_alternatives",p.rounds.max_alternatives)&&
    number(line,"total_attempts",p.rounds.total_attempts));REQUIRE(find(f,"merger_optimize_random_progress",0,line));progress(line,state.progress,1);CHECK(rows(f)==2);}
void inspect(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,const larch3::random_run_options& p,const larch3::random_run_progress& expected,
    larch3::resident_merger_random_status_report& s,error& e){const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),current=main.current(),reserved=w.reserved_bytes();
  REQUIRE(w.inspect_merger_random(h,s,e));const auto& state=s.state;const auto& a=state.progress;
  CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.current_revision==a.mutation_revision&&state.start==12&&state.operation.total_iterations==p.total_iterations&&
    state.operation.rounds.patience==p.rounds.patience&&state.operation.rounds.sample_seed==1979&&state.operation.rounds.move_seed==1979&&
    state.operation.rounds.sampling_policy==p.rounds.sampling_policy&&state.operation.rounds.root_policy==p.rounds.root_policy&&a.next_iteration==expected.next_iteration&&
    a.terminal==expected.terminal&&!a.failed&&a.objective_observed&&a.generated==expected.generated&&a.public_add_attempts==expected.public_add_attempts&&a.rng_draws==expected.rng_draws&&
    a.final_rng_state==expected.final_rng_state&&a.observed_pre_iteration_objective==expected.observed_pre_iteration_objective&&a.best_observed_objective==expected.best_observed_objective&&
    a.idle_iterations==expected.idle_iterations&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&main.current()==current&&w.reserved_bytes()==reserved);
  if(a.next_iteration==1)CHECK(state.operation.rounds.max_iterations==1);}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,larch3::command_frontend* f,unsigned workers,const char* directory,const cp::union_model& expected,error& e){
  static unsigned sequence{};char saved[600]{},command[2048]{};snprintf(saved,sizeof saved,"%s/owned-%u.pb",directory,sequence++);
  for(auto g:held.held)REQUIRE(w.drop_graph(g,e));larch3::object_handle restored{};
  if(f){snprintf(command,sizeof command,"merger_publish(owned,builder);merger_retire(builder);save(owned,\"%s\");load(restored,\"%s\");drop(owned);validate(restored);",saved,saved);
    REQUIRE(submit(*f,w,command,workers,nullptr,e,6)&&w.lookup("restored",restored,e));}
  else{larch3::object_handle g{};larch3::resident_merger_prepared_publish_report pub{};larch3::resident_merger_retire_report retired{};memory_budget writer{8*mib};native_save_metrics encoded{};
    REQUIRE(w.publish_merger_prepared("owned",h,g,pub,e)&&w.retire_merger(h,retired,e)&&!retired.released.current_bytes&&w.save_graph(g,saved,writer,e,encoded)&&
      w.load("restored",saved,restored,e)&&w.drop_graph(g,e));CHECK(!writer.current()&&encoded.encoded_bytes==encoded.bytes_written);}
  const auto* g=w.graph_view(restored,e);REQUIRE(g);memory_budget scratch{16*mib};CHECK(expected.matches(*g)&&validate_semantics(*g,{.memory=&scratch},e)&&
    validate_semantics_dense(*g,{.memory=&scratch},e)&&!scratch.current()&&w.object_count()==1&&!unlink(saved));}
void paired(const char* path,const char* directory,bool positive,unsigned workers){quiet_truth truth{};REQUIRE(truth.initialize());const auto p=profile(positive);
  const uint64_t caps[4]{1,positive?1u:4u,4,1};const unsigned chunks=positive?2:4;
  cp::union_model out{};if(positive)REQUIRE(positive_expected(2,out));else out=quiet_expected(10);
  memory_budget typed_memory{64*mib},script_memory{64*mib},parse{16*mib};error e{};
  larch3::resident_merger_random_chunk_report typed[4]{};larch3::resident_merger_random_status_report copied_status{};
  {larch3::workspace w{typed_memory,options(workers)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);
    fitch_test::frozen frozen{*original};const auto current=typed_memory.current(),reserved=w.reserved_bytes();uint64_t first{};
    for(unsigned i=0;i<chunks;++i){auto& r=typed[i];if(!i)REQUIRE(w.begin_merger_random(h,12,p,r,e));else REQUIRE(w.step_merger_random(h,caps[i],r,e));
      native(r,positive,first,caps[i],truth);inspect(w,h,typed_memory,p,r.after,copied_status,e);first+=caps[i];}
    CHECK(first==p.total_iterations&&unchanged(frozen,*original)&&w.object_count()==16&&typed_memory.current()==current&&w.reserved_bytes()==reserved);
    source_free(w,h,held,nullptr,workers,directory,out,e);
    // Value-only output after MERGE and its original SOURCE owners retire.
    FILE* copied=tmpfile();REQUIRE(copied&&larch3::write_merger_random_status_response(copied,"builder",copied_status));response_status(copied,copied_status);fclose(copied);
  }CHECK(!typed_memory.current());
  {larch3::workspace w{script_memory,options(workers)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* original=w.graph_view(held.held[0],e);REQUIRE(original);
    fitch_test::frozen frozen{*original};const auto current=script_memory.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};char command[1536]{};
    for(unsigned i=0;i<chunks;++i){if(!i)begin_command(command,positive);else snprintf(command,sizeof command,"merger_optimize_step(builder,%s);",caps[i]==4?"2+2":"1");
      FILE* output=tmpfile();REQUIRE(output&&submit(f,w,command,workers,output,e));response(output,typed[i],!i);fclose(output);
      larch3::resident_merger_random_status_report s{};inspect(w,h,script_memory,p,typed[i].after,s,e);
      const auto allocations=script_memory.allocation_count(),copies=script_memory.tracked_copy_bytes();output=tmpfile();
      REQUIRE(output&&submit(f,w,"merger_optimize_status(builder);",workers,output,e,0));response_status(output,s);fclose(output);
      CHECK(script_memory.allocation_count()==allocations&&script_memory.tracked_copy_bytes()==copies&&w.object_count()==16&&script_memory.current()==current&&w.reserved_bytes()==reserved);}
    CHECK(unchanged(frozen,*original));source_free(w,h,held,&f,workers,directory,out,e);
  }CHECK(!script_memory.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-random-cursor-script-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    const bool emitted=i?ac::ct::emit(source,{.memory=&memory},e):fc::emit(quiet_source(),source,{.memory=&memory},e);if(!emitted||!save_native(source,paths[i],writer,e))return 1;}
  paired(paths[0],directory,false,1);paired(paths[1],directory,true,4);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("script random cursor actual TOTAL/P0/global progress, UA-free ten-iteration1022 draws, literal40/82/42 and source-free ownership pass");return failures?1:0;}
