#include "weighted_radii_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wr=weighted_radii_test;namespace wt=radius_walk_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"native score cost science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model star(unsigned families=0){fc::model m{};m.nodes=10+2*families;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=8+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,0,root,0,-0.0f);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,2+i,clade++,float(i+2));}
    fc::add(m,graft,2+2*color,0,1);fc::add(m,graft,3+2*color,1,1);}return m;}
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
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;o.max_search_leaves=16;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
constexpr uint64_t ids[]{16,23,32,39,48,55};
void strict(const wt::model& m,uint64_t expected,uint64_t expected_ua){uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(m.score(score,ua,assigned));CHECK(score==expected&&ua==expected_ua);
  wt::pair moves[wt::pair_capacity]{};size_t count{};REQUIRE(m.enumerate(2,moves,count));uint64_t n{};for(uint64_t i=0;i<count;++i)if(moves[i].valid&&moves[i].score<score){REQUIRE(n<6);
    CHECK(i==ids[n]&&moves[i].score+1==score&&moves[i].ua==ua&&int64_t(moves[i].score)-int64_t(score)==-1);++n;}CHECK(count==56&&n==6);}
void literals(){strict(tree(star()),6,0);const auto full=proper();const auto model=tree(full);uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(model.score(score,ua,assigned));
  CHECK(score==8&&ua==1);for(uint64_t n=0;n<full.nodes;++n)for(unsigned p=0;p<3;++p)CHECK(assigned[n][p]==full.state[n][p]);const auto fragment=fc::fragment(full,2);CHECK(fragment.state[0][1]==1);strict(tree(fragment),7,1);
  const fc::model outputs[]{star(),star(3),proper(3)};constexpr uint64_t nodes[]{10,16,20},edges[]{9,39,43},mutations[]{6,21,26};
  for(unsigned i=0;i<3;++i){uint64_t m{};for(uint64_t e=0;e<outputs[i].edges;++e)for(unsigned p=0;p<3;++p)m+=outputs[i].state[outputs[i].arcs[e].parent][p]!=outputs[i].state[outputs[i].arcs[e].child][p];
    CHECK(outputs[i].nodes==nodes[i]&&outputs[i].edges==edges[i]&&m==mutations[i]);}
  // Reference NC0 imports its raw-score shortlist without PC filtering. PC1
  // strict moves correspond; zero/signed PC retain the existing L3 contract.
}
larch3::automatic_round_options policy(unsigned lanes,int32_t pc=1,uint64_t query=0){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=1;p.patience=4;
  p.source_bytes=p.initial_tree_bytes=32*mib;p.sampling_policy=minimum_sampling_policy::full_minimum_trees;p.selection.switch_after=__UINT64_MAX__;p.selection.radius=2;p.selection.pair_cap=64;p.radii.max_stages=1;
  p.explicit_scan_lanes=true;p.explicit_scoring=pc>=0;auto& s=p.radii.scoring;s.parsimony_coefficient=pc;s.novelty_coefficient=0;s.delta_ceiling=-1;s.max_moves=6;s.query_bytes=query;
  s.scan_lanes=1;s.evaluation_lanes=lanes;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;return p;}
void closed(const larch3::resident_merger_auto_rounds_report& n){const auto& d=n.last.last;const auto& c=d.common;CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!c.controller.current_bytes&&
  !d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&!d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes&&!d.selected_waves.working.current_bytes&&!d.selected_waves.assigned.current_bytes);
  for(unsigned row=0;row<4;++row)CHECK(!n.initial_trees[row].current_bytes&&!c.working[row].current_bytes&&!c.assigned[row].current_bytes&&!c.extracted[row].current_bytes&&
    !d.query[row].limit_bytes&&!d.query[row].allocations&&!d.query[row].current_bytes);}
void selected_phase(const larch3::resident_merger_auto_best_report& d,uint64_t calls,uint64_t jobs,uint64_t last_count,bool fragment){const auto& s=d.selected_waves;const auto& bank=d.evaluation_waves;
  if(!jobs){CHECK(!s.lanes&&!s.attempted&&!s.generated&&!s.preparation_attempted&&!s.last_count&&!bank.working.owners&&!bank.assigned.owners&&!bank.working.allocations&&!bank.assigned.allocations&&
      !bank.working.tracked_copy_bytes&&!bank.assigned.tracked_copy_bytes);return;}
  CHECK(bank.working.owners==4&&bank.assigned.owners==4&&bank.working.limit_bytes==16*mib&&bank.assigned.limit_bytes==64*mib&&s.lanes==4&&!s.lane_reserved_bytes&&!s.working.owners&&!s.assigned.owners&&
    s.attempted==calls&&s.verified==calls&&s.completed==calls&&s.initialized_lanes==jobs&&s.submitted==jobs&&s.succeeded==jobs&&s.generated==jobs&&!s.failed&&!s.cancelled&&!s.queries&&!s.evaluated&&
    s.preparation_attempted==calls&&s.preparation_completed==calls&&s.preparation_submitted==jobs&&s.preparation_succeeded==jobs&&!s.preparation_failed&&!s.preparation_cancelled&&s.last_count==last_count);
  for(uint64_t i=0;i<last_count;++i){const auto& lane=s.last[i];const auto& p=lane.preparation;CHECK(lane.initialized&&lane.replay.begun&&lane.replay.rolled_back&&lane.replay.assignment.attempted&&
      lane.replay.assignment.verified&&lane.replay.assignment.add_attempted&&lane.replay.assignment.added&&!lane.term.attempted&&lane.preparation_status==merge_preparation_status::succeeded&&
      p.prepared&&p.scope==merge_preparation_scope::structural&&p.kind==(fragment?merge_preparation_kind::anchored_tree:merge_preparation_kind::complete)&&p.source_nodes==11&&p.source_edges==10&&p.boundary_entries==uint64_t(fragment));
    if(fragment)CHECK(lane.prepared_fragment.local_staged&&lane.prepared_fragment.attached&&lane.prepared_fragment.boundary_entries==1&&!lane.prepared_add.attempted);
    else CHECK(lane.prepared_add.structural&&lane.prepared_add.added&&!lane.prepared_fragment.attempted);}}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const fc::model& expected,error& e){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));
  CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(wr::science(*g,expected,scratch,e,'k'));
  static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&
    w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(wr::science(*g,expected,scratch,e,'k')&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));}
bool number(const char* line,const char* key,uint64_t expected){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;p+=strlen(pattern);char* end{};
  const auto n=strtoull(p,&end,10);return end>p&&n==expected&&(!*end||*end==' '||*end=='\n');}
bool integer(const char* line,const char* key,int64_t expected){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;p+=strlen(pattern);char* end{};
  const auto n=strtoll(p,&end,10);return end>p&&n==expected&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[65536]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);while(fgets(line,sizeof line,f)){
  if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits=1){larch3::dispatch_result d{};
  return f.begin(text(command),e)&&f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,out,d,e)&&d.committed_commands==commits;}
void native_pass(const larch3::resident_merger_auto_best_report& d,uint64_t count,uint64_t start,uint64_t baseline,uint64_t ua,int32_t pc){const auto& b=d.evaluation_waves;const auto& last=d.native_cost_last;
  CHECK(d.evaluation_complete&&!d.captured&&!d.partition_prefix&&!d.queries&&d.native_cost_attempted==6*count&&d.native_cost_completed==6*count&&
    !d.evaluation_batches_attempted&&!d.evaluation_batches_verified&&!d.evaluation_batches_completed&&!d.evaluation_last.eligible&&!d.evaluation_last.batch.started&&
    !b.attempted&&!b.verified&&!b.completed&&!b.initialized_lanes&&!b.submitted&&!b.succeeded&&!b.failed&&!b.cancelled&&!b.generated&&!b.queries&&!b.evaluated&&
    !b.last_count&&!b.last_batch.started&&!b.preparation_attempted&&!b.last_preparation_batch.started&&last.row==count-1&&last.source_id==start+count-1&&!last.stage&&!last.generation&&
    last.rank==5&&last.native_pairs==56&&last.baseline_score==baseline&&last.baseline_ua_score==ua&&last.recipe.candidate_index==55&&last.recipe.src==9&&last.recipe.dst==8&&
    last.recipe.score==baseline-1&&last.recipe.ua_score==ua&&last.term.attempted&&last.term.complete&&last.term.negative==bool(pc)&&last.term.parsimony_delta==-1&&
    last.term.cost==-int64_t(pc)&&!last.term.query.attempted&&!last.term.query.novel_partitions&&last.problem==errc::none&&!last.problem_offset);
  for(uint64_t row=0;row<count;++row){const auto& c=d.common;const auto& term=d.cost_last[row];CHECK(c.baseline_score_status[row]==sampling_job_status::succeeded&&c.baseline_score[row].score==baseline&&
    c.baseline_score[row].ua_score==ua&&c.phase.jobs[row].search.baseline_score==baseline&&c.phase.jobs[row].search.baseline_ua_score==ua&&d.evaluated[row]==6&&d.negative[row]==(pc?6u:0u)&&
    d.selected_count[row]==(pc?6u:0u)&&term.attempted&&term.complete&&term.parsimony_delta==-1&&term.cost==-int64_t(pc)&&!term.query.attempted&&!d.query[row].limit_bytes&&
    !d.evaluation_last.jobs[row].eligible&&!d.evaluation_last.jobs[row].begun&&!d.evaluation_last.jobs[row].assignment.attempted);
    for(uint64_t k=0;k<d.selected_count[row];++k){const auto& recipe=d.selected[row][k];CHECK(recipe.move.candidate_index==ids[k]&&recipe.move.score==baseline-1&&recipe.move.ua_score==ua&&
        recipe.parsimony_delta==-1&&recipe.cost==-1&&!recipe.novel_partitions);}}}
void whole(const char* path,const char* directory,unsigned lanes,uint64_t& serial_reservation){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,1,policy(lanes),n,e));const auto& d=n.last.last;const auto& c=d.common;
    CHECK(n.completed&&n.initial.rows[0].score==6&&!n.initial.rows[0].ua_score&&n.observed_pre_iteration_objective==6&&n.baseline_added==1&&n.alternatives_added==6&&n.public_add_attempts==7&&
      n.status.nodes==16&&n.status.edges==39&&d.evaluated[0]==6&&d.negative[0]==6&&d.selected_count[0]==6&&!d.queries&&c.last.rank==5&&c.last.jobs[0].assignment.added&&
      n.merge.graphs_added==8&&n.merge.source_nodes==86&&n.merge.source_edges==78&&n.merge.duplicate_nodes==63&&n.merge.duplicate_edges==39);
    const uint64_t trials=lanes==1?68:56;CHECK(c.phase.jobs[0].working.trial_started==trials&&c.phase.jobs[0].working.trial_rolled_back==trials&&!c.phase.jobs[0].working.trial_committed&&
      c.phase.jobs[0].working.node_slots==10+trials&&c.phase.jobs[0].working.edge_slots==9+3*trials);
    if(lanes==1){serial_reservation=n.reserved_bytes;CHECK(!d.native_cost_attempted&&!d.native_cost_completed&&d.evaluation_batches_completed==6&&d.evaluation_last.eligible&&
        d.evaluation_last.jobs[0].assignment.attempted&&d.evaluation_last.jobs[0].assignment.verified&&c.replay_batches_completed==6&&!d.selected_waves.attempted);}
    else{native_pass(d,1,12,6,0,1);selected_phase(d,2,6,2,false);CHECK(n.reserved_bytes==serial_reservation+80*mib&&c.replay_batches_completed==2);
      for(unsigned i=0;i<2;++i){const auto& lane=d.selected_waves.last[i];CHECK(lane.row==0&&lane.source_id==12&&!lane.generation&&lane.rank==4+i&&lane.selected_count==6&&
          lane.replay.selected.candidate_index==ids[4+i]&&lane.replay.assignment.score==5&&!lane.replay.assignment.ua_score);}}
    closed(n);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,star(3),e);
    if(lanes>1){FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_response(out,"copied",n));char line[65536]{};REQUIRE(find(out,"merger_optimize",line));
      CHECK(number(line,"last_candidate_wave_generated",0)&&number(line,"last_selected_wave_generated",6)&&number(line,"last_selected_wave_preparation_succeeded",6)&&
        number(line,"last_native_cost_attempted",6)&&number(line,"last_native_cost_completed",6)&&number(line,"last_native_cost_candidate_index",55)&&
        number(line,"last_native_cost_query_attempted",0)&&integer(line,"last_native_cost_parsimony_delta",-1)&&integer(line,"last_native_cost_cost",-1));fclose(out);}
  }CHECK(!main.current());}
void anchored(const char* path,const char* directory){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();auto p=policy(4);p.selection.iteration=p.selection.switch_after=1;p.selection.min_leaves=p.selection.max_leaves=8;
    larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,2,p,n,e));const auto& d=n.last.last;const auto& c=d.common;native_pass(d,2,12,7,1,1);selected_phase(d,3,12,4,true);
    CHECK(n.completed&&n.observed_pre_iteration_objective==8&&n.baseline_added==2&&n.alternatives_added==12&&n.public_add_attempts==14&&n.status.nodes==20&&n.status.edges==43&&
      c.fragment_baselines_added==2&&c.fragment_alternatives_added==12&&c.replay_batches_completed==3&&n.merge.graphs_added==1&&n.merge.source_nodes==14&&n.merge.source_edges==13&&
      n.merge.fragment_calls==14&&n.merge.fragment_context_attachments==14&&n.merge.duplicate_nodes==132&&n.merge.duplicate_edges==108);
    for(unsigned row=0;row<2;++row)CHECK(n.initial.rows[row].id==12+row&&n.initial.rows[row].score==8&&n.initial.rows[row].ua_score==1&&c.rows[row].proper&&c.rows[row].boundary_entries==1&&
      c.baseline[row].verified&&c.baseline[row].added&&c.baseline[row].score==7&&c.baseline[row].ua_score==1);
    for(unsigned i=0;i<4;++i){const auto& lane=d.selected_waves.last[i];CHECK(lane.row==i%2&&lane.source_id==12+i%2&&lane.rank==4+i/2&&lane.selected_count==6&&
      lane.replay.selected.candidate_index==48+7*(i/2)&&lane.replay.assignment.score==6&&lane.replay.assignment.ua_score==1);}
    closed(n);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,proper(3),e);
  }CHECK(!main.current());}
void script_zero_query(const char* path,const char* directory){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};FILE* out=tmpfile();REQUIRE(out&&submit(f,w,
      "merger_optimize(builder,1979,12,1,sampling(minimum_uniform,33554432,33554432),rounds(1,4,1,64,6,execution(1,4,4194304,16777216,scoring(1,0,0))));",out,e));char line[65536]{};REQUIRE(find(out,"merger_optimize",line));
    CHECK(number(line,"parsimony_coefficient",1)&&number(line,"novelty_coefficient",0)&&number(line,"query_limit_bytes",0)&&number(line,"baseline_added",1)&&number(line,"alternatives_added",6)&&
      number(line,"cumulative_graphs_added",8)&&number(line,"cumulative_source_nodes",86)&&number(line,"cumulative_source_edges",78)&&number(line,"last_candidate_wave_generated",0)&&number(line,"last_candidate_wave_queries",0)&&
      number(line,"last_selected_wave_generated",6)&&number(line,"last_selected_wave_preparation_succeeded",6)&&number(line,"last_candidate_wave_working_owners",4)&&
      number(line,"last_native_cost_attempted",6)&&number(line,"last_native_cost_completed",6)&&number(line,"last_native_cost_source_id",12)&&number(line,"last_native_cost_baseline_score",6)&&
      number(line,"last_native_cost_score",5)&&number(line,"last_native_cost_ua_score",0)&&number(line,"last_native_cost_query_attempted",0)&&integer(line,"last_native_cost_cost",-1));
    REQUIRE(find(out,"merger_optimize_stage",line));CHECK(number(line,"evaluated",6)&&number(line,"negative",6)&&number(line,"selected",6)&&number(line,"evaluation_batches",0)&&number(line,"import_batches",2));fclose(out);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,star(3),e);
  }CHECK(!main.current()&&!parse.current());}
void zero_saved(const char* path,const char* directory){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::automatic_run_options p{};p.total_iterations=2;p.rounds=policy(4,0,__UINT64_MAX__);larch3::resident_merger_auto_chunk_report first{};
    REQUIRE(w.begin_merger_automatic(h,12,p,first,e));const auto& n=first.work.rounds;const auto& d=n.last.last;native_pass(d,1,12,6,0,0);selected_phase(d,0,0,0,false);closed(n);
    CHECK(first.completed&&!first.run_completed&&first.after.next_iteration==1&&n.baseline_added==1&&!n.alternatives_added&&n.public_add_attempts==1&&n.merge.graphs_added==2&&n.status.nodes==10&&n.status.edges==9);
    larch3::command_frontend f{parse};FILE* out=tmpfile();REQUIRE(out&&submit(f,w,"merger_optimize_step(builder,1);",out,e));char line[65536]{};REQUIRE(find(out,"merger_optimize_step",line));
    CHECK(number(line,"first_iteration",1)&&number(line,"baseline_added",1)&&number(line,"alternatives_added",0)&&number(line,"public_add_attempts",1)&&number(line,"run_completed",1)&&
      number(line,"last_candidate_wave_generated",0)&&number(line,"last_selected_wave_generated",0)&&number(line,"last_candidate_wave_working_owners",0)&&number(line,"last_candidate_wave_output_owners",0)&&
      number(line,"last_native_cost_attempted",6)&&number(line,"last_native_cost_completed",6)&&number(line,"last_native_cost_source_id",13)&&number(line,"last_native_cost_negative",0)&&integer(line,"last_native_cost_cost",0));fclose(out);
    larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));const auto& r=status.state.operation.rounds;const auto& a=status.state.progress;
    CHECK(status.initialized&&!status.stale&&status.ready&&status.usable&&status.state.count==1&&status.state.start==12&&status.state.operation.total_iterations==2&&r.radii.scoring.parsimony_coefficient==0&&
      !r.radii.scoring.novelty_coefficient&&r.radii.scoring.query_bytes==__UINT64_MAX__&&r.radii.scoring.max_moves==6&&r.radii.scoring.evaluation_lanes==4&&a.next_iteration==2&&a.terminal&&!a.failed&&
      a.public_add_attempts==2&&a.best_observed_objective==6&&a.idle_iterations==1&&a.iteration_limit_reached&&!a.patience_triggered);
    out=tmpfile();REQUIRE(out&&submit(f,w,"merger_optimize_status(builder);",out,e,0));REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"ready",1)&&number(line,"usable",1));fclose(out);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
    larch3::object_handle owned{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,owned,published,e)&&w.retire_merger(h,retired,e));
    CHECK(published.common.merge.graphs_added==3&&published.common.merge.source_nodes==30&&published.common.merge.source_edges==27&&published.common.merge.duplicate_nodes==18&&published.common.merge.duplicate_edges==18&&!retired.released.current_bytes);
    memory_budget scratch{16*mib},writer{8*mib};const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(wr::science(*g,star(),scratch,e,'h'));char saved[600]{};snprintf(saved,sizeof saved,"%s/zero.pb",directory);native_save_metrics encoded{};
    larch3::object_handle restored{};REQUIRE(w.save_graph(owned,saved,writer,e,encoded)&&w.load("restored",saved,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(wr::science(*g,star(),scratch,e,'h')&&!unlink(saved)&&!scratch.current()&&!writer.current());
    out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_chunk_response(out,"copied",true,first));REQUIRE(find(out,"merger_optimize_begin",line));CHECK(number(line,"last_candidate_wave_generated",0)&&number(line,"last_candidate_wave_working_owners",0)&&
      number(line,"last_native_cost_completed",6)&&number(line,"last_native_cost_source_id",12)&&number(line,"last_native_cost_query_attempted",0)&&integer(line,"last_native_cost_cost",0));fclose(out);
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-native-cost-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(i?proper():star(),g,{.memory=&memory},e)||!save_native(g,paths[i],writer,e))return 1;}
  uint64_t serial_reservation{};whole(paths[0],directory,1,serial_reservation);whole(paths[0],directory,4,serial_reservation);anchored(paths[1],directory);script_zero_query(paths[0],directory);zero_saved(paths[0],directory);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("NC0 native costs preserve strict whole/proper payloads and verified selected outputs without evaluation assignments or query owners");return failures?1:0;}
