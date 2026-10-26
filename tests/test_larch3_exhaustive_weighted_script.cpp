#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ac=all_collect_test;namespace rf=weighted_refresh_test;namespace wr=weighted_radii_test;namespace wt=radius_walk_test;namespace wb=weighted_best_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"authored exhaustive weighted science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
void literals(){const auto base=rf::initial();wr::membership prefix{};REQUIRE(prefix.add(base.tree));
  larch3::weighted_collect_options p{};p.parsimony_coefficient=0;p.novelty_coefficient=1;p.delta_ceiling=-1;
  for(unsigned s=0;s<2;++s){wb::prediction expected{};REQUIRE(wr::predict(base.tree,uint64_t{2}<<s,prefix,p,expected));
    CHECK(expected.baseline==4&&!expected.ua&&expected.pairs==(s?32u:20u)&&expected.valid==(s?24u:12u)&&expected.evaluated==(s?6u:2u)&&!expected.negative);}
  wt::pair pairs[wt::pair_capacity]{};size_t count{};REQUIRE(base.tree.enumerate(4,pairs,count));constexpr uint64_t ids[]{10,11,12,20,22,30},novel[]{2,3,3,3,2,3};uint64_t at{};
  for(uint64_t i=0;i<count;++i)if(pairs[i].valid&&pairs[i].score<4){REQUIRE(at<6);auto moved=base.tree;moved.apply(pairs[i].src,pairs[i].dst);CHECK(i==ids[at]&&prefix.novelty(moved)==novel[at]);++at;}CHECK(at==6);
  const auto expected=ac::prefix(0);uint64_t costs[16]{},worlds{},best=__UINT64_MAX__,minimum{};REQUIRE(ac::world_scores(expected,0,costs,worlds));
  for(uint64_t i=0;i<worlds;++i)if(costs[i]<best){best=costs[i];minimum=1;}else if(costs[i]==best)++minimum;
  CHECK(expected.nodes==14&&expected.count==19&&expected.mutations==15&&worlds==3&&best==4&&minimum==1);}
struct inventory{larch3::object_handle held[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
larch3::automatic_round_options policy(bool exhaustive){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;
  p.sampling_policy=minimum_sampling_policy::full_minimum_trees;p.selection.switch_after=__UINT64_MAX__;p.selection.selection_seed=1979;p.selection.radius=2;p.selection.pair_cap=64;
  p.radii.max_stages=2;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;auto& s=p.radii.scoring;
  s.parsimony_coefficient=0;s.novelty_coefficient=1;s.delta_ceiling=-1;s.max_moves=1;s.query_bytes=16*mib;s.scan_lanes=1;s.evaluation_lanes=4;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;
  p.explicit_scan_lanes=p.explicit_scoring=true;if(exhaustive)p.move_policy=larch3::automatic_move_policy::exhaustive_weighted;return p;}
void history(const merge_metrics& m,uint64_t baselines){CHECK(m.graphs_added==1+baselines&&m.add_calls==1+baselines&&m.add_successes==1+baselines&&!m.add_failures&&
  m.source_nodes==11+10*baselines&&m.source_edges==12+9*baselines&&m.duplicate_nodes==9*baselines-3&&m.duplicate_edges==9*baselines-7);}
void native(const larch3::resident_merger_auto_rounds_report& n,bool exhaustive,uint64_t first,uint64_t iterations){const auto last=first+iterations-1;const auto& d=n.last.last;const auto& c=d.common;const auto& side=d.evaluation_waves;
  const uint64_t second=exhaustive?6:3,jobs=2+second,waves=exhaustive?3:2;CHECK(n.operation.move_policy==(exhaustive?larch3::automatic_move_policy::exhaustive_weighted:larch3::automatic_move_policy::weighted_best)&&
    n.completed&&n.completed_iterations==iterations&&n.baseline_added==2*iterations&&!n.alternatives_added&&
    n.public_add_attempts==2*iterations&&n.refresh_completed==iterations&&n.completed_stages==2*iterations&&n.observed_pre_iteration_objective==(last?4u:5u)&&n.best_observed_objective==(last?4u:5u)&&
    !n.idle_iterations&&n.status.nodes==14&&n.status.edges==19&&n.initial.preparation.minimum_mutations==(last?4u:5u)&&n.initial.rows[0].id==12+2*last&&n.initial.rows[0].score==4&&
    n.last.source_generation[0]==1&&n.last.last_refresh.complete&&n.last.last_refresh.preparation.minimum_mutations==4&&n.last.last_refresh.rows[0].id==13+2*last&&
    n.last.stages[0].evaluated==2&&n.last.stages[1].evaluated==second&&!n.last.stages[0].selected&&!n.last.stages[1].selected&&d.evaluated[0]==second&&!d.negative[0]&&!d.selected_count[0]&&d.queries==second&&
    d.cost_last[0].complete&&d.cost_last[0].cost==3&&d.cost_last[0].query.novel_partitions==3&&side.generated==jobs&&side.queries==jobs&&side.evaluated==jobs&&
    side.attempted==waves&&side.verified==waves&&side.completed==waves&&side.initialized_lanes==jobs&&side.last_source_id==12+2*last&&side.last_stage==1&&side.last_generation==1&&
    side.last_count==(exhaustive?2u:3u)&&side.working.owners==4&&side.assigned.owners==4);
  if(exhaustive){CHECK(!d.shortlist_applied&&!d.shortlist_limit&&!d.eligible_candidates[0]&&!d.shortlisted_candidates[0]&&d.evaluation_last.rank==30&&d.evaluation_last.jobs[0].selected.candidate_index==30);
    constexpr uint64_t ids[]{22,30},costs[]{2,3};for(unsigned i=0;i<2;++i)CHECK(side.last[i].replay.selected.candidate_index==ids[i]&&side.last[i].term.cost==int64_t(costs[i]));}
  else{CHECK(d.shortlist_applied&&d.shortlist_limit==3&&d.eligible_candidates[0]==6&&d.shortlisted_candidates[0]==3&&d.evaluation_last.rank==2&&d.evaluation_last.jobs[0].selected.candidate_index==11);
    constexpr uint64_t ids[]{12,10,11},costs[]{3,2,3};for(unsigned i=0;i<3;++i)CHECK(side.last[i].replay.selected.candidate_index==ids[i]&&side.last[i].term.cost==int64_t(costs[i]));}
  for(uint64_t i=0;i<iterations;++i){const auto global=first+i;const auto& t=n.iterations[i];CHECK(t.iteration==global&&t.start==12+2*global&&t.completed&&t.observed_pre_iteration_objective==(global?4u:5u)&&
    t.initial_sampled_mutations[0]==(global?4u:5u)&&t.initial_score[0]==4&&t.baseline_added==2&&!t.alternatives_added&&t.refresh_completed==1);}
  CHECK(!n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes&&!n.last.refresh_source.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&
    !c.extracted[0].current_bytes&&!d.query[0].current_bytes&&!side.working.current_bytes&&!side.assigned.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes);history(n.merge,2*(first+iterations));}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* output,error& e,uint64_t commits=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"exhaustive weighted command error %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}CHECK(d.committed_commands==commits);return true;}
bool find(FILE* f,const char* tag,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);if(!p)return false;p+=strlen(needle);
  if(*p<'0'||*p>'9')return false;char* end{};const auto value=strtoull(p,&end,10);return value==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
bool absent(const char* line,const char* key){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);return !strstr(line,needle);}
void policy_fields(const char* line){CHECK(number(line,"move_policy",2)&&number(line,"explicit_scan_lanes",1)&&number(line,"scan_lanes",1)&&number(line,"evaluation_lanes",4)&&
  number(line,"explicit_scoring",1)&&number(line,"parsimony_coefficient",0)&&number(line,"novelty_coefficient",1)&&number(line,"query_limit_bytes",16*mib)&&
  absent(line,"last_shortlist_applied")&&absent(line,"last_all_profitable_pairs"));}
void wave_fields(const char* line,uint64_t start){CHECK(number(line,"last_candidate_wave_generated",8)&&number(line,"last_candidate_wave_queries",8)&&number(line,"last_candidate_wave_evaluated",8)&&
  number(line,"last_candidate_wave_completed",3)&&number(line,"last_candidate_wave_initialized_lanes",8)&&number(line,"last_candidate_wave_source_id",start)&&number(line,"last_candidate_wave_stage",1)&&
  number(line,"last_candidate_wave_generation",1)&&number(line,"last_candidate_wave_count",2)&&number(line,"last_candidate_wave_lane0_candidate_index",22)&&number(line,"last_candidate_wave_lane1_candidate_index",30)&&
  number(line,"last_candidate_wave_lane0_cost",2)&&number(line,"last_candidate_wave_lane1_cost",3)&&number(line,"last_candidate_wave_working_owners",4)&&number(line,"last_candidate_wave_output_owners",4)&&
  number(line,"last_candidate_wave_working_current_bytes",0)&&number(line,"last_candidate_wave_output_current_bytes",0));}
void progress(const char* line,uint64_t next){policy_fields(line);CHECK(number(line,"next_iteration",next)&&number(line,"total_iterations",2)&&number(line,"terminal",next==2)&&
  number(line,"failed",0)&&number(line,"best_objective",next==1?5:4)&&number(line,"idle_iterations",0)&&number(line,"public_add_attempts",2*next)&&absent(line,"last_candidate_wave_generated"));}
void inspect(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,uint64_t next,error& e){const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),reserved=w.reserved_bytes();
  larch3::resident_merger_optimize_status_report s{};REQUIRE(w.inspect_merger_automatic(h,s,e));const auto& r=s.state.operation.rounds;const auto& p=s.state.progress;
  CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&r.move_policy==larch3::automatic_move_policy::exhaustive_weighted&&r.explicit_scoring&&r.explicit_scan_lanes&&
    r.radii.scoring.parsimony_coefficient==0&&r.radii.scoring.novelty_coefficient==1&&r.radii.scoring.max_moves==1&&r.radii.scoring.scan_lanes==1&&r.radii.scoring.evaluation_lanes==4&&
    s.state.operation.total_iterations==2&&p.next_iteration==next&&p.terminal==(next==2)&&!p.failed&&p.best_observed_objective==(next==1?5u:4u)&&!p.idle_iterations&&p.public_add_attempts==2*next&&
    main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==reserved);}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,larch3::command_frontend* f,error& e){for(auto input:held.held)REQUIRE(w.drop_graph(input,e));
  static unsigned sequence{};char path[600]{},command[1800]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);larch3::object_handle owned{},restored{};
  if(f){snprintf(command,sizeof command,"merger_publish(owned,builder);merger_retire(builder);save(owned,\"%s\");load(restored,\"%s\");drop(owned);validate(restored);",path,path);
    REQUIRE(submit(*f,w,command,nullptr,e,6)&&w.lookup("restored",restored,e));}
  else{larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};memory_budget writer{8*mib};native_save_metrics encoded{};
    REQUIRE(w.publish_merger_prepared("owned",h,owned,published,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);history(published.common.merge,4);
    REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));CHECK(!writer.current()&&encoded.encoded_bytes==encoded.bytes_written);}
  const auto* g=w.graph_view(restored,e);REQUIRE(g);memory_budget scratch{16*mib};CHECK(ac::science(*g,ac::prefix(0))&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e)&&
    !scratch.current()&&w.object_count()==1&&!unlink(path));}
void ordinary_pair(const char* path,const char* directory){
  for(unsigned profile=0;profile<3;++profile){memory_budget main{64*mib},parse{16*mib};error e{};
    {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.held[0],e);REQUIRE(source);
      fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};
      if(profile<2){auto p=policy(profile==1);p.max_iterations=2;larch3::resident_merger_auto_rounds_report r{};REQUIRE(w.collect_merger_auto_rounds(h,12,1,p,r,e));native(r,profile==1,0,2);}
      else{FILE* output=tmpfile();REQUIRE(output&&submit(f,w,
        "const unit=1048576;merger_optimize(builder,1900+79,3*4,1,sampling(minimum_uniform,32*unit,32*unit),rounds(exhaustive_weighted,2,4,2,8*8,1,execution(2-1,2+2,4*unit,16*unit,scoring(0,1,(8+8)*unit))));",output,e));
        char line[16384]{};REQUIRE(find(output,"merger_optimize",line));policy_fields(line);wave_fields(line,14);CHECK(number(line,"completed_iterations",2)&&number(line,"baseline_added",4)&&number(line,"alternatives_added",0)&&
          number(line,"public_add_attempts",4)&&number(line,"refresh_completed",2)&&number(line,"observed_pre_iteration_objective",4)&&number(line,"best_observed_objective",4)&&
          number(line,"cumulative_graphs_added",5)&&number(line,"cumulative_source_nodes",51)&&number(line,"cumulative_source_edges",48));
        REQUIRE(find(output,"merger_optimize_stage",line));CHECK(number(line,"evaluated",6)&&number(line,"selected",0));fclose(output);}
      CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));source_free(w,h,held,directory,profile==2?&f:nullptr,e);
    }CHECK(!main.current()&&!parse.current());}}
void saved_pair(const char* path,const char* directory){const bool profiles[]{false,true};
  for(bool scripted:profiles){memory_budget main{64*mib},parse{16*mib};error e{};
    {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.held[0],e);REQUIRE(source);
      fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};larch3::automatic_run_options p{};p.total_iterations=2;p.rounds=policy(true);
      for(uint64_t i=0;i<2;++i){if(!scripted){larch3::resident_merger_auto_chunk_report r{};if(!i)REQUIRE(w.begin_merger_automatic(h,12,p,r,e));else REQUIRE(w.step_merger_automatic(h,1,r,e));native(r.work.rounds,true,i,1);
          CHECK(r.completed&&r.first_iteration==i&&r.run_completed==bool(i)&&r.chunk_limit_reached==!i&&r.after.next_iteration==i+1&&r.after.public_add_attempts==2*(i+1));}
        else{const char* command=i?"merger_optimize_step(builder,1);":
          "merger_optimize_begin(builder,1979,12,0,sampling(minimum_uniform,33554432,33554432),rounds(exhaustive_weighted,1+1,4,2,64,0,execution(1,4,4194304,16777216,scoring(0,1,16777216))));";
          FILE* output=tmpfile();REQUIRE(output&&submit(f,w,command,output,e));char line[16384]{};REQUIRE(find(output,i?"merger_optimize_step":"merger_optimize_begin",line));policy_fields(line);wave_fields(line,12+2*i);
          CHECK(number(line,"first_iteration",i)&&number(line,"run_completed",i)&&number(line,"baseline_added",2)&&number(line,"alternatives_added",0)&&number(line,"public_add_attempts",2));
          REQUIRE(find(output,"optimizer_progress",line));progress(line,i+1);REQUIRE(find(output,"optimizer_iteration",line));CHECK(number(line,"iteration",i)&&number(line,"start",12+2*i)&&number(line,"pre_objective",i?4:5));fclose(output);
          const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();output=tmpfile();REQUIRE(output&&submit(f,w,"merger_optimize_status(builder);",output,e,0));
          REQUIRE(find(output,"merger_optimize_status",line));policy_fields(line);REQUIRE(find(output,"optimizer_progress",line));progress(line,i+1);fclose(output);
          CHECK(main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);}
        inspect(w,h,main,i+1,e);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));}
      source_free(w,h,held,directory,scripted?&f:nullptr,e);
    }CHECK(!main.current()&&!parse.current());}}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-exhaustive-script-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!ac::ct::emit(g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  ordinary_pair(path,directory);saved_pair(path,directory);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("authored exhaustive weighted ordinary/saved flows restore eight versus five costs with exact refresh, ownership and source-free payloads");return failures?1:0;}
