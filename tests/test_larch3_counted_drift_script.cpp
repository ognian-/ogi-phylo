#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace cp=checkpoint_test;namespace wt=radius_walk_test;namespace wr=weighted_radii_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"authored counted drift science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model literal(){auto m=wr::tiny();for(uint64_t n=1;n<m.nodes;++n)m.state[n][0]=1;return m;}
wt::model initial(){const auto source=literal();wt::model m{};m.slots=m.count=m.source_nodes=source.nodes;m.edge_slots=source.edges;
  for(uint64_t n=0;n<source.nodes;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:source.name[n]?node_kind::leaf:node_kind::inner;
    for(unsigned p=0;p<3;++p)m.nodes[n].bases[p]=source.state[n][p];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;}return m;}
struct truth{cp::union_model prefix{},all{};cp::step steps[4][2]{};uint64_t rng[4]{};
  bool initialize(){const auto base=initial();for(unsigned input=0;input<9;++input)if(!prefix.add(base,false))return false;all=prefix;
    const radius_spr_walk_options walk{2,8,2,1979,0,0};
    for(unsigned row=0;row<4;++row){auto source=base;rng[row]=wt::keyed(1979,28+row);uint64_t spent{};
      for(unsigned step=0;step<2;++step){auto& expected=steps[row][step];if(!cp::advance(source,rng[row],spent,walk,expected)||!expected.scan.complete||!expected.scan.committed||spent||!all.add(source,false))return false;}}
    return true;}};
void literals(){truth expected{};REQUIRE(expected.initialize());CHECK(expected.prefix.inputs==9&&expected.prefix.nodes==6&&expected.prefix.edges==5&&expected.prefix.mutations()==1&&
    expected.all.inputs==17&&expected.all.source_nodes==102&&expected.all.source_edges==85&&expected.all.nodes==10&&expected.all.edges==15&&expected.all.mutations()==3&&expected.all.rooted_tiny_topologies()==3);
  constexpr uint64_t choices[4][2]{{5,3},{7,6},{7,3},{5,5}},ordinals[4][2]{{2,1},{3,3},{3,1},{2,2}},
    sources[4][2]{{4,4},{5,5},{5,4},{4,5}},destinations[4][2]{{3,5},{3,4},{3,3},{3,3}};
  constexpr uint64_t first[]{3534164748225340204ULL,8027195183609007102ULL,9912381116869288955ULL,8364257485800578799ULL},
    last[]{7888850313162185558ULL,12381880748545852456ULL,14267066681806134309ULL,12718943050737424153ULL};
  for(unsigned row=0;row<4;++row){CHECK(expected.steps[row][0].scan.initial_rng==first[row]&&expected.rng[row]==last[row]);
    for(unsigned step=0;step<2;++step){const auto& s=expected.steps[row][step];const auto& move=s.scan.pairs[s.scan.chosen];CHECK(s.scan.count==8&&s.scan.scored==4&&s.scan.eligible==4&&s.scan.draws==1&&
      s.scan.chosen==choices[row][step]&&s.scan.ordinal==ordinals[row][step]&&move.src==sources[row][step]&&move.dst==destinations[row][step]&&s.score==1&&s.ua==1);}}
  // Returned/duplicate topologies carry real weight minima, not new topology
  // counts alone. All three UA edges retain -0; every other edge becomes1.
  for(uint64_t e=0;e<expected.all.edges;++e){const auto& a=expected.all.arcs[e];CHECK(fc::bits(a.weight)==fc::bits(expected.all.roles[a.parent].kind==node_kind::ua?-0.0f:1.0f));}}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
larch3::automatic_run_options policy(){larch3::automatic_run_options p{};p.total_iterations=3;auto& r=p.rounds;r.sample_seed=1979;r.max_iterations=r.patience=1;r.source_bytes=r.initial_tree_bytes=32*mib;
  r.sampling_policy=minimum_sampling_policy::full_minimum_trees;r.selection.switch_after=__UINT64_MAX__;r.selection.selection_seed=1979;r.selection.radius=2;r.selection.pair_cap=8;
  r.radii.max_stages=1;r.radii.refresh_whole=true;r.radii.refresh_seed=1979;r.radii.refresh_source_bytes=32*mib;r.radii.scoring.delta_ceiling=-1;r.radii.scoring.scan_lanes=1;
  r.explicit_scan_lanes=true;r.radii.scoring.evaluation_lanes=1;r.radii.scoring.evaluation_work_bytes=4*mib;r.radii.scoring.evaluation_output_bytes=16*mib;
  auto& d=p.drift;d.enabled=d.every_step=true;d.mode=larch3::automatic_drift_mode::walk_only;d.sample_seed=1979;d.objective_source_bytes=32*mib;
  d.walk={2,8,2,1979,0,0};d.walk.initial_temperature=d.walk.cooling_rate=1;d.fanout.pair_cap=8;d.fanout.max_moves=1;d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;return p;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
bool number(const char* line,const char* key,uint64_t expected){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;p+=strlen(pattern);
  if(*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* output,error& e,uint64_t commits=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){fprintf(stderr,"counted drift command error %u/%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message);return false;}CHECK(d.committed_commands==commits);return true;}
void history(const merge_metrics& m,const cp::union_model& expected){CHECK(m.graphs_added==expected.inputs&&m.add_calls==expected.inputs&&m.add_successes==expected.inputs&&!m.add_failures&&
  m.source_nodes==expected.source_nodes&&m.source_edges==expected.source_edges&&m.duplicate_nodes==expected.source_nodes-expected.inputs-(expected.nodes-1)&&m.duplicate_edges==expected.source_edges-expected.edges);}
void inspect(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,uint64_t next,larch3::resident_merger_optimize_status_report& out,error& e){const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),reserved=w.reserved_bytes();
  REQUIRE(w.inspect_merger_automatic(h,out,e));const auto& p=out.state.operation;const auto& a=out.state.progress;CHECK(out.initialized&&!out.stale&&out.ready&&out.usable&&out.state.start==12&&out.state.count==4&&p.total_iterations==3&&
    p.rounds.patience==1&&p.rounds.radii.scoring.scan_lanes==1&&p.drift.enabled&&p.drift.mode==larch3::automatic_drift_mode::walk_only&&p.drift.every_step&&p.drift.walk.max_steps==2&&
    p.drift.walk.move_seed==1979&&p.drift.sample_seed==1979&&p.drift.max_attempts==1&&a.next_iteration==next&&a.completed_iterations==next&&a.public_add_attempts==(next==1?4u:16u)&&
    a.terminal==(next==2)&&a.patience_triggered==(next==2)&&!a.iteration_limit_reached&&!a.failed&&!a.pending_resume&&a.best_observed_objective==1&&a.idle_iterations==next-1&&
    a.mutation_revision==out.current_revision&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==reserved);}
void response(FILE* f,bool beginning){char line[16384]{};REQUIRE(find(f,beginning?"merger_optimize_drift_begin":"merger_optimize_step",line));
  CHECK(number(line,"first_iteration",beginning?0:1)&&number(line,"baseline_added",4)&&number(line,"alternatives_added",0)&&number(line,"public_add_attempts",beginning?4:12)&&number(line,"run_completed",!beginning));
  REQUIRE(find(f,"optimizer_progress",line));CHECK(number(line,"next_iteration",beginning?1:2)&&number(line,"total_iterations",3)&&number(line,"public_add_attempts",beginning?4:16)&&
    number(line,"best_objective",1)&&number(line,"idle_iterations",beginning?0:1)&&number(line,"patience_triggered",!beginning));
  REQUIRE(find(f,"optimizer_drift_policy",line));CHECK(number(line,"drift_mode",1)&&number(line,"every_step",1)&&number(line,"max_steps",2)&&number(line,"baseline_emitted",0)&&number(line,"fanout_enabled",0));
  REQUIRE(find(f,"optimizer_drift_summary",line));CHECK(number(line,"attempted_drifts",!beginning)&&number(line,"completed_drifts",!beginning)&&number(line,"escapes",0)&&number(line,"normal_baseline_added",4)&&
    number(line,"drift_baseline_added",0)&&number(line,"drift_endpoint_added",0)&&number(line,"drift_checkpoint_added",beginning?0:8)&&number(line,"drift_alternatives_added",0));
  if(!beginning){REQUIRE(find(f,"optimizer_drift_attempt",line));CHECK(number(line,"iteration",1)&&number(line,"start",28)&&number(line,"count",4)&&number(line,"walk_completed",1)&&number(line,"completed",1)&&
    number(line,"entry_objective",1)&&number(line,"post_objective",1)&&number(line,"escaped",0)&&number(line,"baseline_added",0)&&number(line,"endpoint_added",0)&&number(line,"checkpoint_added",8)&&number(line,"public_add_attempts",8)&&
    number(line,"source_nodes",6)&&number(line,"source_edges",5)&&number(line,"source_mutations",1)&&number(line,"post_nodes",10)&&number(line,"post_edges",15)&&number(line,"post_mutations",3));}}
void native(const larch3::resident_merger_auto_chunk_report& r,const truth& expected,bool beginning){const auto& n=r.work.rounds;const auto& work=r.work;
  CHECK(r.completed&&r.count==4&&r.start==12&&r.first_iteration==uint64_t(!beginning)&&r.run_completed==!beginning&&n.completed_iterations==1&&n.baseline_added==4&&!n.alternatives_added&&n.public_add_attempts==4&&
    n.observed_pre_iteration_objective==1&&work.public_add_attempts==(beginning?4u:12u)&&work.attempted_drifts==uint64_t(!beginning)&&work.completed_drifts==uint64_t(!beginning)&&!work.escapes&&!work.resumed_iterations);
  for(unsigned row=0;row<4;++row)CHECK(n.initial.rows[row].id==12+4*uint64_t(!beginning)+row&&n.initial.rows[row].score==1&&n.initial.rows[row].ua_score==1&&n.last.last.common.baseline[row].verified&&n.last.last.common.baseline[row].added&&
    !n.initial_trees[row].current_bytes&&!n.last.last.common.working[row].current_bytes&&!n.last.last.common.assigned[row].current_bytes&&!n.last.last.common.extracted[row].current_bytes);
  CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!n.last.last.common.controller.current_bytes&&!n.last.last.parallel.working.current_bytes&&!n.last.last.parallel.scoring.current_bytes&&
    !work.objective.source.current_bytes&&!work.objective.controller.current_bytes);
  if(beginning){CHECK(r.after.next_iteration==1&&!r.after.terminal&&r.after.public_add_attempts==4&&n.merge.graphs_added==5&&n.merge.source_nodes==30&&n.merge.source_edges==25);return;}
  const auto& t=work.attempts[0][0];CHECK(t.iteration==1&&t.start==28&&t.count==4&&t.entry_observed&&t.post_observed&&t.walk_completed&&t.completed&&t.entry_objective==1&&t.post_objective==1&&!t.escaped&&!t.resumed&&
    !t.baseline_added&&!t.endpoint_added&&t.checkpoint_added==8&&!t.alternatives_added&&t.public_add_attempts==8&&t.source_nodes==6&&t.source_edges==5&&t.source_mutations==1&&
    t.post_nodes==10&&t.post_edges==15&&t.post_mutations==3&&t.minimum_trees==1&&work.objective.completed&&work.objective.preparation.minimum_mutations==1&&
    work.objective.preparation.count_scope==tree_count_scope::none&&!work.objective.preparation.minimum_trees);
  for(unsigned row=0;row<4;++row){const auto& actual=work.last[row];const auto& wanted=expected.steps[row][1];const auto& move=wanted.scan.pairs[wanted.scan.chosen];
    CHECK(actual.id==28+row&&actual.status==sampling_job_status::succeeded&&actual.initial_score==1&&actual.initial_ua_score==1&&actual.score==1&&actual.ua_score==1&&
      actual.initial_rng_state==expected.steps[row][0].scan.initial_rng&&actual.final_rng_state==expected.rng[row]&&actual.rng_draws==2&&actual.accepted_steps==2&&actual.neutral_commits==2&&
      !actual.profitable_commits&&!actual.worsening_commits&&!actual.worsening_spent&&!actual.endpoint_added&&actual.checkpoint_added==2&&!actual.fanout_ranked&&!actual.fanout_added&&actual.fanout_status==sampling_job_status::pending&&
      actual.last.chosen_index==wanted.scan.chosen&&actual.last.chosen_ordinal==wanted.scan.ordinal&&actual.last.src==move.src&&actual.last.dst==move.dst);}
  history(n.merge,expected.all);}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const truth& expected,const char* directory,const larch3::resident_merger_auto_chunk_report* copied,error& e){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));history(p.common.merge,expected.all);CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};
  const auto exact=[&](const graph& g){return expected.all.matches(g)&&validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);};
  const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(exact(*g));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(exact(*g)&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.encoded_bytes==encoded.bytes_written&&!unlink(path));
  if(copied){FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_chunk_response(out,"copied",false,*copied));response(out,false);fclose(out);}}
void paired(const char* path,const char* directory,bool scripted){memory_budget main{64*mib},parse{16*mib};error e{};truth expected{};REQUIRE(expected.initialize());
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes();const auto p=policy();larch3::command_frontend frontend{parse};larch3::resident_merger_auto_chunk_report last{};
    for(unsigned call=0;call<2;++call){if(!scripted){if(!call)REQUIRE(w.begin_merger_automatic(h,12,4,p,last,e));else REQUIRE(w.step_merger_automatic(h,1,last,e));native(last,expected,!call);
        FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_chunk_response(out,"copied",!call,last));response(out,!call);fclose(out);}
      else{const auto* command=call?"merger_optimize_step(builder,1);":
          "const rows=2+2;merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum_uniform,33554432,33554432),rounds(3,1,1,8,0,execution(1,1,4194304,16777216)),drift(walk_only,uniform,checkpoints,1+1,0,0,1000,1000000,1),rows);";
        FILE* out=tmpfile();REQUIRE(out&&submit(frontend,w,command,out,e));response(out,!call);fclose(out);}
      larch3::resident_merger_optimize_status_report status{};inspect(w,h,main,call+1,status,e);FILE* out=tmpfile();const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
      REQUIRE(out&&submit(frontend,w,"merger_optimize_status(builder);",out,e,0));char line[16384]{};REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"count",4)&&number(line,"ready",1)&&number(line,"usable",1));
      REQUIRE(find(out,"optimizer_progress",line));CHECK(number(line,"next_iteration",call+1)&&number(line,"public_add_attempts",call?16:4)&&number(line,"terminal",call));
      fclose(out);CHECK(main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*input));}
    publish(w,h,held,expected,directory,scripted?nullptr:&last,e);
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-counted-drift-script-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(literal(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  paired(path,directory,false);paired(path,directory,true);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("authored COUNT4 drift preserves keyed checkpoints, full-UA no-escape, exact weight minima and source-free typed/script payloads");return failures?1:0;}
