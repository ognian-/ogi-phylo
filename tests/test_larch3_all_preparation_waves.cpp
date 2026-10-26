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
namespace wr=weighted_radii_test;namespace wt=radius_walk_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"ALL structural preparation science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
// Three exterior C leaves uniquely force their parent to C at site2. The
// selected STAR instead keeps A there, with one fixed-UA boundary change.
fc::model proper(unsigned families=0){fc::model m{};m.nodes=14+2*families;m.state[1][1]=1;fc::add(m,0,1,0,11);fc::add(m,1,2,0,17);
  for(unsigned i=0;i<3;++i){m.name[3+i]=uint8_t('i'+i);m.state[3+i][1]=1;fc::add(m,1,3+i,1+i,float(23+2*i));}
  for(unsigned i=0;i<8;++i){m.name[6+i]=uint8_t('a'+i);m.state[6+i][0]=uint8_t(i/2);fc::add(m,2,6+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=12+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,1,root,0,17);unsigned clade{};
    for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,6+i,clade++,float(i+2));}
    fc::add(m,graft,6+2*color,0,1);fc::add(m,graft,7+2*color,1,1);}return m;}
wt::model tree(const fc::model& source){wt::model out{};out.slots=out.count=out.source_nodes=source.nodes;out.edge_slots=source.edges;
  for(uint64_t n=0;n<source.nodes;++n){out.active[n]=n;out.nodes[n].active=true;out.nodes[n].kind=!n?node_kind::ua:source.name[n]?node_kind::leaf:node_kind::inner;
    for(unsigned s=0;s<3;++s)out.nodes[n].bases[s]=source.state[n][s];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];out.edges[e]={a.parent,a.child,a.weight,true};out.nodes[a.parent].children[out.nodes[a.parent].degree++]=a.child;
    out.nodes[a.child].parent=a.parent;out.nodes[a.child].incoming=e;}return out;}
void literals(){oa::trajectory fixed{},refreshed{};REQUIRE(oa::ladder(false,1,fixed)&&oa::ladder(true,3,refreshed));
  CHECK(fixed.stages[0].profitable==2&&fixed.stages[0].moves[0].index==6&&fixed.stages[0].moves[1].index==15&&fixed.output.nodes==17&&fixed.output.count==26&&fixed.output.mutations==18);
  bool reverse{};for(uint64_t e=0;e<fixed.output.count;++e)if(fixed.output.edges[e].parent==14&&fixed.output.edges[e].child==7)reverse=fc::bits(fixed.output.edges[e].weight)==fc::bits(1);CHECK(reverse);
  CHECK(refreshed.alternatives==4&&refreshed.refreshes==2&&oa::same(refreshed.output,oa::refresh_expected()));
  const auto source=proper();auto full=tree(source);uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(full.score(score,ua,assigned));CHECK(score==8&&ua==1);
  for(uint64_t n=0;n<source.nodes;++n)for(unsigned s=0;s<3;++s)CHECK(assigned[n][s]==source.state[n][s]);
  const auto fragment=fc::fragment(source,2);const auto local=tree(fragment);REQUIRE(local.score(score,ua,assigned));CHECK(score==7&&ua==1&&fragment.state[0][1]==1);
  wt::pair pairs[wt::pair_capacity]{};size_t count{};REQUIRE(local.enumerate(2,pairs,count));constexpr uint64_t ids[]{16,23,32,39,48,55};uint64_t profitable{};
  for(uint64_t i=0;i<count;++i)if(pairs[i].valid&&pairs[i].score<score){REQUIRE(profitable<6);CHECK(i==ids[profitable]&&pairs[i].score==6&&pairs[i].ua==1);++profitable;}
  const auto expected=proper(3);uint64_t mutations{};for(uint64_t e=0;e<expected.edges;++e)for(unsigned s=0;s<3;++s)mutations+=expected.state[expected.arcs[e].parent][s]!=expected.state[expected.arcs[e].child][s];
  CHECK(count==56&&profitable==6&&expected.nodes==20&&expected.edges==43&&mutations==26);}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;o.max_search_leaves=16;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
larch3::automatic_round_options policy(unsigned lanes,unsigned stages=1){larch3::automatic_round_options p{};p.move_policy=larch3::automatic_move_policy::all_profitable;p.explicit_scan_lanes=true;
  p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;p.sampling_policy=minimum_sampling_policy::full_minimum_trees;
  p.selection.switch_after=__UINT64_MAX__;p.selection.radius=2;p.selection.pair_cap=64;p.radii.max_stages=stages;p.radii.refresh_whole=stages>1;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
  auto& s=p.radii.scoring;s.delta_ceiling=-1;s.max_moves=0;s.query_bytes=0;s.scan_lanes=1;s.evaluation_lanes=lanes;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;return p;}
void closed(const larch3::resident_merger_auto_rounds_report& n){const auto& d=n.last.last;const auto& c=d.common;CHECK(!d.shortlist_applied&&!d.evaluation_complete&&!d.captured&&!d.partition_prefix&&!d.queries&&
  !d.evaluation_batches_attempted&&!d.evaluation_batches_verified&&!d.evaluation_batches_completed&&!d.evaluation_last.eligible&&!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&
  !c.controller.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&!d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!d.evaluated[i]&&!d.negative[i]&&!d.selected_count[i]&&!d.cost_last[i].attempted&&!d.query[i].current_bytes&&
    !n.initial_trees[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes);}
void prepared(const larch3::resident_merger_auto_best_report& d,uint64_t calls,uint64_t jobs,uint64_t last_count,bool fragment){const auto& b=d.evaluation_waves;
  const uint64_t nodes=fragment?11:10,edges=nodes-1;
  CHECK(b.lanes==4&&b.lane_reserved_bytes==80*mib&&b.attempted==calls&&b.verified==calls&&b.completed==calls&&b.submitted==jobs&&b.succeeded==jobs&&b.generated==jobs&&
    b.initialized_lanes==jobs&&!b.failed&&!b.cancelled&&!b.queries&&!b.evaluated&&b.preparation_attempted==calls&&b.preparation_completed==calls&&b.preparation_submitted==jobs&&
    b.preparation_succeeded==jobs&&!b.preparation_failed&&!b.preparation_cancelled&&b.last_count==last_count&&b.last_preparation_batch.started&&
    b.last_preparation_batch.submitted==last_count&&b.last_preparation_batch.succeeded==last_count&&!b.last_preparation_batch.failed&&!b.last_preparation_batch.cancelled&&
    b.working.owners==4&&b.assigned.owners==4&&b.working.limit_bytes==16*mib&&b.assigned.limit_bytes==64*mib&&!b.working.current_bytes&&!b.assigned.current_bytes);
  for(uint64_t i=0;i<last_count;++i){const auto& lane=b.last[i];const auto& p=lane.preparation;CHECK(lane.initialized&&lane.replay.begun&&lane.replay.rolled_back&&
      lane.replay.assignment.verified&&lane.replay.assignment.add_attempted&&lane.replay.assignment.added&&!lane.term.attempted&&lane.preparation_status==merge_preparation_status::succeeded&&
      p.attempted&&p.prepared&&!p.cancelled&&p.problem==errc::none&&p.scope==merge_preparation_scope::structural&&p.kind==(fragment?merge_preparation_kind::anchored_tree:merge_preparation_kind::complete)&&
      p.source_nodes==nodes&&p.source_edges==edges&&p.structural_nodes==nodes&&p.structural_clade_edges==edges&&p.structural_names==(fragment?8u:5u)&&p.structural_unique_names==p.structural_names&&
      !p.structural_generated_names&&p.structural_partition_entries==edges+p.structural_names&&p.boundary_entries==uint64_t(fragment)&&p.structural_payload_bytes&&p.budget_current_bytes&&p.budget_peak_bytes<=4*mib);
    if(fragment){const auto& a=lane.prepared_fragment;CHECK(a.attempted&&a.local_staged&&a.attached&&a.problem==errc::none&&a.source_nodes==11&&a.source_edges==10&&a.boundary_entries==1&&
        a.structural_nodes==10&&a.work.internal_edges==9&&a.work.context_attachments==1&&!lane.prepared_add.attempted);}
    else{const auto& a=lane.prepared_add;CHECK(a.attempted&&a.added&&a.structural&&a.problem==errc::none&&a.source_nodes==nodes&&a.source_edges==edges&&a.structural_nodes==nodes&&!lane.prepared_fragment.attempted);}}
  for(uint64_t i=last_count;i<4;++i)CHECK(!b.last[i].initialized&&!b.last[i].preparation.attempted&&!b.last[i].prepared_add.attempted&&!b.last[i].prepared_fragment.attempted);}
void history(const merge_metrics& m,uint64_t graphs,uint64_t nodes,uint64_t edges,uint64_t dn,uint64_t de){CHECK(m.graphs_added==graphs&&m.add_calls==graphs&&m.add_successes==graphs&&!m.add_failures&&
  m.source_nodes==nodes&&m.source_edges==edges&&m.duplicate_nodes==dn&&m.duplicate_edges==de);}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const fc::model* model,const ac::projection* projection,error& e){
  for(auto source:held.h)REQUIRE(w.drop_graph(source,e));larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};
  const auto exact=[&](const graph& g){return model?wr::science(g,*model,scratch,e,'k'):projection&&ac::science(g,*projection)&&validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);};
  const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(exact(*g));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(exact(*g)&&
    w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.encoded_bytes==encoded.bytes_written&&!unlink(path));}
void complete(const char* path,const char* directory,unsigned lanes,uint64_t& serial_reservation){oa::trajectory expected{};REQUIRE(oa::ladder(false,1,expected));memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,2,policy(lanes),n,e));const auto& d=n.last.last;const auto& c=d.common;
    CHECK(n.completed&&n.count==2&&n.completed_iterations==1&&n.baseline_added==2&&n.alternatives_added==4&&n.public_add_attempts==6&&n.observed_pre_iteration_objective==5&&
      n.status.nodes==17&&n.status.edges==26&&c.last.rank==1&&c.last.eligible==2&&c.replay_batches_completed==(lanes==1?2u:1u));
    for(unsigned row=0;row<2;++row)CHECK(n.initial.rows[row].id==12+row&&n.initial.rows[row].score==4&&!n.initial.rows[row].ua_score&&c.phase.jobs[row].search.profitable_pairs==2&&
      c.baseline[row].verified&&c.baseline[row].added&&c.last.jobs[row].selected.candidate_index==15&&c.last.jobs[row].assignment.added);
    if(lanes==1){serial_reservation=n.reserved_bytes;CHECK(!d.evaluation_waves.lanes&&!d.evaluation_waves.preparation_attempted&&!d.evaluation_waves.last_preparation_batch.started);}
    else{prepared(d,1,4,4,false);CHECK(n.reserved_bytes==serial_reservation+80*mib);constexpr uint64_t rows[]{0,1,0,1},ranks[]{0,0,1,1},ids[]{6,6,15,15};
      for(unsigned i=0;i<4;++i){const auto& lane=d.evaluation_waves.last[i];CHECK(lane.row==rows[i]&&lane.source_id==12+rows[i]&&!lane.generation&&lane.rank==ranks[i]&&lane.native_pairs==20&&
        lane.replay.selected.candidate_index==ids[i]&&lane.replay.assignment.score==3&&!lane.replay.assignment.ua_score);}}
    history(n.merge,7,71,66,48,40);closed(n);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,nullptr,&expected.output,e);
  }CHECK(!main.current());}
void anchored(const char* path,const char* directory){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();auto p=policy(4);p.selection.iteration=p.selection.switch_after=1;p.selection.min_leaves=p.selection.max_leaves=8;
    larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,2,p,n,e));const auto& d=n.last.last;const auto& c=d.common;prepared(d,3,12,4,true);
    CHECK(n.completed&&n.baseline_added==2&&n.alternatives_added==12&&n.public_add_attempts==14&&n.observed_pre_iteration_objective==8&&n.status.nodes==20&&n.status.edges==43&&
      c.fragment_baselines_added==2&&c.fragment_alternatives_added==12&&!c.whole_baselines_added&&!c.whole_alternatives_added&&c.replay_batches_completed==3&&
      n.merge.graphs_added==1&&n.merge.source_nodes==14&&n.merge.source_edges==13&&n.merge.fragment_calls==14&&n.merge.fragment_context_attachments==14&&n.merge.duplicate_nodes==132&&n.merge.duplicate_edges==108);
    for(unsigned row=0;row<2;++row){const auto& r=c.rows[row];CHECK(n.initial.rows[row].id==12+row&&n.initial.rows[row].score==8&&n.initial.rows[row].ua_score==1&&r.proper&&!r.whole&&
      r.extracted&&r.boundary_entries==1&&r.selection.selected_node==2&&r.selection.selected_leaves==8&&c.baseline[row].score==7&&c.baseline[row].ua_score==1&&
      c.phase.jobs[row].search.profitable_pairs==6&&c.last.jobs[row].selected.candidate_index==55&&c.last.jobs[row].assignment.added);}
    for(unsigned i=0;i<4;++i){const auto& lane=d.evaluation_waves.last[i];CHECK(lane.row==i%2&&lane.source_id==12+i%2&&!lane.generation&&lane.rank==4+i/2&&
      lane.replay.selected.candidate_index==48+7*(i/2)&&lane.replay.assignment.score==6&&lane.replay.assignment.ua_score==1);}
    closed(n);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));const auto expected=proper(3);publish(w,h,held,directory,&expected,nullptr,e);
  }CHECK(!main.current());}
bool number(const char* line,const char* key,uint64_t value){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;p+=strlen(pattern);
  char* end{};const auto actual=strtoull(p,&end,10);return end>p&&actual==value&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[32768]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits){larch3::dispatch_result d{};
  return f.begin(text(command),e)&&f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,out,d,e)&&d.committed_commands==commits;}
void resumed_refresh(const char* path,const char* directory){oa::trajectory expected{};REQUIRE(oa::ladder(true,3,expected));memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::automatic_run_options p{};p.total_iterations=2;p.rounds=policy(4,3);larch3::resident_merger_auto_chunk_report first{};
    REQUIRE(w.begin_merger_automatic(h,12,p,first,e));const auto& n=first.work.rounds;const auto& ladder=n.last;const auto& d=ladder.last;prepared(d,2,4,2,false);
    CHECK(first.completed&&!first.run_completed&&first.after.next_iteration==1&&n.observed_pre_iteration_objective==5&&n.baseline_added==3&&n.alternatives_added==4&&n.public_add_attempts==7&&
      n.refresh_completed==2&&ladder.source_generation[0]==2&&ladder.last_refresh.rows[0].id==14&&ladder.last_refresh.rows[0].score==2&&ladder.last_refresh.preparation.minimum_mutations==2&&
      d.evaluation_waves.last_stage==1&&d.evaluation_waves.last_generation==1&&d.evaluation_waves.last_source_id==12);
    for(unsigned i=0;i<2;++i){const auto& lane=d.evaluation_waves.last[i];CHECK(lane.generation==1&&lane.replay.selected.candidate_index==expected.stages[1].moves[i].index&&lane.replay.assignment.added);}
    history(n.merge,8,81,75,55,44);closed(n);larch3::command_frontend frontend{parse};FILE* out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_step(builder,1);",out,e,1));char line[32768]{};
    REQUIRE(find(out,"merger_optimize_step",line));CHECK(number(line,"first_iteration",1)&&number(line,"baseline_added",3)&&number(line,"alternatives_added",0)&&number(line,"public_add_attempts",3));fclose(out);
    larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));CHECK(status.state.progress.next_iteration==2&&status.state.progress.terminal&&
      status.state.progress.best_observed_objective==2&&status.state.progress.public_add_attempts==10&&status.state.operation.rounds.radii.scoring.evaluation_lanes==4);
    out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_status(builder);",out,e,0));REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"ready",1)&&number(line,"usable",1));fclose(out);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,nullptr,&expected.output,e);
    // Reports contain no artifact/source pointers: serialize the real first
    // preparation packet after source slots and the merger have retired.
    out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_chunk_response(out,"copied",true,first));REQUIRE(find(out,"merger_optimize_begin",line));
    CHECK(number(line,"last_candidate_wave_generated",4)&&number(line,"last_candidate_wave_generation",1)&&number(line,"last_candidate_wave_output_current_bytes",0));fclose(out);
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-all-preparation-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i?fc::emit(proper(),g,{.memory=&memory},e):ac::ct::emit(g,{.memory=&memory},e);if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  uint64_t serial_reservation{};complete(paths[0],directory,1,serial_reservation);complete(paths[0],directory,4,serial_reservation);anchored(paths[1],directory);resumed_refresh(paths[0],directory);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("ALL structural preparation reuses the lane bank and preserves exact whole/proper imports, refresh and source-free ownership");return failures?1:0;}
