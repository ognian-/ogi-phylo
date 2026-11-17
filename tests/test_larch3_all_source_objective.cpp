#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "minimum_sampling_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ac=all_collect_test;namespace rf=weighted_refresh_test;namespace wt=radius_walk_test;namespace mt=minimum_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"ALL-source original objective science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
// The stored worlds differ only in the DE internal genome/edge weights.
// Both have this literal leaf topology; Sankoff independently assigns score4.
rf::named_tree world(unsigned choice){rf::named_tree out{};auto& t=out.tree;t.slots=t.count=t.source_nodes=10;t.edge_slots=9;
  const uint64_t roles[]{0,1,2,3,5,4,7,choice?10u:6u,8,9},parent[]{0,0,1,1,3,3,5,5,7,7};
  const float weight[]{-0.0f,2,3,5,4,7,choice?10.0f:6.0f,choice?11.0f:8.0f,choice?12.0f:9.0f};
  for(uint64_t n=0;n<10;++n){t.active[n]=n;t.nodes[n].active=true;t.nodes[n].kind=!n?node_kind::ua:ac::roles[roles[n]].name?node_kind::leaf:node_kind::inner;
    out.names[n]=ac::roles[roles[n]].name;for(unsigned s=0;s<3;++s)t.nodes[n].bases[s]=ac::roles[roles[n]].states[s];
    if(n){const auto e=n-1,p=parent[n];t.edges[e]={p,n,weight[e],true};t.nodes[n].parent=p;t.nodes[n].incoming=e;t.nodes[p].children[t.nodes[p].degree++]=n;}}
  return out;}
void literals(){ac::projection source{};for(auto edge:ac::base)source.add(edge);source.finish();uint64_t costs[16]{},count{};
  REQUIRE(ac::world_scores(source,0,costs,count));CHECK(count==2&&costs[0]==5&&costs[1]==8);
  constexpr uint64_t fresh_roles[]{0,1,2,11,5,12,7,13,8,9};
  for(unsigned i=0;i<2;++i){const auto raw=world(i);uint64_t stored{};for(uint64_t n=1;n<10;++n)for(unsigned s=0;s<3;++s)
      stored+=raw.tree.nodes[n].bases[s]!=raw.tree.nodes[raw.tree.nodes[n].parent].bases[s];
    uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(raw.tree.score(score,ua,assigned));CHECK(stored==costs[i]&&score==4&&!ua);
    for(uint64_t n=0;n<10;++n)for(unsigned s=0;s<3;++s)CHECK(assigned[n][s]==ac::roles[fresh_roles[n]].states[s]);}
  const auto current=ac::prefix(0);REQUIRE(ac::world_scores(current,0,costs,count));uint64_t minimum=__UINT64_MAX__,optimal{};
  for(uint64_t i=0;i<count;++i)if(costs[i]<minimum){minimum=costs[i];optimal=1;}else if(costs[i]==minimum)++optimal;
  CHECK(current.nodes==14&&current.count==19&&current.mutations==15&&count==3&&minimum==4&&optimal==1);}
struct inventory{larch3::object_handle held[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&saved.live==g.memory->current()&&!memcmp(&saved.metrics,&g.metrics,sizeof saved.metrics)&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof saved.genomes);}
larch3::automatic_round_options policy(tree_sampling_domain domain){larch3::automatic_round_options p{};p.sample_seed=1975;p.max_iterations=1;p.patience=1;
  p.source_bytes=p.initial_tree_bytes=32*mib;p.sampling_domain=domain;p.selection.switch_after=__UINT64_MAX__;p.selection.selection_seed=1979;p.selection.radius=2;p.selection.pair_cap=64;
  // Reference's nonzero node penalty enables full cost filtering; every
  // nonnegative novelty cost is rejected in both implementations.
  p.radii.max_stages=1;p.radii.refresh_whole=false;auto& s=p.radii.scoring;s.parsimony_coefficient=0;s.novelty_coefficient=1;s.delta_ceiling=-1;s.max_moves=1;s.query_bytes=16*mib;s.scan_lanes=4;
  s.evaluation_lanes=1;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;p.explicit_scan_lanes=p.explicit_scoring=true;return p;}
uint64_t objective(tree_sampling_domain domain,uint64_t iteration){return domain==tree_sampling_domain::minimum_records&&!iteration?5:4;}
uint64_t stop(tree_sampling_domain domain){return domain==tree_sampling_domain::minimum_records?3:2;}
void history(const merge_metrics& m,uint64_t baselines){CHECK(m.graphs_added==1+baselines&&m.add_calls==1+baselines&&m.add_successes==1+baselines&&!m.add_failures&&
  m.source_nodes==11+10*baselines&&m.source_edges==12+9*baselines&&m.duplicate_nodes==9*baselines-3&&m.duplicate_edges==9*baselines-7);}
void closed(const larch3::resident_merger_auto_rounds_report& n,uint64_t count){const auto& d=n.last.last;const auto& c=d.common;
  CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!c.controller.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&
    !d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes&&d.queries&&!n.alternatives_added&&!n.refresh_completed);
  for(uint64_t i=0;i<count;++i)CHECK(!n.initial_trees[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes&&!d.query[i].current_bytes);}
void successful(const larch3::resident_merger_auto_rounds_report& n,tree_sampling_domain domain,uint64_t first,uint64_t iterations){
  const auto last=first+iterations-1;CHECK(n.attempted&&n.completed&&!n.cancelled&&n.problem==errc::none&&n.count==1&&n.start==12&&n.attempted_iterations==iterations&&
    n.completed_iterations==iterations&&n.objective_observed&&n.observed_pre_iteration_objective==objective(domain,last)&&n.best_observed_objective==objective(domain,last)&&
    n.idle_iterations==uint64_t(first+iterations==stop(domain))&&n.baseline_added==iterations&&n.public_add_attempts==iterations&&n.completed_stages==iterations&&n.status.nodes==14&&n.status.edges==19);
  for(uint64_t local=0;local<iterations;++local){const auto global=first+local;const auto& t=n.iterations[local];CHECK(t.attempted&&t.prepared&&t.collector_entered&&t.completed&&
      t.iteration==global&&t.start==12+global&&t.objective_observed&&t.observed_pre_iteration_objective==objective(domain,global)&&t.initial_score[0]==4&&!t.initial_ua_score[0]&&
      t.best_observed_objective==objective(domain,global)&&t.idle_iterations==uint64_t(global+1==stop(domain))&&t.baseline_added==1&&!t.alternatives_added&&t.public_add_attempts==1);}
  const auto& initial=n.initial;const auto& row=initial.rows[0];const auto& c=n.last.last.common;CHECK(initial.complete&&initial.snapshot.nodes==(last?14u:11u)&&initial.snapshot.edges==(last?19u:12u)&&
    initial.preparation.minimum_mutations==(last?4u:5u)&&initial.preparation.minimum_mutations_including_ua==(last?4u:5u)&&row.id==12+last&&row.score==4&&!row.ua_score&&
    (row.sampling.selected_mutations==4||row.sampling.selected_mutations==5||row.sampling.selected_mutations==8)&&c.rows[0].whole&&!c.rows[0].proper&&
    c.phase.jobs[0].id==row.id&&c.phase.jobs[0].search.baseline_score==4&&n.last.last.evaluated[0]==2&&!n.last.last.negative[0]&&!n.last.last.selected_count[0]&&
    n.last.last.cost_last[0].complete&&n.last.last.cost_last[0].cost==2&&n.last.last.cost_last[0].query.novel_partitions==2&&n.last.last.queries==2);
  history(n.merge,first+iterations);closed(n,1);}
void chunk(const larch3::resident_merger_auto_chunk_report& r,tree_sampling_domain domain,uint64_t iteration){const auto next=iteration+1;const bool terminal=next==stop(domain);
  CHECK(r.admitted&&r.completed&&!r.cancelled&&r.problem==errc::none&&r.start==12&&r.count==1&&r.first_iteration==iteration&&r.before.next_iteration==iteration&&
    r.operation.total_iterations==4&&r.operation.rounds.sampling_domain==domain&&r.operation.rounds.patience==1&&r.run_completed==terminal&&r.chunk_limit_reached==!terminal&&
    r.resumed_previous==(iteration!=0)&&r.after.initialized&&!r.after.failed&&r.after.terminal==terminal&&r.after.next_iteration==next&&r.after.objective_observed&&
    r.after.best_observed_objective==objective(domain,iteration)&&r.after.idle_iterations==uint64_t(terminal)&&r.after.public_add_attempts==next&&
    r.after.attempted_iterations==next&&r.after.completed_iterations==next&&r.after.patience_triggered==terminal&&!r.after.iteration_limit_reached&&!r.after.pending_resume);
  successful(r.work.rounds,domain,iteration,1);}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* output,error& e,uint64_t commits=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"ALL objective command failed %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}CHECK(d.committed_commands==commits);return true;}
bool find(FILE* f,const char* tag,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);if(!p)return false;p+=strlen(needle);
  if(*p<'0'||*p>'9')return false;char* end{};const auto value=strtoull(p,&end,10);return value==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
void progress(const char* line,tree_sampling_domain domain,uint64_t next){const bool terminal=next==stop(domain);CHECK(number(line,"initialized",1)&&number(line,"next_iteration",next)&&
  number(line,"total_iterations",4)&&number(line,"terminal",terminal)&&number(line,"failed",0)&&number(line,"objective_observed",1)&&number(line,"best_objective",objective(domain,next-1))&&
  number(line,"idle_iterations",terminal)&&number(line,"patience",1)&&number(line,"patience_triggered",terminal)&&number(line,"iteration_limit_reached",0)&&number(line,"public_add_attempts",next));}
void inspect(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,tree_sampling_domain domain,uint64_t next,bool scripted,error& e){const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),reserved=w.reserved_bytes();
  larch3::resident_merger_optimize_status_report s{};REQUIRE(w.inspect_merger_automatic(h,s,e));const auto& p=s.state.operation;const auto& a=s.state.progress;
  CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.current_revision==a.mutation_revision&&s.state.start==12&&s.state.count==1&&p.total_iterations==4&&p.rounds.sampling_domain==domain&&
    p.rounds.radii.scoring.parsimony_coefficient==0&&p.rounds.radii.scoring.novelty_coefficient==1&&p.rounds.radii.scoring.query_bytes==16*mib&&p.rounds.radii.scoring.delta_ceiling==-1&&p.rounds.radii.refresh_whole==scripted&&
    a.next_iteration==next&&a.terminal==(next==stop(domain))&&!a.failed&&a.objective_observed&&a.best_observed_objective==objective(domain,next-1)&&
    a.idle_iterations==uint64_t(a.terminal)&&a.public_add_attempts==next&&a.patience_triggered==a.terminal&&!a.iteration_limit_reached&&
    current==main.current()&&allocations==main.allocation_count()&&copies==main.tracked_copy_bytes()&&reserved==w.reserved_bytes());}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,uint64_t baselines,error& e){for(auto input:held.held)REQUIRE(w.drop_graph(input,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,published,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);history(published.common.merge,baselines);
  const auto* g=w.graph_view(owned,e);REQUIRE(g);memory_budget scratch{16*mib},writer{8*mib};CHECK(ac::science(*g,ac::prefix(0))&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));
  static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(ac::science(*g,ac::prefix(0))&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e)&&
    !scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&w.object_count()==1&&!unlink(path));}
void saved_pair(const char* path,const char* directory,tree_sampling_domain domain,const char* mode){const bool profiles[]{false,true};
  for(bool scripted:profiles){memory_budget main{64*mib},parse{16*mib};error e{};
    {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.held[0],e);REQUIRE(source);
      fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};larch3::automatic_run_options p{};p.total_iterations=4;p.rounds=policy(domain);
      for(uint64_t i=0;i<stop(domain);++i){if(!scripted){larch3::resident_merger_auto_chunk_report r{};if(!i)REQUIRE(w.begin_merger_automatic(h,12,p,r,e));else REQUIRE(w.step_merger_automatic(h,1,r,e));chunk(r,domain,i);}
        else{char command[1024]{};if(!i)snprintf(command,sizeof command,"merger_optimize_begin(builder,1975,12,0,sampling(%s,33554432,33554432),rounds(4,1,1,64,0,execution(4,1,4194304,16777216,scoring(0,1,16777216))));",mode);
          else snprintf(command,sizeof command,"merger_optimize_step(builder,1);");FILE* output=tmpfile();REQUIRE(output&&submit(f,w,command,output,e));char line[16384]{};
          REQUIRE(find(output,i?"merger_optimize_step":"merger_optimize_begin",line));CHECK(number(line,"first_iteration",i)&&number(line,"run_completed",i+1==stop(domain))&&
            number(line,"baseline_added",1)&&number(line,"alternatives_added",0)&&number(line,"public_add_attempts",1));REQUIRE(find(output,"optimizer_progress",line));progress(line,domain,i+1);
          REQUIRE(find(output,"optimizer_iteration",line));CHECK(number(line,"iteration",i)&&number(line,"start",12+i)&&number(line,"pre_objective",objective(domain,i))&&
            number(line,"best_objective",objective(domain,i))&&number(line,"idle_iterations",i+1==stop(domain)));fclose(output);
          output=tmpfile();REQUIRE(output&&submit(f,w,"merger_optimize_status(builder);",output,e,0));REQUIRE(find(output,"optimizer_progress",line));progress(line,domain,i+1);fclose(output);}
        inspect(w,h,main,domain,i+1,scripted,e);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));}
      source_free(w,h,held,directory,stop(domain),e);
    }CHECK(!main.current()&&!parse.current());}}
// Emit only the already frozen first-alternative union, with its literal
// genomes/partitions/weights. This local source distinguishes batch rows.
bool emit_mixed(graph& g,const load_options& o,error& e){const auto p=ac::prefix(1);fc::model m{};uint64_t map[25]{};
  for(unsigned role=0;role<25;++role)if(p.present[role]){const auto n=m.nodes++;map[role]=n;m.name[n]=ac::roles[role].name;
    for(unsigned s=0;s<3;++s)m.state[n][s]=ac::roles[role].states[s];}
  for(uint64_t edge=0;edge<p.count;++edge){const auto& a=p.edges[edge];uint64_t clade{};for(auto part:ac::roles[a.parent].parts)if(part&&ac::less(part,ac::mask(a.child)))++clade;
    fc::add(m,map[a.parent],map[a.child],clade,a.weight);}return fc::emit(m,g,o,e);}
bool sampled_score(const graph& source,const mt::tree& selected,uint64_t& score){wt::model t{};t.slots=t.count=t.source_nodes=selected.node_count;t.edge_slots=selected.edge_count;
  if(t.count>wt::capacity)return false;
  for(uint64_t n=0;n<t.count;++n){const auto original=selected.nodes[n];t.active[n]=n;t.nodes[n].active=true;t.nodes[n].kind=source.nodes[original].kind;
    for(unsigned s=0;s<3;++s)t.nodes[n].bases[s]=fitch_test::base(source,original,int32_t(s+1));}
  for(uint64_t edge=0;edge<t.edge_slots;++edge){const auto& a=source.edges[selected.edges[edge]];uint64_t p{},c{};
    while(p<t.count&&selected.nodes[p]!=a.parent)++p;while(c<t.count&&selected.nodes[c]!=a.child)++c;if(p==t.count||c==t.count)return false;
    t.edges[edge]={p,c,a.weight,true};t.nodes[c].parent=p;t.nodes[c].incoming=edge;t.nodes[p].children[t.nodes[p].degree++]=c;}
  uint64_t ua{};int32_t assigned[wt::capacity][3]{};return t.score(score,ua,assigned)&&!ua;}
void batch(const char* path,const char* directory){memory_budget main{64*mib},scratch{16*mib},writer{8*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
    REQUIRE(w.load("input",path,input,e)&&w.begin_merger("builder",input,h,begin,e)&&w.drop_graph(input,e));
    // Oracle IDs belong to CURRENT's canonical snapshot, not the authored
    // input's role order. This replaces one of the sixteen retained inputs.
    larch3::resident_merger_prepared_publish_report oracle{};REQUIRE(w.publish_merger_prepared("held0",h,held.held[0],oracle,e));
    for(unsigned i=1;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held.held[i],e));}
    const auto* source=w.graph_view(held.held[0],e);REQUIRE(source);CHECK(ac::science(*source,ac::prefix(1))&&w.object_count()==16);
    fitch_test::frozen frozen{*source};mt::worlds worlds{};REQUIRE(worlds.enumerate(*source));CHECK(worlds.count==4&&worlds.minimum()==3);
    constexpr uint64_t raw[]{4,8,3,8},fresh[]{4,4,3,4},draws[]{1,2,1,2};mt::tree expected[4]{};
    for(uint64_t i=0;i<4;++i){uint64_t score{};REQUIRE(mt::oracle(*source,worlds,1979,12+i,expected[i],false)&&sampled_score(*source,expected[i],score));
      CHECK(expected[i].cost==raw[i]&&expected[i].draws==draws[i]&&score==fresh[i]);}
    auto p=policy(tree_sampling_domain::all_local);p.sample_seed=1979;const auto current=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_auto_rounds_report n{};
    REQUIRE(w.collect_merger_auto_rounds(h,12,4,p,n,e));const auto& trace=n.iterations[0];CHECK(n.completed&&n.iteration_limit_reached&&!n.patience_triggered&&n.completed_iterations==1&&
      n.observed_pre_iteration_objective==3&&n.best_observed_objective==3&&!n.idle_iterations&&trace.observed_pre_iteration_objective==3&&trace.initial_score[0]==4&&
      trace.initial_score[1]==4&&trace.initial_score[2]==3&&trace.initial_score[3]==4&&n.baseline_added==4&&n.public_add_attempts==4&&n.completed_stages==1&&
      n.initial.preparation.minimum_mutations==3&&n.initial.snapshot.nodes==17&&n.initial.snapshot.edges==26&&n.status.nodes==17&&n.status.edges==26&&
      n.merge.graphs_added==5&&n.merge.source_nodes==57&&n.merge.source_edges==62&&n.merge.duplicate_nodes==36&&n.merge.duplicate_edges==36&&!n.merge.add_failures);
    for(uint64_t i=0;i<4;++i)CHECK(n.initial.rows[i].id==12+i&&n.initial.rows[i].score==fresh[i]&&trace.initial_score[i]==fresh[i]&&trace.initial_sampled_mutations[i]==raw[i]&&
      mt::observations(n.initial.rows[i].sampling,expected[i])&&n.last.last.common.rows[i].whole&&!n.last.last.common.rows[i].proper&&!n.last.last.selected_count[i]);
    closed(n,4);CHECK(current==main.current()&&reserved==w.reserved_bytes()&&w.object_count()==16&&unchanged(frozen,*source));
    for(auto input:held.held)REQUIRE(w.drop_graph(input,e));larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("owned",h,owned,published,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);const auto* g=w.graph_view(owned,e);REQUIRE(g);
    CHECK(ac::science(*g,ac::prefix(1))&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));
    char saved[600]{};snprintf(saved,sizeof saved,"%s/mixed.pb",directory);native_save_metrics encoded{};
    REQUIRE(w.save_graph(owned,saved,writer,e,encoded)&&w.load("restored",saved,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
    CHECK(ac::science(*g,ac::prefix(1))&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e)&&
      !scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(saved));
  }CHECK(!main.current()&&!scratch.current()&&!writer.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-all-source-objective-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?emit_mixed(g,{.memory=&memory},e):ac::ct::emit(g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  saved_pair(paths[0],directory,tree_sampling_domain::all_local,"all_local");saved_pair(paths[0],directory,tree_sampling_domain::all_uniform,"all_uniform");
  saved_pair(paths[0],directory,tree_sampling_domain::minimum_records,"minimum");batch(paths[1],directory);for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("automatic ALL-source patience observes original fresh Fitch rows; native/script stopping, mixed-row minimum and owned literal payloads pass");return failures?1:0;}
