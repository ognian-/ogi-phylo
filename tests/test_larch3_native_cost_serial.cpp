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
namespace wr=weighted_radii_test;namespace wt=radius_walk_test;namespace fc=final_context_test;namespace ac=all_collect_test;namespace wb=weighted_best_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"serial native cost science assertion at %d\n",line);++failures;}}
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
larch3::automatic_round_options policy(uint64_t k=6,int32_t pc=1){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;
  p.sampling_policy=minimum_sampling_policy::full_minimum_trees;p.selection.switch_after=__UINT64_MAX__;p.selection.radius=2;p.selection.pair_cap=64;p.radii.max_stages=1;
  auto& s=p.radii.scoring;s.parsimony_coefficient=pc;s.delta_ceiling=-1;s.max_moves=k;s.query_bytes=__UINT64_MAX__;s.evaluation_work_bytes=__UINT64_MAX__;s.evaluation_output_bytes=0;return p;}
void cheap(const larch3::resident_merger_auto_best_report& d,uint64_t calls){CHECK(d.evaluation_complete&&d.native_cost_attempted==calls&&d.native_cost_completed==calls&&!d.captured&&!d.partition_prefix&&!d.queries&&
  !d.evaluation_batches_attempted&&!d.evaluation_batches_verified&&!d.evaluation_batches_completed&&!d.evaluation_last.eligible&&!d.evaluation_last.batch.started&&
  !d.evaluation_waves.lanes&&!d.evaluation_waves.attempted&&!d.evaluation_waves.generated&&!d.evaluation_waves.working.owners&&!d.evaluation_waves.assigned.owners&&
  !d.selected_waves.lanes&&!d.selected_waves.attempted&&!d.selected_waves.generated&&!d.selected_waves.preparation_attempted);
  for(unsigned row=0;row<4;++row)CHECK(!d.query[row].limit_bytes&&!d.query[row].allocations&&!d.query[row].current_bytes&&!d.common.working[row].current_bytes&&!d.common.assigned[row].current_bytes&&
    !d.common.extracted[row].current_bytes&&!d.evaluation_last.jobs[row].eligible&&!d.evaluation_last.jobs[row].begun&&!d.evaluation_last.jobs[row].assignment.attempted);}
void closed(const larch3::resident_merger_auto_rounds_report& n){CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!n.last.last.common.controller.current_bytes);
  for(unsigned row=0;row<4;++row)CHECK(!n.initial_trees[row].current_bytes);}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const fc::model* model,const ac::projection* projection,error& e,
    uint64_t graphs=0,uint64_t nodes=0,uint64_t edges=0,uint64_t dn=0,uint64_t de=0){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));
  if(graphs)CHECK(p.common.merge.graphs_added==graphs&&p.common.merge.source_nodes==nodes&&p.common.merge.source_edges==edges&&p.common.merge.duplicate_nodes==dn&&p.common.merge.duplicate_edges==de);
  CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};const auto exact=[&](const graph& g){return model?wr::science(g,*model,scratch,e,'k'):projection&&ac::science(g,*projection)&&
    validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);};const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(exact(*g));static unsigned sequence{};char path[600]{};
  snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(exact(*g)&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));}
bool number(const char* line,const char* key,uint64_t expected){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;p+=strlen(pattern);char* end{};
  const auto n=strtoull(p,&end,10);return end>p&&n==expected&&(!*end||*end==' '||*end=='\n');}
bool integer(const char* line,const char* key,int64_t expected){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;p+=strlen(pattern);char* end{};
  const auto n=strtoll(p,&end,10);return end>p&&n==expected&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[32768]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);while(fgets(line,sizeof line,f)){
  if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits=1){larch3::dispatch_result d{};
  return f.begin(text(command),e)&&f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,out,d,e)&&d.committed_commands==commits;}
void strict_selected(const larch3::resident_merger_auto_rounds_report& n,uint64_t count,bool fragment){const auto& d=n.last.last;const auto& c=d.common;cheap(d,6*count);const uint64_t baseline=fragment?7:6,ua=fragment?1:0;
  CHECK(n.completed&&n.baseline_added==count&&n.alternatives_added==6*count&&n.public_add_attempts==7*count&&c.replay_batches_completed==6&&c.last.rank==5&&c.last.batch.started&&c.last.batch.succeeded==count);
  for(uint64_t row=0;row<count;++row){CHECK(c.baseline_score_status[row]==sampling_job_status::succeeded&&c.baseline_score[row].score==baseline&&c.baseline_score[row].ua_score==ua&&c.phase.jobs[row].search.baseline_score==baseline&&
    c.phase.jobs[row].search.baseline_ua_score==ua&&d.evaluated[row]==6&&d.negative[row]==6&&d.selected_count[row]==6&&c.last.jobs[row].assignment.attempted&&c.last.jobs[row].assignment.verified&&
    c.last.jobs[row].assignment.added&&c.last.jobs[row].assignment.score==baseline-1&&c.last.jobs[row].assignment.ua_score==ua&&c.phase.jobs[row].working.trial_started==62&&
    c.phase.jobs[row].working.trial_rolled_back==62&&!c.phase.jobs[row].working.trial_committed&&c.phase.jobs[row].working.node_slots==72&&c.phase.jobs[row].working.edge_slots==195);
    for(unsigned k=0;k<6;++k)CHECK(d.selected[row][k].move.candidate_index==ids[k]&&d.selected[row][k].move.score==baseline-1&&d.selected[row][k].move.ua_score==ua&&d.selected[row][k].cost==-1&&!d.selected[row][k].novel_partitions);}
  const auto& last=d.native_cost_last;CHECK(last.row==count-1&&last.source_id==11+count&&!last.generation&&!last.stage&&last.rank==5&&last.native_pairs==56&&last.baseline_score==baseline&&last.baseline_ua_score==ua&&
    last.recipe.candidate_index==55&&last.recipe.score==baseline-1&&last.recipe.ua_score==ua&&last.term.complete&&last.term.negative&&last.term.cost==-1&&!last.term.query.attempted);closed(n);}
void strict_case(const char* path,const char* directory,bool fragment){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();auto p=policy();if(fragment){p.selection.iteration=p.selection.switch_after=1;p.selection.min_leaves=p.selection.max_leaves=8;}
    larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,fragment?2:1,p,n,e));strict_selected(n,fragment?2:1,fragment);
    if(fragment)CHECK(n.status.nodes==20&&n.status.edges==43&&n.merge.graphs_added==1&&n.merge.source_nodes==14&&n.merge.source_edges==13&&n.merge.fragment_calls==14&&n.merge.fragment_context_attachments==14&&
        n.merge.duplicate_nodes==132&&n.merge.duplicate_edges==108&&n.last.last.common.rows[0].boundary_entries==1&&n.last.last.common.rows[1].boundary_entries==1);
    else CHECK(n.status.nodes==16&&n.status.edges==39&&n.merge.graphs_added==8&&n.merge.source_nodes==86&&n.merge.source_edges==78&&n.merge.duplicate_nodes==63&&n.merge.duplicate_edges==39);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));const auto expected=fragment?proper(3):star(3);publish(w,h,held,directory,&expected,nullptr,e);
    FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_response(out,"copied",n));char line[32768]{};REQUIRE(find(out,"merger_optimize",line));CHECK(number(line,"last_native_cost_completed",fragment?12:6)&&
      !strstr(line," last_candidate_wave_")&&!strstr(line," last_selected_wave_")&&integer(line,"last_native_cost_cost",-1));fclose(out);
  }CHECK(!main.current());}
void default_literal(){const auto source=wr::fixed();wr::membership empty{};wb::prediction predicted{};larch3::weighted_collect_options p{};REQUIRE(wr::predict(source,2,empty,p,predicted));
  CHECK(predicted.pairs==20&&predicted.valid==12&&predicted.evaluated==12&&predicted.best[0].index==6&&predicted.best[0].move.src==4&&predicted.best[0].move.dst==7&&predicted.best[0].move.score==3&&predicted.best[0].cost==-1);
  const auto projection=ac::prefix(1);CHECK(projection.nodes==17&&projection.count==26&&projection.mutations==18);bool weight{};
  for(uint64_t e=0;e<projection.count;++e)if(projection.edges[e].parent==14&&projection.edges[e].child==7)weight=fc::bits(projection.edges[e].weight)==fc::bits(7);CHECK(weight);}
void bare_default(const char* path,const char* directory,bool scripted){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();if(!scripted){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;
      p.sampling_policy=minimum_sampling_policy::full_minimum_trees;p.selection.switch_after=__UINT64_MAX__;p.selection.radius=2;p.selection.pair_cap=64;larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,1,p,n,e));const auto& d=n.last.last;const auto& c=d.common;cheap(d,1);
      CHECK(n.completed&&!n.operation.explicit_scan_lanes&&!n.operation.explicit_scoring&&n.observed_pre_iteration_objective==5&&n.initial.rows[0].score==4&&n.status.nodes==17&&n.status.edges==26&&d.shortlist_limit==1&&d.eligible_candidates[0]==12&&
        d.shortlisted_candidates[0]==1&&d.native_cost_last.recipe.candidate_index==6&&d.native_cost_last.baseline_score==4&&d.native_cost_last.recipe.score==3&&c.last.jobs[0].assignment.score==3&&c.last.jobs[0].assignment.verified&&
        c.phase.jobs[0].working.trial_started==13&&c.phase.jobs[0].working.trial_rolled_back==13&&c.phase.jobs[0].working.node_slots==23&&c.phase.jobs[0].working.edge_slots==61&&
        n.merge.graphs_added==3&&n.merge.source_nodes==31&&n.merge.source_edges==30&&n.merge.duplicate_nodes==12&&n.merge.duplicate_edges==4);closed(n);
    }else{larch3::command_frontend f{parse};FILE* out=tmpfile();REQUIRE(out&&submit(f,w,"merger_optimize(builder,1979,12,1,sampling(minimum_uniform,33554432,33554432),rounds(1,4,1,64,1));",out,e));char line[32768]{};REQUIRE(find(out,"merger_optimize",line));
      CHECK(!strstr(line," explicit_scan_lanes=")&&!strstr(line," explicit_scoring=")&&!strstr(line," last_candidate_wave_")&&number(line,"last_native_cost_completed",1)&&number(line,"last_native_cost_candidate_index",6)&&
        number(line,"last_native_cost_baseline_score",4)&&number(line,"last_native_cost_score",3)&&number(line,"last_native_cost_query_attempted",0)&&integer(line,"last_native_cost_cost",-1)&&
        number(line,"baseline_added",1)&&number(line,"alternatives_added",1)&&number(line,"cumulative_graphs_added",3)&&number(line,"cumulative_source_nodes",31)&&number(line,"cumulative_source_edges",30));
      REQUIRE(find(out,"merger_optimize_stage",line));CHECK(number(line,"evaluated",1)&&number(line,"negative",1)&&number(line,"selected",1)&&number(line,"evaluation_batches",0)&&number(line,"import_batches",1));fclose(out);}
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));const auto expected=ac::prefix(1);publish(w,h,held,directory,nullptr,&expected,e,3,31,30,12,4);
  }CHECK(!main.current()&&!parse.current());}
void saved_zero(const char* path,const char* directory){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::automatic_run_options p{};p.total_iterations=2;p.rounds=policy(1,0);p.rounds.radii.scoring.delta_ceiling=0;p.rounds.radii.max_stages=2;
    p.rounds.explicit_scan_lanes=true;p.rounds.radii.refresh_whole=true;p.rounds.radii.refresh_seed=1979;p.rounds.radii.refresh_source_bytes=32*mib;larch3::resident_merger_auto_chunk_report first{};REQUIRE(w.begin_merger_automatic(h,12,p,first,e));
    const auto& n=first.work.rounds;const auto& d=n.last.last;cheap(d,2);CHECK(first.completed&&!first.run_completed&&first.after.next_iteration==1&&n.baseline_added==2&&!n.alternatives_added&&n.public_add_attempts==2&&n.refresh_completed==1&&
      n.observed_pre_iteration_objective==5&&n.last.last_refresh.rows[0].id==13&&n.last.last_refresh.preparation.minimum_mutations==4&&d.native_cost_last.generation==1&&d.native_cost_last.stage==1&&d.native_cost_last.rank==0&&
      d.native_cost_last.recipe.candidate_index==12&&d.native_cost_last.recipe.score==2&&d.native_cost_last.baseline_score==4&&d.native_cost_last.term.cost==0&&!d.selected_count[0]&&d.evaluated[0]==1&&
      n.last.retired_work[0].node_slots==22&&n.last.retired_work[0].edge_slots==57&&d.common.phase.jobs[0].working.node_slots==34&&d.common.phase.jobs[0].working.edge_slots==105&&n.status.nodes==14&&n.status.edges==19);closed(n);
    larch3::command_frontend f{parse};FILE* out=tmpfile();REQUIRE(out&&submit(f,w,"merger_optimize_step(builder,1);",out,e));char line[32768]{};REQUIRE(find(out,"merger_optimize_step",line));
    CHECK(number(line,"first_iteration",1)&&number(line,"baseline_added",2)&&number(line,"alternatives_added",0)&&number(line,"last_native_cost_completed",2)&&number(line,"last_native_cost_source_id",14)&&
      number(line,"last_native_cost_stage",1)&&number(line,"last_native_cost_generation",1)&&number(line,"last_native_cost_candidate_index",12)&&integer(line,"last_native_cost_cost",0)&&!strstr(line," last_candidate_wave_"));fclose(out);
    larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));const auto& r=status.state.operation.rounds;const auto& a=status.state.progress;CHECK(status.initialized&&!status.stale&&status.ready&&status.usable&&
      r.radii.scoring.evaluation_lanes==1&&r.radii.scoring.query_bytes==__UINT64_MAX__&&r.radii.scoring.parsimony_coefficient==0&&!r.radii.scoring.novelty_coefficient&&a.next_iteration==2&&a.terminal&&!a.failed&&a.best_observed_objective==4&&!a.idle_iterations&&a.public_add_attempts==4);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));const auto expected=ac::prefix(0);publish(w,h,held,directory,nullptr,&expected,e,5,51,48,33,29);
    out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_chunk_response(out,"copied",true,first));REQUIRE(find(out,"merger_optimize_begin",line));CHECK(number(line,"last_native_cost_completed",2)&&number(line,"last_native_cost_source_id",12)&&
      number(line,"last_native_cost_generation",1)&&integer(line,"last_native_cost_cost",0)&&!strstr(line," last_candidate_wave_"));fclose(out);
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();default_literal();char directory[]="/tmp/ogi-native-cost-serial-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i==2?ac::ct::emit(g,{.memory=&memory},e):fc::emit(i?proper():star(),g,{.memory=&memory},e);if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  strict_case(paths[0],directory,false);strict_case(paths[1],directory,true);bare_default(paths[2],directory,false);bare_default(paths[2],directory,true);saved_zero(paths[2],directory);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("default serial NC0 uses native costs, fresh selected outputs and exact whole/proper/default/saved payloads without a lane bank");return failures?1:0;}
