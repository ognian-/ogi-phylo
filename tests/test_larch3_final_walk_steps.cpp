#include "merger_checkpoints_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_walk_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace cp=checkpoint_test;namespace wt=radius_walk_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"final walk steps science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
wt::model initial(){wt::model m{};m.slots=m.count=m.source_nodes=6;m.edge_slots=5;
  for(unsigned n=0;n<6;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:n<3?node_kind::inner:node_kind::leaf;if(n)m.nodes[n].bases[0]=1;}
  constexpr uint64_t parents[]{0,1,1,2,2},children[]{1,2,3,4,5};constexpr float weights[]{-0.0f,2,3,4,5};
  for(unsigned e=0;e<5;++e){const auto p=parents[e],c=children[e];m.edges[e]={p,c,weights[e],true};m.nodes[p].children[m.nodes[p].degree++]=c;m.nodes[c].parent=p;m.nodes[c].incoming=e;}return m;}
constexpr uint64_t indices[]{2,3,6,6,2},ordinals[]{0,1,3,3,1},sources[]{3,4,5,5,3},destinations[]{4,5,3,4,5},
  states[]{1164400668813283478ULL,12565115488136481963ULL,5519086233750128832ULL,16919801053073327317ULL,9873771798686974186ULL};
struct truth{cp::union_model all{};wt::model endpoint{};cp::step steps[5]{};uint64_t rng{},spent{};
  bool initialize(unsigned count,bool saved=false){endpoint=initial();rng=wt::keyed(1979,16);if(!all.add(endpoint,false))return false;
    // Source + one direct baseline; saved mode has TWO normal baselines and
    // the independent drift baseline. Only the FINAL endpoint is imported.
    for(unsigned i=0;i<(saved?3u:1u);++i)if(!all.add(endpoint,false))return false;
    for(unsigned i=0;i<count;++i)if(!cp::advance(endpoint,rng,spent,{2,8,count,1979,0,0},steps[i])||!steps[i].scan.complete||!steps[i].scan.committed)return false;
    return !spent&&all.add(endpoint,false);}};
void literals(){static_assert(larch3::final_walk_step_capacity==64);for(unsigned count=4;count<=5;++count){truth t{};REQUIRE(t.initialize(count));CHECK(t.all.inputs==3&&t.all.source_nodes==18&&t.all.source_edges==15&&
      t.all.nodes==(count==4?6u:8u)&&t.all.edges==(count==4?5u:10u)&&t.all.mutations()==(count==4?1u:2u)&&t.all.rooted_tiny_topologies()==(count==4?1u:2u)&&
      t.endpoint.count==6&&t.endpoint.slots==6+5*count&&t.endpoint.edge_slots==5+20*count&&t.rng==states[count-1]);
    for(unsigned i=0;i<count;++i){const auto& s=t.steps[i].scan;const auto& p=s.pairs[s.chosen];CHECK(s.count==8&&s.scored==4&&s.invalid==4&&s.eligible==4&&!s.improving&&s.ties==4&&!s.worse&&
        s.chosen==indices[i]&&s.ordinal==ordinals[i]&&p.src==sources[i]&&p.dst==destinations[i]&&s.draws==1&&s.final_rng==states[i]&&t.steps[i].score==1&&t.steps[i].ua==1&&
        s.final_nodes==6+5*(i+1)&&s.final_edges==5+20*(i+1));}
    for(uint64_t n=0;n<t.all.nodes;++n){const auto& r=t.all.roles[n];CHECK(r.bases[0]==(r.kind==node_kind::ua?0:1)&&!r.bases[1]&&!r.bases[2]);}
    for(uint64_t e=0;e<t.all.edges;++e){const auto& a=t.all.arcs[e];const auto& p=t.all.roles[a.parent];const auto& c=t.all.roles[a.child];float expected=1;
      if(p.kind==node_kind::ua){if(c.parts[0]==3)expected=-0.0f;}
      else if(count==5){if(p.leaves==7&&p.parts[0]==3)expected=c.leaves==3?2:3;else if(p.leaves==3)expected=c.name=='a'?4:5;}
      CHECK(fc::bits(a.weight)==fc::bits(expected));}}
  truth saved{};REQUIRE(saved.initialize(5,true));CHECK(saved.all.inputs==5&&saved.all.source_nodes==30&&saved.all.source_edges==25&&saved.all.nodes==8&&saved.all.edges==10&&saved.all.mutations()==2);}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(unsigned workers){auto o=larch3_test::options(storage_backend::cdra,workers);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,r,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& f,const graph& g){bool same=f.count==fitch_test::frozen::size(g);if(same)f.transfer(g,nullptr,same);
  return same&&f.live==g.memory->current()&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
void history(const merge_metrics& m,const cp::union_model& expected){CHECK(m.graphs_added==expected.inputs&&m.source_nodes==expected.source_nodes&&m.source_edges==expected.source_edges&&
    m.duplicate_nodes==expected.source_nodes-expected.inputs-(expected.nodes-1)&&m.duplicate_edges==expected.source_edges-expected.edges&&!m.add_failures);}
bool number(const char* line,const char* key,uint64_t value){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;p+=strlen(pattern);char* end{};
  const auto actual=strtoull(p,&end,10);return end>p&&actual==value&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;
    if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits=1){larch3::dispatch_result d{};
  return f.begin(text(command),e)&&f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,out,d,e)&&d.committed_commands==commits;}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const cp::union_model& expected,error& e){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};larch3::object_handle owned{},restored{};REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));history(p.common.merge,expected);
  CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};const auto exact=[&](const graph& g){return expected.matches(g)&&validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);};
  const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(exact(*g));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(exact(*g)&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));}
void response(FILE* out,unsigned steps){char line[16384]{};REQUIRE(find(out,"merger_walk_budgeted",line));CHECK(number(line,"max_steps",steps)&&number(line,"baseline_added",1)&&number(line,"endpoint_added",1)&&
    number(line,"after_nodes",steps==4?6:8)&&number(line,"after_edges",steps==4?5:10)&&number(line,"cumulative_graphs_added",3)&&number(line,"cumulative_source_nodes",18)&&number(line,"cumulative_source_edges",15));
  REQUIRE(find(out,"merger_walk_budgeted_job",line));CHECK(number(line,"id",16)&&number(line,"accepted_steps",steps)&&number(line,"neutral_commits",steps)&&number(line,"rng_draws",steps)&&number(line,"final_rng_state",states[steps-1])&&
    number(line,"initial_score",1)&&number(line,"initial_ua_score",1)&&number(line,"score",1)&&number(line,"ua_score",1)&&number(line,"working_current_bytes",0)&&number(line,"assigned_current_bytes",0));
  REQUIRE(find(out,"merger_walk_budgeted_last",line));CHECK(number(line,"chosen_index",indices[steps-1])&&number(line,"src",sources[steps-1])&&number(line,"dst",destinations[steps-1])&&number(line,"committed",1));}
void direct(const char* path,const char* directory,unsigned steps,unsigned workers,bool scripted=false){truth expected{};REQUIRE(expected.initialize(steps));memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options(workers)};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_walk_report native{};
    if(!scripted){REQUIRE(w.walk_merger(h,1979,16,1,{2,8,steps,1979,0,0},native,e));const auto& r=native;const auto& job=r.phase.jobs[0];const auto& s=job.search;const auto& a=r.endpoint[0];
      CHECK(r.completed&&r.operation.max_steps==steps&&r.baseline_added==1&&r.endpoint_added==1&&s.accepted_steps==steps&&s.completed_steps==steps&&s.neutral_commits==steps&&!s.profitable_commits&&!s.worsening_spent&&
        s.initial_rng_state==8210429923199636609ULL&&s.final_rng_state==states[steps-1]&&s.rng_draws==steps&&s.initial_score==1&&s.initial_ua_score==1&&s.score==1&&s.ua_score==1&&
        s.pairs==8*steps&&s.scored_pairs==4*steps&&s.last.chosen_index==indices[steps-1]&&s.last.src==sources[steps-1]&&s.last.dst==destinations[steps-1]&&a.verified&&a.added&&a.nodes==6&&a.edges==5&&a.score==1&&a.ua_score==1&&
        job.working.trial_started==5*steps&&job.working.trial_committed==steps&&job.working.trial_rolled_back==4*steps&&job.working.node_slots==6+5*steps&&job.working.edge_slots==5+20*steps&&
        !r.source_budget.current_bytes&&!r.controller.current_bytes&&!r.working[0].current_bytes&&!r.assigned[0].current_bytes);history(r.merge,expected.all);}
    else{larch3::command_frontend f{parse};FILE* out=tmpfile();REQUIRE(out&&submit(f,w,"merger_walk_budgeted(builder,1979,1979,16,1,2,8,budget(2+3,0,0));",out,e));response(out,5);fclose(out);}
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*input));publish(w,h,held,directory,expected.all,e);
    if(!scripted){FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_walk_budgeted_response(out,"copied",native));response(out,steps);fclose(out);}
  }CHECK(!main.current()&&!parse.current());}
larch3::automatic_run_options policy(){larch3::automatic_run_options p{};p.total_iterations=3;auto& r=p.rounds;r.sample_seed=1979;r.max_iterations=r.patience=1;r.source_bytes=r.initial_tree_bytes=32*mib;
  r.sampling_policy=minimum_sampling_policy::full_minimum_trees;r.root_policy=mutation_record_root_policy::exclude_ua;r.selection.switch_after=__UINT64_MAX__;r.selection.selection_seed=1979;r.selection.radius=2;r.selection.pair_cap=8;
  r.radii.max_stages=1;r.radii.refresh_whole=true;r.radii.refresh_seed=1979;r.radii.refresh_source_bytes=32*mib;r.radii.scoring.delta_ceiling=-1;
  auto& d=p.drift;d.enabled=true;d.sample_seed=1979;d.objective_source_bytes=32*mib;d.walk={2,8,5,1979,0,0};d.walk.cooling_rate=1;d.fanout={2,8,1};d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;return p;}
void saved_response(FILE* out){char line[16384]{};REQUIRE(find(out,"optimizer_drift_policy",line));CHECK(number(line,"max_steps",5)&&number(line,"every_step",0)&&number(line,"fanout_max_moves",1));
  REQUIRE(find(out,"optimizer_drift_attempt",line));CHECK(number(line,"iteration",1)&&number(line,"start",16)&&number(line,"entry_objective",1)&&number(line,"post_objective",1)&&number(line,"escaped",0)&&
    number(line,"baseline_added",1)&&number(line,"endpoint_added",1)&&number(line,"checkpoint_added",0)&&number(line,"alternatives_added",0));}
void saved(const char* path,const char* directory,bool scripted,unsigned workers){truth expected{};REQUIRE(expected.initialize(5,true));memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options(workers)};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_auto_chunk_report native{};larch3::command_frontend f{parse};
    if(!scripted){const auto p=policy();larch3::resident_merger_auto_chunk_report first{};REQUIRE(w.begin_merger_automatic(h,12,p,first,e)&&w.step_merger_automatic(h,1,native,e));const auto& r=native;const auto& n=r.work.rounds;const auto& t=r.work.attempts[0][0];const auto& row=r.work.last[0];
      CHECK(first.after.next_iteration==1&&!first.after.terminal&&first.work.rounds.observed_pre_iteration_objective==0&&first.work.rounds.initial.rows[0].sampling.selected_mutations==1&&first.work.rounds.initial.rows[0].score==1&&
        r.completed&&r.run_completed&&r.after.next_iteration==2&&r.after.terminal&&r.after.patience_triggered&&!r.after.iteration_limit_reached&&!r.after.pending_resume&&!r.after.best_observed_objective&&r.after.idle_iterations==1&&r.after.public_add_attempts==4&&
        n.initial.rows[0].id==13&&!n.observed_pre_iteration_objective&&t.iteration==1&&t.start==16&&t.entry_objective==1&&t.post_objective==1&&!t.sampling_minimum_mutations&&t.minimum_trees==1&&!t.escaped&&!t.resumed&&
        t.baseline_added==1&&t.endpoint_added==1&&!t.checkpoint_added&&!t.alternatives_added&&row.id==16&&row.initial_score==1&&row.initial_ua_score==1&&row.score==1&&row.ua_score==1&&row.accepted_steps==5&&row.neutral_commits==5&&
        row.rng_draws==5&&row.final_rng_state==states[4]&&row.last.chosen_index==2&&row.last.src==3&&row.last.dst==5&&!row.fanout_ranked&&!row.fanout_added&&row.fanout_status==sampling_job_status::succeeded&&
        r.work.objective.preparation.minimum_mutations==1&&!r.work.objective.source.current_bytes&&!r.work.objective.controller.current_bytes);history(n.merge,expected.all);}
    else{FILE* out=tmpfile();REQUIRE(out&&submit(f,w,"const steps=2+3;merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum_ua_free_uniform,33554432,33554432),rounds(3,1,1,8,0),drift(uniform,final,steps,0,0,1000,1000000,1));",out,e));fclose(out);
      out=tmpfile();REQUIRE(out&&submit(f,w,"merger_optimize_step(builder,1);",out,e));saved_response(out);fclose(out);}
    larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));const auto& o=status.state.operation;const auto& a=status.state.progress;
    CHECK(status.ready&&status.usable&&!status.stale&&o.total_iterations==3&&o.rounds.root_policy==mutation_record_root_policy::exclude_ua&&o.rounds.sampling_policy==minimum_sampling_policy::full_minimum_trees&&
      o.drift.walk.max_steps==5&&!o.drift.every_step&&a.next_iteration==2&&a.terminal&&a.patience_triggered&&!a.best_observed_objective&&a.idle_iterations==1&&a.public_add_attempts==4);
    FILE* out=tmpfile();REQUIRE(out&&submit(f,w,"merger_optimize_status(builder);",out,e,0));char line[16384]{};REQUIRE(find(out,"optimizer_progress",line));CHECK(number(line,"next_iteration",2)&&number(line,"terminal",1)&&number(line,"best_objective",0));fclose(out);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*input));publish(w,h,held,directory,expected.all,e);
    if(!scripted){out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_chunk_response(out,"copied",false,native));saved_response(out);fclose(out);}
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-final-walk-steps-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!cp::tiny_source(g,{.memory=&memory},e,true)||!save_native(g,path,writer,e))return 1;}
  direct(path,directory,4,1);direct(path,directory,5,4);direct(path,directory,5,1,true);saved(path,directory,false,4);saved(path,directory,true,1);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("final-only fifth neutral step changes the exact endpoint, preserves full-UA gates and survives typed/authored/saved owner retirement without checkpoint imports");return failures?1:0;}
