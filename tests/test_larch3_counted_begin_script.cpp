#include "optimizer_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace oa=optimizer_all_test;namespace ac=all_collect_test;namespace rf=weighted_refresh_test;
namespace wt=radius_walk_test;namespace wr=weighted_radii_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"authored counted begin science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct truth{oa::stage stage[2]{};ac::projection output{};uint64_t pre[2]{};};
bool oracle(truth& out){out={};out.output=oa::base();
  for(unsigned iteration=0;iteration<2;++iteration){auto& s=out.stage[iteration];out.pre[iteration]=oa::minimum(out.output);rf::named_tree raw{},current{};
    if(!oa::minimum_tree(out.output,raw)||!rf::canonical_fitch(raw,current))return false;int32_t assigned[wt::capacity][3]{};
    if(!current.tree.score(s.baseline,s.ua,assigned))return false;wt::pair moves[wt::pair_capacity]{};size_t count{};if(!current.tree.enumerate(2,moves,count))return false;s.pairs=count;
    for(uint64_t i=0;i<count;++i)if(moves[i].valid){++s.valid;if(moves[i].score>=s.baseline)continue;if(s.profitable==6)return false;
      auto changed=current;changed.tree.apply(moves[i].src,moves[i].dst);if(!oa::add_tree(changed,out.output))return false;s.moves[s.profitable++]={i,moves[i].src,moves[i].dst,moves[i].score};}
    // Four duplicate rows alter occurrence history, not the literal union.
    if(!oa::add_tree(current,out.output))return false;s.after=out.output;
  }return true;}
fc::model quiet(){fc::model m{};m.nodes=4;for(unsigned n=1;n<4;++n)m.state[n][0]=1;m.name[2]='a';m.name[3]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;}
void literals(){truth expected{};REQUIRE(oracle(expected));CHECK(expected.pre[0]==5&&expected.pre[1]==3&&expected.stage[0].baseline==4&&expected.stage[1].baseline==3&&
    expected.stage[0].profitable==2&&expected.stage[1].profitable==2&&expected.stage[0].after.nodes==17&&expected.stage[0].after.count==26&&expected.stage[0].after.mutations==18&&
    expected.output.nodes==19&&expected.output.count==31&&expected.output.mutations==20&&oa::same(expected.output,oa::refresh_expected()));
  wt::model t{};t.slots=t.count=t.source_nodes=4;t.edge_slots=3;const uint64_t parents[]{0,1,1};
  for(uint64_t n=0;n<4;++n){t.active[n]=n;t.nodes[n].active=true;t.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;if(n)t.nodes[n].bases[0]=1;}
  for(uint64_t e=0;e<3;++e){const auto n=e+1;t.edges[e]={parents[e],n,e?float(e+1):-0.0f,true};t.nodes[n].parent=parents[e];t.nodes[n].incoming=e;t.nodes[parents[e]].children[t.nodes[parents[e]].degree++]=n;}
  uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(t.score(score,ua,assigned));CHECK(score==1&&ua==1);
  for(uint64_t src=1;src<4;++src)for(uint64_t dst=0;dst<4;++dst)CHECK(!t.valid(src,dst));}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report begin{};
  if(!w.load("source",path,source,e)||!w.begin_merger("builder",source,h,begin,e)||!w.drop_graph(source,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
larch3::automatic_run_options policy(){larch3::automatic_run_options p{};p.total_iterations=2;auto& r=p.rounds;r.sample_seed=1979;r.max_iterations=1;r.patience=4;
  r.source_bytes=r.initial_tree_bytes=32*mib;r.sampling_policy=minimum_sampling_policy::full_minimum_trees;r.selection.switch_after=__UINT64_MAX__;r.selection.radius=2;r.selection.pair_cap=64;
  r.radii.max_stages=1;r.move_policy=larch3::automatic_move_policy::all_profitable;r.explicit_scan_lanes=true;auto& s=r.radii.scoring;s.delta_ceiling=-1;s.max_moves=0;s.query_bytes=0;s.scan_lanes=1;
  s.evaluation_lanes=4;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;return p;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
bool number(const char* line,const char* key,uint64_t expected){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;p+=strlen(pattern);
  if(*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[16384],uint64_t ordinal=0){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' '&&!ordinal--)return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* output,error& e,uint64_t commits=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){fprintf(stderr,"counted begin command error %u/%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message);return false;}
  CHECK(d.committed_commands==commits);return true;}
void closed(const larch3::resident_merger_auto_rounds_report& n){const auto& d=n.last.last;const auto& c=d.common;CHECK(!d.queries&&!d.evaluation_complete&&!d.evaluation_batches_attempted&&!d.shortlist_applied&&
  !n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!c.controller.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&
  !d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes);
  for(unsigned row=0;row<4;++row)CHECK(!d.evaluated[row]&&!d.negative[row]&&!d.selected_count[row]&&!d.query[row].current_bytes&&!c.working[row].current_bytes&&!c.assigned[row].current_bytes&&
    !c.extracted[row].current_bytes&&!n.initial_trees[row].current_bytes);}
void history(const merge_metrics& m,bool silent,uint64_t next){const uint64_t inputs=1+(silent?4:12)*next,nodes=silent?4*inputs:11+120*next,edges=silent?3*inputs:12+108*next;
  const uint64_t unique_nodes=silent?4:next==1?17:19,unique_edges=silent?3:next==1?26:31;
  CHECK(m.graphs_added==inputs&&m.add_calls==inputs&&m.add_successes==inputs&&!m.add_failures&&m.source_nodes==nodes&&m.source_edges==edges&&
    m.duplicate_nodes==nodes-inputs-(unique_nodes-1)&&m.duplicate_edges==edges-unique_edges);}
void progress(const larch3::automatic_run_progress& p,bool silent,uint64_t next){CHECK(p.initialized&&!p.failed&&p.terminal==(next==(silent?10u:2u))&&p.objective_observed&&p.next_iteration==next&&
  p.attempted_iterations==next&&p.completed_iterations==next&&p.public_add_attempts==(silent?4:12)*next&&p.best_observed_objective==(silent?0u:next==1?5u:3u)&&
  p.idle_iterations==(silent?next-1:0)&&!p.pending_resume&&!p.patience_triggered&&p.iteration_limit_reached==p.terminal);}
void inspect(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,bool silent,uint64_t next,larch3::resident_merger_optimize_status_report& out,error& e){const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),reserved=w.reserved_bytes();
  REQUIRE(w.inspect_merger_automatic(h,out,e));CHECK(out.initialized&&!out.stale&&out.ready&&out.usable&&out.state.count==4&&out.state.start==12&&out.state.operation.total_iterations==(silent?10u:2u)&&
    out.state.operation.rounds.patience==(silent?0u:4u)&&out.state.operation.rounds.radii.scoring.scan_lanes==1&&out.state.operation.rounds.radii.scoring.evaluation_lanes==4&&
    out.current_revision==out.state.progress.mutation_revision&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==reserved);progress(out.state.progress,silent,next);}
void response(FILE* f,bool beginning,bool silent,uint64_t first,uint64_t count,uint64_t cap){char line[16384]{};const auto next=first+count;REQUIRE(find(f,beginning?"merger_optimize_begin":"merger_optimize_step",line));
  CHECK(number(line,"first_iteration",first)&&number(line,"chunk_max_iterations",cap)&&number(line,"completed_iterations",count)&&number(line,"baseline_added",4*count)&&
    number(line,"alternatives_added",silent?0:8*count)&&number(line,"public_add_attempts",(silent?4:12)*count)&&number(line,"run_completed",next==(silent?10u:2u)));
  REQUIRE(find(f,"optimizer_progress",line));CHECK(number(line,"next_iteration",next)&&number(line,"total_iterations",silent?10:2)&&number(line,"public_add_attempts",(silent?4:12)*next)&&
    number(line,"best_objective",silent?0:next==1?5:3)&&number(line,"idle_iterations",silent?next-1:0));
  for(uint64_t i=0;i<count;++i){const auto global=first+i;REQUIRE(find(f,"optimizer_iteration",line,i));CHECK(number(line,"iteration",global)&&number(line,"start",12+4*global)&&
    number(line,"pre_objective",silent?0:global?3:5)&&number(line,"baseline_added",4)&&number(line,"alternatives_added",silent?0:8)&&number(line,"public_add_attempts",silent?4:12));}}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,bool silent,const larch3::resident_merger_optimize_status_report* copied,error& e){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));history(p.common.merge,silent,silent?10:2);CHECK(!retired.released.current_bytes);
  memory_budget scratch{16*mib},writer{8*mib};truth expected{};REQUIRE(oracle(expected));const auto exact=[&](const graph& g){return silent?wr::science(g,quiet(),scratch,e):
    ac::science(g,expected.output)&&validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);};
  const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(exact(*g));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(exact(*g)&&w.object_count()==1&&!writer.current()&&!scratch.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));
  if(copied){FILE* output=tmpfile();REQUIRE(output&&larch3::write_merger_optimize_status_response(output,"copied",*copied));char line[16384]{};
    REQUIRE(find(output,"merger_optimize_status",line));CHECK(number(line,"count",4)&&number(line,"initialized",1));fclose(output);}}
void ct_report(const larch3::resident_merger_auto_chunk_report& r,const truth& expected,uint64_t global){const auto& n=r.work.rounds;const auto& c=n.last.last.common;const auto& b=n.last.last.evaluation_waves;const auto& s=expected.stage[global];
  CHECK(r.admitted&&r.completed&&r.count==4&&r.start==12&&r.first_iteration==global&&r.run_completed==bool(global)&&r.chunk_limit_reached==!global&&r.operation.rounds.max_iterations==1&&
    n.count==4&&n.start==12&&n.completed_iterations==1&&n.baseline_added==4&&n.alternatives_added==8&&n.public_add_attempts==12&&n.observed_pre_iteration_objective==expected.pre[global]&&
    n.iterations[0].iteration==global&&n.iterations[0].start==12+4*global&&n.iterations[0].baseline_added==4&&n.iterations[0].alternatives_added==8&&
    c.last.rank==1&&c.last.eligible==4&&c.replay_batches_completed==2&&b.attempted==2&&b.verified==2&&b.completed==2&&b.generated==8&&b.initialized_lanes==8&&b.submitted==8&&
    b.working.owners==4&&b.assigned.owners==4&&!b.queries&&!b.evaluated&&b.last_count==4&&b.last_row==3&&b.last_source_id==15+4*global);
  for(uint64_t row=0;row<4;++row){const auto& lane=b.last[row];CHECK(n.initial.rows[row].id==12+4*global+row&&n.initial.rows[row].score==s.baseline&&!n.initial.rows[row].ua_score&&
    n.iterations[0].initial_sampled_mutations[row]==expected.pre[global]&&n.iterations[0].initial_score[row]==s.baseline&&c.baseline[row].verified&&c.baseline[row].added&&
    c.last.jobs[row].selected.candidate_index==s.moves[1].index&&c.last.jobs[row].assignment.added&&lane.row==row&&lane.source_id==12+4*global+row&&!lane.generation&&
    lane.rank==1&&lane.native_pairs==s.pairs&&lane.replay.selected.candidate_index==s.moves[1].index&&lane.replay.assignment.added&&!lane.term.attempted);}
  progress(r.after,false,global+1);history(n.merge,false,global+1);closed(n);}
void ct(const char* path,const char* directory,bool scripted){memory_budget main{64*mib},parse{16*mib};error e{};truth expected{};REQUIRE(oracle(expected));
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes();auto p=policy();larch3::resident_merger_optimize_status_report last{};larch3::command_frontend frontend{parse};
    for(uint64_t i=0;i<2;++i){if(!scripted){larch3::resident_merger_auto_chunk_report r{};if(!i)REQUIRE(w.begin_merger_automatic(h,12,4,p,r,e));else REQUIRE(w.step_merger_automatic(h,1,r,e));
        ct_report(r,expected,i);FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_chunk_response(out,"copied",!i,r));response(out,!i,false,i,1,1);fclose(out);}
      else{const auto* command=i?"merger_optimize_step(builder,1);":
          "const rows=2+2;merger_optimize_begin(builder,1979,12,0,sampling(minimum_uniform,33554432,33554432),rounds(all_profitable,1+1,4,1,8*8,0,execution(1,2+2,4*1048576,16*1048576)),rows);";
        FILE* out=tmpfile();REQUIRE(out&&submit(frontend,w,command,out,e));response(out,!i,false,i,1,1);char line[16384]{};REQUIRE(find(out,i?"merger_optimize_step":"merger_optimize_begin",line));
        CHECK(number(line,"last_candidate_wave_generated",8)&&number(line,"last_candidate_wave_completed",2)&&number(line,"last_candidate_wave_queries",0)&&number(line,"last_candidate_wave_evaluated",0)&&
          number(line,"last_candidate_wave_working_owners",4)&&number(line,"last_candidate_wave_output_owners",4)&&number(line,"last_candidate_wave_working_current_bytes",0)&&number(line,"last_candidate_wave_output_current_bytes",0));
        for(unsigned row=0;row<4;++row){char key[128]{};const auto field=[&](const char* suffix,uint64_t value){snprintf(key,sizeof key,"last_candidate_wave_lane%u_%s",row,suffix);return number(line,key,value);};
          CHECK(field("row",row)&&field("source_id",12+4*i+row)&&field("generation",0)&&field("rank",1)&&field("native_pairs",expected.stage[i].pairs)&&
            field("candidate_index",expected.stage[i].moves[1].index)&&field("assigned_score",expected.stage[i].baseline-1)&&field("added",1)&&field("term_attempted",0));}fclose(out);}
      inspect(w,h,main,false,i+1,last,e);CHECK(last.state.operation.rounds.radii.refresh_whole==scripted);FILE* out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_status(builder);",out,e,0));char line[16384]{};
      REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"count",4)&&number(line,"ready",1)&&number(line,"usable",1));fclose(out);
      CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*input));}
    publish(w,h,held,directory,false,&last,e);
  }CHECK(!main.current()&&!parse.current());}
void silent(const char* path,const char* directory){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes();constexpr uint64_t chunks[]{1,4,4,1};uint64_t first{};larch3::resident_merger_optimize_status_report last{};larch3::command_frontend frontend{parse};
    for(unsigned call=0;call<4;++call){char step[80]{};snprintf(step,sizeof step,"merger_optimize_step(builder,%llu);",(unsigned long long)chunks[call]);const auto* command=call?step:
        "merger_optimize_begin(builder,1979,12,0,sampling(minimum_ua_free_uniform,33554432,33554432),rounds(all_profitable,5+5,0,1,64,0,execution(1,4,4194304,16777216)),1+3);";
      FILE* out=tmpfile();REQUIRE(out&&submit(frontend,w,command,out,e));response(out,!call,true,first,chunks[call],chunks[call]);char line[16384]{};
      REQUIRE(find(out,call?"merger_optimize_step":"merger_optimize_begin",line));CHECK(number(line,"root_policy",1)&&number(line,"last_initial_minimum_mutations_including_ua",1));fclose(out);
      const auto next=first+chunks[call];inspect(w,h,main,true,next,last,e);CHECK(last.state.operation.rounds.root_policy==mutation_record_root_policy::exclude_ua&&
        last.state.operation.rounds.sampling_policy==minimum_sampling_policy::full_minimum_trees&&last.state.operation.rounds.radii.refresh_whole);
      out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_status(builder);",out,e,0));REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"count",4)&&number(line,"root_policy",1));
      REQUIRE(find(out,"optimizer_progress",line));CHECK(number(line,"next_iteration",next)&&number(line,"idle_iterations",next-1)&&number(line,"best_objective",0)&&number(line,"public_add_attempts",4*next));fclose(out);
      CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*input));first=next;}
    CHECK(first==10&&last.state.progress.idle_iterations==9&&last.state.progress.public_add_attempts==40);publish(w,h,held,directory,true,&last,e);
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-counted-begin-script-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i?fc::emit(quiet(),g,{.memory=&memory},e):ac::ct::emit(g,{.memory=&memory},e);if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  ct(paths[0],directory,false);ct(paths[0],directory,true);silent(paths[1],directory);for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("authored trailing COUNT4 matches native and pure literals, preserves generic step/status and ten quiet iterations with source-free owners");return failures?1:0;}
