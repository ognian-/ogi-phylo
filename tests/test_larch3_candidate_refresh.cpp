#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ac=all_collect_test;namespace rf=weighted_refresh_test;namespace wr=weighted_radii_test;
namespace wt=radius_walk_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"candidate-presence refresh science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct prediction{uint64_t pairs{},valid{},candidates{},last{},last_novelty{};};
bool predict(uint64_t radius,prediction& p){p={};const auto base=rf::initial();wr::membership prefix{};if(!prefix.add(base.tree))return false;
  uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};if(!base.tree.score(score,ua,assigned)||score!=4||ua)return false;
  wt::pair pairs[wt::pair_capacity]{};size_t count{};if(!base.tree.enumerate(radius,pairs,count))return false;p.pairs=count;
  constexpr uint64_t novelty[]{2,3,3,3,2,3};
  for(uint64_t i=0;i<count;++i)if(pairs[i].valid){++p.valid;if(pairs[i].score>=score)continue;auto changed=base;
    changed.tree.apply(pairs[i].src,pairs[i].dst);const auto n=prefix.novelty(changed.tree);if(p.candidates==6)return false;
    if(radius==4&&n!=novelty[p.candidates])return false;if(radius==2&&n!=2)return false;
    ++p.candidates;p.last=i;p.last_novelty=n;}
  return p.candidates==(radius==2?2u:6u);}
void literals(){prediction two{},four{};REQUIRE(predict(2,two)&&predict(4,four));CHECK(two.pairs==20&&two.valid==12&&two.candidates==2&&four.pairs==32&&four.valid==24&&four.candidates==6);
  const auto result=ac::prefix(0);uint64_t scores[16]{},worlds{},best=__UINT64_MAX__,optimal{};REQUIRE(ac::world_scores(result,0,scores,worlds));
  for(uint64_t i=0;i<worlds;++i)if(scores[i]<best){best=scores[i];optimal=1;}else if(scores[i]==best)++optimal;
  CHECK(result.nodes==14&&result.count==19&&result.mutations==15&&worlds==3&&best==4&&optimal==1);
  const auto initial=rf::initial();rf::named_tree fresh{};REQUIRE(rf::canonical_fitch(initial,fresh));CHECK(fresh.tree.count==10&&fresh.tree.edge_slots==9);
  for(uint64_t n=0;n<10;++n)CHECK(fresh.names[n]==initial.names[n]&&fresh.tree.nodes[n].parent==initial.tree.nodes[n].parent&&
    !memcmp(fresh.tree.nodes[n].bases,initial.tree.nodes[n].bases,sizeof initial.tree.nodes[n].bases));
}
struct inventory{larch3::object_handle held[16]{};};
larch3::workspace_options options(unsigned workers){auto p=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);p.aggregate_bytes=2048*mib;return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return w.object_count()==16;}
larch3::automatic_run_options policy(unsigned coefficient){larch3::automatic_run_options p{};p.total_iterations=2;auto& r=p.rounds;
  r.sample_seed=1979;r.max_iterations=1;r.patience=4;r.source_bytes=r.initial_tree_bytes=32*mib;r.sampling_policy=minimum_sampling_policy::full_minimum_trees;
  r.root_policy=mutation_record_root_policy::exclude_ua;r.selection.switch_after=__UINT64_MAX__;r.selection.selection_seed=1979;r.selection.radius=2;r.selection.pair_cap=64;
  r.radii.max_stages=2;r.radii.refresh_whole=true;r.radii.refresh_seed=1979;r.radii.refresh_source_bytes=32*mib;
  // The strict domain has two R2 recipes before either zero or positive cost rejects them.
  r.radii.scoring.parsimony_coefficient=0;r.radii.scoring.novelty_coefficient=int32_t(coefficient);r.radii.scoring.delta_ceiling=-1;
  r.radii.scoring.query_bytes=coefficient?16*mib:0;return p;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool equal=frozen.count==fitch_test::frozen::size(g);if(equal)frozen.transfer(g,nullptr,equal);
  return equal&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,unsigned workers,FILE* output,error& e,uint64_t count=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(workers,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"candidate refresh command error %u/%llu %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message);return false;}CHECK(d.committed_commands==count);return true;}
bool find(FILE* f,const char* tag,uint64_t ordinal,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' '&&!ordinal--)return true;}return false;}
const char* value(const char* line,const char* key){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);return p?p+strlen(needle):nullptr;}
bool number(const char* line,const char* key,uint64_t expected){const auto* p=value(line,key);if(!p||*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);
  return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
uint64_t rows(FILE* f){if(fflush(f)||fseek(f,0,SEEK_SET))return __UINT64_MAX__;char line[16384]{};uint64_t n{};while(fgets(line,sizeof line,f)){CHECK(strchr(line,'\n'));++n;}return n;}
void history(const merge_metrics& m,uint64_t baselines){CHECK(m.graphs_added==1+baselines&&m.add_calls==1+baselines&&m.add_successes==1+baselines&&!m.add_failures&&
  m.source_nodes==11+10*baselines&&m.source_edges==12+9*baselines&&m.duplicate_nodes==9*baselines-3&&m.duplicate_edges==9*baselines-7);}
void native(const larch3::resident_merger_auto_chunk_report& r,unsigned coefficient,unsigned workers){const auto& n=r.work.rounds;const auto& ladder=n.last;
  const auto& detail=ladder.last;const auto& c=detail.common;const auto& refresh=ladder.last_refresh;const auto& row=refresh.rows[0];
  CHECK(r.admitted&&r.completed&&!r.cancelled&&r.problem==errc::none&&r.start==12&&r.count==1&&!r.first_iteration&&r.chunk_limit_reached&&!r.run_completed&&!r.resumed_previous&&
    r.after.initialized&&!r.after.terminal&&!r.after.failed&&r.after.next_iteration==1&&r.after.objective_observed&&r.after.best_observed_objective==5&&!r.after.idle_iterations&&
    r.after.attempted_iterations==1&&r.after.completed_iterations==1&&r.after.public_add_attempts==2&&!r.after.pending_resume&&
    n.completed&&n.attempted_iterations==1&&n.completed_iterations==1&&n.baseline_added==2&&!n.alternatives_added&&n.public_add_attempts==2&&n.completed_stages==2&&n.refresh_completed==1&&
    n.objective_observed&&n.observed_pre_iteration_objective==5&&n.best_observed_objective==5&&!n.idle_iterations&&n.status.nodes==14&&n.status.edges==19);
  const auto& trace=n.iterations[0];CHECK(trace.attempted&&trace.prepared&&trace.collector_entered&&trace.completed&&trace.iteration==0&&trace.start==12&&
    trace.observed_pre_iteration_objective==5&&trace.initial_sampled_mutations[0]==5&&trace.initial_score[0]==4&&!trace.initial_ua_score[0]&&trace.initial_minimum_trees==1&&
    trace.initial_count_scope==tree_count_scope::minimum&&trace.baseline_added==2&&!trace.alternatives_added&&trace.public_add_attempts==2&&trace.refresh_completed==1);
  CHECK(n.initial.preparation.minimum_mutations==5&&n.initial.preparation.minimum_mutations_including_ua==5&&n.initial.rows[0].id==12&&
    ladder.completed&&ladder.attempted_stages==2&&ladder.completed_stages==2&&ladder.stage_limit_reached&&!ladder.radius_bound_reached&&
    ladder.baseline_added==2&&!ladder.alternatives_added&&ladder.public_add_attempts==2&&ladder.refresh_attempts==1&&ladder.refresh_completed==1&&
    ladder.source_generation[0]==1&&ladder.working_initializations[0]==2&&ladder.temporary_initializations[0]==1&&ladder.private_whole_source[0]&&ladder.working_ready[0]&&
    ladder.depth[0]==4&&ladder.radius_bound[0]==8&&ladder.retired_work[0].generations==1);
  for(uint64_t s=0;s<2;++s){prediction p{};REQUIRE(predict(uint64_t{2}<<s,p));const uint64_t kept=coefficient?(s?3:2):1;const auto& stage=ladder.stages[s];CHECK(stage.index==s&&stage.radius==(uint64_t{2}<<s)&&stage.attempted&&
      stage.completed&&!stage.cancelled&&stage.active_count==1&&stage.active[0]&&stage.source_generation[0]==s&&stage.initial_node_slots[0]==10&&
      stage.baseline_added==1&&!stage.alternatives_added&&stage.public_add_attempts==1&&stage.pairs==p.pairs&&stage.scored_pairs==p.valid&&stage.scan_queries==p.valid+1&&
      stage.evaluated==kept&&!stage.negative&&!stage.selected&&stage.evaluation_batches==kept&&!stage.import_batches&&
      stage.novelty_queries==(coefficient?kept:0)&&bool(stage.partition_prefix)==bool(coefficient));}
  prediction last{};REQUIRE(predict(4,last));CHECK(last.last==30&&last.last_novelty==3);
  // R4 raw order starts12,10,11: NC0 keeps12; NC1 ends at11 with novelty3.
  const uint64_t kept=coefficient?3:1;const auto& cost=detail.cost_last[0];CHECK(detail.evaluation_complete&&detail.evaluated[0]==kept&&!detail.negative[0]&&!detail.selected_count[0]&&
    detail.evaluation_batches_attempted==kept&&detail.evaluation_batches_verified==kept&&detail.evaluation_batches_completed==kept&&detail.queries==(coefficient?kept:0)&&
    detail.captured==bool(coefficient)&&bool(detail.partition_prefix)==bool(coefficient)&&cost.attempted&&cost.complete&&!cost.negative&&
    cost.query.novel_partitions==(coefficient?3u:0u)&&cost.cost==int64_t(coefficient*3)&&
    detail.shortlist_applied&&detail.shortlist_limit==(coefficient?3u:1u)&&detail.eligible_candidates[0]==6&&detail.shortlisted_candidates[0]==kept&&
    detail.evaluation_last.rank==kept-1&&detail.evaluation_last.jobs[0].selected.candidate_index==(coefficient?11u:12u)&&detail.evaluation_last.jobs[0].begun&&detail.evaluation_last.jobs[0].rolled_back&&
    c.phase.jobs[0].id==12&&c.phase.jobs[0].search.baseline_score==4&&!c.phase.jobs[0].search.baseline_ua_score&&c.phase.radius==4&&c.rows[0].whole&&!c.rows[0].proper&&
    c.baseline_added==1&&!c.alternatives_added&&!c.replay_batches_attempted&&!c.replay_batches_verified&&!c.replay_batches_completed);
  CHECK(refresh.attempted&&refresh.complete&&!refresh.cancelled&&refresh.trigger_stage==0&&refresh.next_radius==4&&refresh.generation==1&&refresh.count==1&&
    refresh.snapshot.complete&&refresh.snapshot.validated&&refresh.snapshot.nodes==14&&refresh.snapshot.edges==19&&refresh.snapshot.mutations==15&&
    refresh.preparation.prepared&&refresh.preparation.minimum_mutations==4&&refresh.preparation.minimum_mutations_including_ua==4&&refresh.preparation.minimum_trees==1&&
    refresh.preparation.count_scope==tree_count_scope::minimum&&refresh.preparation.root_policy==mutation_record_root_policy::exclude_ua&&
    row.active&&row.assigned&&row.initialized&&row.controlled&&row.id==13&&row.generation==1&&row.score==4&&!row.ua_score&&row.sampling.selected_nodes==10&&row.sampling.selected_edges==9&&
    row.sampling.selected_mutations==4&&!row.sampling.rng_draws&&row.old_depth==4&&row.new_depth==4&&row.old_bound==8&&row.new_bound==8&&
    row.temporary_working.node_slots==10&&row.temporary_working.edge_slots==9&&!row.temporary_working.trial_started&&
    !n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&
    !c.extracted[0].current_bytes&&!detail.query[0].current_bytes&&!ladder.refresh_source.current_bytes&&!detail.parallel.working.current_bytes&&!detail.parallel.scoring.current_bytes&&
    ladder.refresh_source.allocations&&c.extracted[0].allocations&&detail.query[0].limit_bytes==(coefficient?16*mib:0));
  if(workers==1)CHECK(ladder.retired_work[0].node_slots==23&&ladder.retired_work[0].edge_slots==61&&ladder.retired_work[0].trial_started==13&&
    c.phase.jobs[0].working.node_slots==35&&c.phase.jobs[0].working.edge_slots==109&&c.phase.jobs[0].working.trial_started==25);
  CHECK(!c.phase.jobs[0].working.trial_committed&&c.phase.jobs[0].working.trial_rolled_back==c.phase.jobs[0].working.trial_started);history(n.merge,2);
}
void inspect(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,unsigned coefficient,unsigned workers,uint64_t next,error& e){
  const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),reserved=w.reserved_bytes();larch3::resident_merger_optimize_status_report s{};
  REQUIRE(w.inspect_merger_automatic(h,s,e));const auto& p=s.state.operation;const auto& r=p.rounds;const auto& a=s.state.progress;
  CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.current_revision==a.mutation_revision&&s.status.nodes==14&&s.status.edges==19&&s.state.start==12&&s.state.count==1&&
    p.total_iterations==2&&r.patience==4&&r.sample_seed==1979&&r.sampling_policy==minimum_sampling_policy::full_minimum_trees&&r.root_policy==mutation_record_root_policy::exclude_ua&&
    r.radii.max_stages==2&&r.radii.refresh_whole&&r.radii.scoring.parsimony_coefficient==0&&r.radii.scoring.novelty_coefficient==int32_t(coefficient)&&
    r.radii.scoring.delta_ceiling==-1&&r.radii.scoring.max_moves==1&&r.radii.scoring.query_bytes==(coefficient?16*mib:0)&&r.radii.scoring.scan_lanes==workers&&
    a.initialized&&a.next_iteration==next&&a.terminal==(next==2)&&!a.failed&&a.objective_observed&&a.best_observed_objective==(next==1?5u:4u)&&!a.idle_iterations&&
    a.attempted_iterations==next&&a.completed_iterations==next&&a.public_add_attempts==2*next&&!a.pending_resume&&!a.patience_triggered&&a.iteration_limit_reached==(next==2)&&
    main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==reserved);}
void progress(const char* line,unsigned workers){CHECK(number(line,"initialized",1)&&number(line,"next_iteration",2)&&number(line,"total_iterations",2)&&number(line,"terminal",1)&&
  number(line,"failed",0)&&number(line,"objective_observed",1)&&number(line,"best_objective",4)&&number(line,"idle_iterations",0)&&number(line,"patience",4)&&
  number(line,"patience_triggered",0)&&number(line,"iteration_limit_reached",1)&&number(line,"pending_resume",0)&&number(line,"attempted_iterations",2)&&
  number(line,"completed_iterations",2)&&number(line,"public_add_attempts",4)&&number(line,"scan_lanes",workers)&&number(line,"root_policy",1));}
void response(FILE* f,unsigned workers){char line[16384]{};REQUIRE(find(f,"merger_optimize_step",0,line));CHECK(number(line,"admitted",1)&&number(line,"completed",1)&&
  number(line,"first_iteration",1)&&number(line,"chunk_max_iterations",1)&&number(line,"chunk_limit_reached",0)&&number(line,"run_completed",1)&&number(line,"resumed_previous",0)&&
  number(line,"attempted_iterations",1)&&number(line,"completed_iterations",1)&&number(line,"baseline_added",2)&&number(line,"alternatives_added",0)&&number(line,"public_add_attempts",2)&&
  number(line,"last_whole",1)&&number(line,"last_proper",0)&&number(line,"root_policy",1)&&number(line,"last_initial_minimum_mutations_including_ua",4)&&
  number(line,"last_refresh_minimum_mutations_including_ua",4));REQUIRE(find(f,"optimizer_progress",0,line));progress(line,workers);
  REQUIRE(find(f,"optimizer_iteration",0,line));CHECK(number(line,"iteration",1)&&number(line,"start",14)&&number(line,"selection_iteration",1)&&number(line,"completed",1)&&
    number(line,"objective_observed",1)&&number(line,"pre_objective",4)&&number(line,"best_objective",4)&&number(line,"idle_iterations",0)&&number(line,"baseline_added",2)&&
    number(line,"alternatives_added",0)&&number(line,"public_add_attempts",2)&&number(line,"root_policy",1)&&rows(f)==3);}
void status_response(FILE* f,unsigned workers){char line[16384]{};REQUIRE(find(f,"merger_optimize_status",0,line));CHECK(number(line,"initialized",1)&&number(line,"stale",0)&&
  number(line,"ready",1)&&number(line,"usable",1)&&number(line,"start",12)&&number(line,"count",1)&&number(line,"root_policy",1));
  REQUIRE(find(f,"optimizer_progress",0,line));progress(line,workers);CHECK(rows(f)==2);}
void science(const char* path,const char* directory,unsigned coefficient,unsigned workers){memory_budget main{64*mib},parse{16*mib},scratch{16*mib},writer{8*mib};error e{};
  {auto o=options(workers);larch3::workspace w{main,o};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.held[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();auto p=policy(coefficient);p.rounds.radii.scoring.scan_lanes=workers;
    // The typed begin saves coefficients that script constructors do not expose.
    larch3::resident_merger_auto_chunk_report first{};REQUIRE(w.begin_merger_automatic(h,12,p,first,e));native(first,coefficient,workers);inspect(w,h,main,coefficient,workers,1,e);
    larch3::command_frontend f{parse};FILE* output=tmpfile();REQUIRE(output&&submit(f,w,"merger_optimize_step(builder,1);",workers,output,e));response(output,workers);fclose(output);
    inspect(w,h,main,coefficient,workers,2,e);const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();output=tmpfile();
    REQUIRE(output&&submit(f,w,"merger_optimize_status(builder);",workers,output,e,0));status_response(output,workers);fclose(output);
    CHECK(main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));
    for(auto input:held.held)REQUIRE(w.drop_graph(input,e));larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("owned",h,owned,published,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&published.common.output_nodes==14&&published.common.output_edges==19&&published.common.output_mutations==15);
    history(published.common.merge,4);const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(ac::science(*g,ac::prefix(0))&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));
    char saved[600]{};snprintf(saved,sizeof saved,"%s/owned%u.pb",directory,coefficient);native_save_metrics encoded{};
    REQUIRE(w.save_graph(owned,saved,writer,e,encoded)&&w.load("restored",saved,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
    CHECK(ac::science(*g,ac::prefix(0))&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e)&&
      !scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&w.object_count()==1&&!unlink(saved));
  }CHECK(!main.current()&&!parse.current()&&!scratch.current()&&!writer.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-candidate-refresh-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!ac::ct::emit(g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  science(path,directory,0,1);science(path,directory,1,4);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("strict candidates refresh CURRENT despite zero weighted imports; saved native/script continuation and source-free literal payloads pass");return failures?1:0;}
