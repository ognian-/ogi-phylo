#include "optimizer_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace oa=optimizer_all_test;namespace ac=all_collect_test;namespace fc=final_context_test;namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"authored ALL execution science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
// Literal global roles, not a production merge transcript. Both directions of
// each equal-color leaf pair remain physical inputs of the three-family union.
fc::model star(unsigned families=0){fc::model m{};m.nodes=10+2*families;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=8+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,0,root,0,-0.0f);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,2+i,clade++,float(i+2));}
    fc::add(m,graft,2+2*color,0,1);fc::add(m,graft,3+2*color,1,1);}return m;}
// Exterior C at site2 is uniquely optimal (UA+boundary2 versus three exterior
// changes). The selected eight-leaf SOURCE therefore has a genuine UA score1.
fc::model proper(unsigned families=0){fc::model m{};m.nodes=14+2*families;m.state[1][1]=1;fc::add(m,0,1,0,11);fc::add(m,1,2,0,17);
  for(unsigned i=0;i<3;++i){m.name[3+i]=uint8_t('i'+i);m.state[3+i][1]=1;fc::add(m,1,3+i,1+i,float(23+2*i));}
  for(unsigned i=0;i<8;++i){m.name[6+i]=uint8_t('a'+i);m.state[6+i][0]=uint8_t(i/2);fc::add(m,2,6+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=12+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,1,root,0,17);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,6+i,clade++,float(i+2));}
    fc::add(m,graft,6+2*color,0,1);fc::add(m,graft,7+2*color,1,1);}return m;}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(bool anchored=false){auto o=larch3_test::options(storage_backend::chain,4);o.aggregate_bytes=2048*mib;if(anchored)o.max_search_leaves=16;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,source,e)||!w.begin_merger("builder",source,h,r,e)||!w.drop_graph(source,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&saved.live==g.memory->current()&&!memcmp(&saved.metrics,&g.metrics,sizeof saved.metrics)&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof saved.genomes);}
larch3::automatic_round_options policy(unsigned lanes,unsigned stages){larch3::automatic_round_options p{};p.move_policy=larch3::automatic_move_policy::all_profitable;
  p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;p.sampling_policy=minimum_sampling_policy::full_minimum_trees;
  p.selection.switch_after=__UINT64_MAX__;p.selection.selection_seed=1979;p.selection.radius=2;p.selection.pair_cap=64;
  p.radii.max_stages=stages;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
  auto& s=p.radii.scoring;s.delta_ceiling=-1;s.max_moves=0;s.query_bytes=0;s.scan_lanes=1;s.evaluation_lanes=lanes;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;
  p.explicit_scan_lanes=true;return p;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* output,error& e,uint64_t count=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"ALL execution command failed %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}CHECK(d.committed_commands==count);return true;}
bool find(FILE* f,const char* tag,uint64_t ordinal,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' '&&!ordinal--)return true;}return false;}
const char* value(const char* line,const char* key){char wanted[128]{};snprintf(wanted,sizeof wanted," %s=",key);const auto* p=strstr(line,wanted);return p?p+strlen(wanted):nullptr;}
bool number(const char* line,const char* key,uint64_t expected){const auto* p=value(line,key);if(!p||*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);
  return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,larch3::command_frontend* f,const char* directory,const fc::model* model,const ac::projection* projection,error& e){
  for(auto source:held.h)REQUIRE(w.drop_graph(source,e));static unsigned sequence{};char path[600]{},command[2048]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);
  larch3::object_handle owned{},restored{};
  if(f){snprintf(command,sizeof command,"merger_publish(owned,builder);merger_retire(builder);save(owned,\"%s\");load(restored,\"%s\");drop(owned);validate(restored);",path,path);
    REQUIRE(submit(*f,w,command,nullptr,e,6)&&w.lookup("restored",restored,e));}
  else{larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};memory_budget writer{8*mib};native_save_metrics encoded{};
    REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e)&&!retired.released.current_bytes&&w.save_graph(owned,path,writer,e,encoded)&&
      w.load("restored",path,restored,e)&&w.drop_graph(owned,e));CHECK(!writer.current()&&encoded.encoded_bytes==encoded.bytes_written);}
  const auto* g=w.graph_view(restored,e);REQUIRE(g);memory_budget scratch{16*mib};CHECK(model?wr::science(*g,*model,scratch,e,'k'):projection&&ac::science(*g,*projection)&&
    validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));CHECK(!scratch.current()&&w.object_count()==1&&!unlink(path));}
void closed(const larch3::resident_merger_auto_rounds_report& r){const auto& d=r.last.last;const auto& c=d.common;CHECK(!r.initial_source.current_bytes&&!r.initial_trees[0].current_bytes&&
  !r.last.refresh_source.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&!c.extracted[0].current_bytes&&
  !d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes&&!d.evaluation_complete&&!d.queries&&!d.evaluated[0]&&!d.negative[0]&&!d.selected_count[0]&&
  !d.cost_last[0].attempted&&!d.query[0].allocations&&!d.query[0].current_bytes&&!d.parallel.lanes&&!d.parallel.working.owners&&!d.parallel.scoring.owners);}
void native_star(const larch3::resident_merger_auto_rounds_report& r){const auto& d=r.last.last;const auto& c=d.common;const auto& w=d.evaluation_waves;
  CHECK(r.completed&&r.operation.explicit_scan_lanes&&r.operation.radii.scoring.scan_lanes==1&&r.operation.radii.scoring.evaluation_lanes==4&&r.baseline_added==1&&r.alternatives_added==6&&
    r.public_add_attempts==7&&r.merge.graphs_added==8&&r.merge.source_nodes==86&&r.merge.source_edges==78&&r.status.nodes==16&&r.status.edges==39&&
    c.phase.jobs[0].search.profitable_pairs==6&&c.phase.jobs[0].search.ranked_moves==6&&c.replay_batches_attempted==2&&c.replay_batches_verified==2&&c.replay_batches_completed==2&&
    c.last.rank==5&&c.last.jobs[0].selected.candidate_index==55&&c.last.jobs[0].selected.src==9&&c.last.jobs[0].selected.dst==8&&c.last.jobs[0].assignment.added&&
    c.phase.jobs[0].working.trial_started==56&&c.phase.jobs[0].working.node_slots==66&&c.phase.jobs[0].working.edge_slots==177&&
    w.lanes==4&&w.attempted==2&&w.verified==2&&w.completed==2&&w.generated==6&&w.submitted==6&&w.succeeded==6&&!w.queries&&!w.evaluated&&w.last_count==2&&
    w.working.owners==4&&w.assigned.owners==4&&w.last[0].replay.selected.candidate_index==48&&w.last[1].replay.selected.candidate_index==55&&
    w.last[0].replay.assignment.added&&w.last[1].replay.assignment.added);closed(r);}
void inspect(larch3::workspace& w,larch3::merger_handle h,memory_budget& main,uint64_t total,uint64_t next,unsigned lanes,bool anchored,error& e){
  const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),reserved=w.reserved_bytes();larch3::resident_merger_optimize_status_report s{};
  REQUIRE(w.inspect_merger_automatic(h,s,e));const auto& p=s.state.operation;const auto& r=p.rounds;const auto& a=s.state.progress;
  CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&s.state.start==12&&s.state.count==1&&p.total_iterations==total&&r.explicit_scan_lanes&&
    r.move_policy==larch3::automatic_move_policy::all_profitable&&r.radii.scoring.scan_lanes==1&&r.radii.scoring.evaluation_lanes==lanes&&
    r.radii.scoring.evaluation_work_bytes==4*mib&&r.radii.scoring.evaluation_output_bytes==16*mib&&r.sampling_policy==minimum_sampling_policy::full_minimum_trees&&
    (!anchored||(r.selection.min_leaves==8&&r.selection.max_leaves==8))&&a.next_iteration==next&&a.terminal==(next==total)&&!a.failed&&a.objective_observed&&!a.pending_resume&&
    a.completed_iterations==next&&a.attempted_iterations==next&&!a.patience_triggered&&a.iteration_limit_reached==(next==total)&&s.current_revision==a.mutation_revision&&
    main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==reserved);}
bool unique(const char* line,const char* key){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);return p&&!strstr(p+strlen(needle),needle);}
void policy_fields(const char* line,unsigned lanes){CHECK(number(line,"explicit_scan_lanes",1)&&number(line,"scan_lanes",1)&&unique(line,"scan_lanes")&&
  number(line,"evaluation_lanes",lanes)&&number(line,"evaluation_work_limit_bytes",4*mib)&&number(line,"evaluation_output_limit_bytes",16*mib));}
void wave_fields(const char* line,const larch3::resident_parallel_evaluation_report& w){CHECK(number(line,"last_candidate_wave_lanes",w.lanes)&&
  number(line,"last_candidate_wave_reserved_bytes",w.lane_reserved_bytes)&&number(line,"last_candidate_wave_attempted",w.attempted)&&
  number(line,"last_candidate_wave_verified",w.verified)&&number(line,"last_candidate_wave_completed",w.completed)&&number(line,"last_candidate_wave_initialized_lanes",w.initialized_lanes)&&
  number(line,"last_candidate_wave_submitted",w.submitted)&&number(line,"last_candidate_wave_succeeded",w.succeeded)&&number(line,"last_candidate_wave_failed",w.failed)&&
  number(line,"last_candidate_wave_cancelled",w.cancelled)&&number(line,"last_candidate_wave_generated",w.generated)&&number(line,"last_candidate_wave_queries",0)&&
  number(line,"last_candidate_wave_evaluated",0)&&number(line,"last_candidate_wave_source_id",w.last_source_id)&&number(line,"last_candidate_wave_stage",w.last_stage)&&
  number(line,"last_candidate_wave_generation",w.last_generation)&&number(line,"last_candidate_wave_count",w.last_count)&&
  number(line,"last_candidate_wave_batch_started",w.last_batch.started)&&number(line,"last_candidate_wave_batch_workers_requested",w.last_batch.workers_requested)&&
  number(line,"last_candidate_wave_batch_workers_used",w.last_batch.workers_used)&&number(line,"last_candidate_wave_batch_submitted",w.last_batch.submitted)&&
  number(line,"last_candidate_wave_batch_succeeded",w.last_batch.succeeded)&&number(line,"last_candidate_wave_batch_failed",0)&&number(line,"last_candidate_wave_batch_cancelled",0)&&
  number(line,"last_candidate_wave_working_owners",w.working.owners)&&number(line,"last_candidate_wave_output_owners",w.assigned.owners)&&
  number(line,"last_candidate_wave_working_limit_bytes",w.working.limit_bytes)&&number(line,"last_candidate_wave_output_limit_bytes",w.assigned.limit_bytes)&&
  number(line,"last_candidate_wave_working_current_bytes",0)&&number(line,"last_candidate_wave_output_current_bytes",0));
  for(uint64_t i=0;i<w.last_count;++i){const auto& r=w.last[i].replay;char key[128]{};const auto field=[&](const char* suffix,uint64_t n){snprintf(key,sizeof key,"last_candidate_wave_lane%llu_%s",static_cast<unsigned long long>(i),suffix);return number(line,key,n);};
    CHECK(field("initialized",1)&&field("eligible",1)&&field("candidate_index",r.selected.candidate_index)&&field("src",r.selected.src)&&field("dst",r.selected.dst)&&field("lca",r.selected.lca)&&
      field("score",r.selected.score)&&field("ua_score",r.selected.ua_score)&&field("begun",1)&&field("rolled_back",1)&&field("status",uint64_t(sampling_job_status::succeeded))&&
      field("attempted",1)&&field("verified",1)&&field("assigned_score",r.assignment.score)&&field("assigned_ua_score",r.assignment.ua_score)&&field("add_attempted",1)&&field("added",1)&&
      field("problem",0)&&field("assignment_problem",0)&&field("term_attempted",0)&&field("term_complete",0)&&field("term_negative",0)&&field("novel_partitions",0)&&field("parsimony_delta",0)&&field("cost",0));}
  if(w.last_count<4){char key[128]{};snprintf(key,sizeof key,"last_candidate_wave_lane%llu_initialized",static_cast<unsigned long long>(w.last_count));CHECK(!value(line,key));}}
void star_pair(const char* path,const char* directory){memory_budget typed{64*mib},script{64*mib},parse{16*mib};error e{};larch3::resident_merger_auto_rounds_report native{};const auto expected=star(3);
  {larch3::workspace w{typed,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=typed.current(),reserved=w.reserved_bytes();const auto p=policy(4,1);REQUIRE(w.collect_merger_auto_rounds(h,12,1,p,native,e));native_star(native);
    CHECK(typed.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));source_free(w,h,held,nullptr,directory,&expected,nullptr,e);
  }CHECK(!typed.current());
  {larch3::workspace w{script,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=script.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};FILE* output=tmpfile();REQUIRE(output);
    REQUIRE(submit(f,w,"const unit=1048576;merger_optimize(builder,1900+79,3*4,1,sampling(minimum_uniform,32*unit,32*unit),rounds(all_profitable,1,4,1,8*8,1-1,execution(2-1,2+2,4*unit,16*unit)));",output,e));
    char line[16384]{};REQUIRE(find(output,"merger_optimize",0,line));policy_fields(line,4);wave_fields(line,native.last.last.evaluation_waves);
    CHECK(number(line,"baseline_added",1)&&number(line,"alternatives_added",6)&&number(line,"public_add_attempts",7)&&number(line,"cumulative_graphs_added",8)&&
      number(line,"cumulative_source_nodes",86)&&number(line,"cumulative_source_edges",78)&&number(line,"last_all_profitable_pairs",6)&&number(line,"last_all_selected_records",6)&&
      number(line,"last_all_replay_batches_attempted",2)&&number(line,"last_all_replay_batches_verified",2)&&number(line,"last_all_replay_batches_completed",2)&&number(line,"last_all_replay_ordinal",5));
    REQUIRE(find(output,"merger_optimize_stage",0,line));CHECK(number(line,"evaluated",0)&&number(line,"negative",0)&&number(line,"selected",0)&&number(line,"evaluation_batches",0)&&number(line,"import_batches",2));fclose(output);
    CHECK(script.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));source_free(w,h,held,&f,directory,&expected,nullptr,e);
  }CHECK(!script.current()&&!parse.current());}
void native_saved(const larch3::resident_merger_auto_chunk_report& r,uint64_t iteration){const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& c=d.common;const auto& w=d.evaluation_waves;
  CHECK(r.admitted&&r.completed&&r.first_iteration==iteration&&r.run_completed==bool(iteration)&&r.chunk_limit_reached==!iteration&&n.completed_iterations==1&&
    n.iterations[0].start==12+3*iteration&&n.iterations[0].observed_pre_iteration_objective==(iteration?2u:5u)&&n.baseline_added==3&&n.alternatives_added==(iteration?0u:4u)&&
    n.public_add_attempts==(iteration?3u:7u)&&n.refresh_completed==(iteration?0u:2u)&&n.status.nodes==19&&n.status.edges==31&&
    n.operation.explicit_scan_lanes&&n.operation.radii.scoring.scan_lanes==1&&c.phase.jobs[0].working.trial_started==(iteration?60u:24u)&&
    c.phase.jobs[0].working.node_slots==(iteration?70u:34u)&&c.phase.jobs[0].working.edge_slots==(iteration?249u:105u)&&!c.phase.jobs[0].working.trial_committed&&
    !c.replay_batches_attempted&&!c.last.eligible&&w.lanes==4&&!w.queries&&!w.evaluated&&w.generated==(iteration?0u:4u)&&w.attempted==(iteration?0u:2u)&&w.completed==(iteration?0u:2u)&&
    w.last_count==(iteration?0u:2u)&&w.working.owners==(iteration?0u:4u)&&w.assigned.owners==(iteration?0u:4u)&&
    n.merge.graphs_added==(iteration?11u:8u)&&n.merge.source_nodes==(iteration?111u:81u)&&n.merge.source_edges==(iteration?102u:75u));
  if(!iteration)CHECK(n.last.last_refresh.generation==2&&n.last.last_refresh.rows[0].id==14&&n.last.last_refresh.preparation.minimum_mutations==2&&w.last_source_id==12&&w.last_stage==1&&w.last_generation==1);
  closed(n);}
void progress_fields(const char* line,uint64_t next,uint64_t total,uint64_t best,uint64_t adds,unsigned lanes){policy_fields(line,lanes);CHECK(number(line,"next_iteration",next)&&
  number(line,"total_iterations",total)&&number(line,"terminal",next==total)&&number(line,"failed",0)&&number(line,"best_objective",best)&&number(line,"idle_iterations",0)&&
  number(line,"public_add_attempts",adds)&&number(line,"move_policy",1)&&number(line,"max_moves",0)&&!value(line,"last_candidate_wave_lanes"));}
void saved_pair(const char* path,const char* directory){memory_budget typed{64*mib},script{64*mib},parse{16*mib};error e{};larch3::resident_merger_auto_chunk_report native[2]{};const auto expected=oa::refresh_expected();
  {larch3::workspace w{typed,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=typed.current(),reserved=w.reserved_bytes();larch3::automatic_run_options p{};p.total_iterations=2;p.rounds=policy(4,3);
    for(uint64_t i=0;i<2;++i){if(!i)REQUIRE(w.begin_merger_automatic(h,12,p,native[i],e));else REQUIRE(w.step_merger_automatic(h,1,native[i],e));native_saved(native[i],i);inspect(w,h,typed,2,i+1,4,false,e);}
    CHECK(typed.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));source_free(w,h,held,nullptr,directory,nullptr,&expected,e);
  }CHECK(!typed.current());
  {larch3::workspace w{script,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=script.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};
    for(uint64_t i=0;i<2;++i){FILE* output=tmpfile();REQUIRE(output);const char* command=i?"merger_optimize_step(builder,1);":
        "const unit=1048576;merger_optimize_begin(builder,1979,12,0,sampling(minimum_uniform,32*unit,32*unit),rounds(all_profitable,1+1,4,3,8*8,0,execution(3-2,2+2,4*unit,16*unit)));";
      REQUIRE(submit(f,w,command,output,e));char line[16384]{};REQUIRE(find(output,i?"merger_optimize_step":"merger_optimize_begin",0,line));policy_fields(line,4);wave_fields(line,native[i].work.rounds.last.last.evaluation_waves);
      CHECK(number(line,"first_iteration",i)&&number(line,"chunk_max_iterations",1)&&number(line,"run_completed",i)&&number(line,"baseline_added",3)&&number(line,"alternatives_added",i?0:4)&&
        number(line,"public_add_attempts",i?3:7)&&number(line,"last_all_profitable_pairs",0)&&number(line,"last_all_replay_batches_attempted",0)&&!value(line,"last_all_replay_ordinal"));
      REQUIRE(find(output,"optimizer_progress",0,line));progress_fields(line,i+1,2,i?2:5,i?10:7,4);
      REQUIRE(find(output,"optimizer_iteration",0,line));CHECK(number(line,"iteration",i)&&number(line,"start",12+3*i)&&number(line,"pre_objective",i?2:5));fclose(output);
      inspect(w,h,script,2,i+1,4,false,e);const auto allocations=script.allocation_count(),copies=script.tracked_copy_bytes();output=tmpfile();REQUIRE(output&&submit(f,w,"merger_optimize_status(builder);",output,e,0));
      REQUIRE(find(output,"merger_optimize_status",0,line));policy_fields(line,4);CHECK(number(line,"count",1)&&number(line,"start",12)&&!value(line,"last_candidate_wave_lanes"));
      REQUIRE(find(output,"optimizer_progress",0,line));progress_fields(line,i+1,2,i?2:5,i?10:7,4);fclose(output);
      CHECK(script.allocation_count()==allocations&&script.tracked_copy_bytes()==copies&&script.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));}
    source_free(w,h,held,&f,directory,nullptr,&expected,e);
  }CHECK(!script.current()&&!parse.current());}
void proper_pair(const char* path,const char* directory){memory_budget typed{64*mib},script{64*mib},parse{16*mib};error e{};larch3::resident_merger_auto_chunk_report native{};const auto expected=proper(3);
  {larch3::workspace w{typed,options(true)};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=typed.current(),reserved=w.reserved_bytes();larch3::automatic_run_options p{};p.total_iterations=1;p.rounds=policy(2,2);
    p.rounds.selection.switch_after=0;p.rounds.selection.min_leaves=p.rounds.selection.max_leaves=8;REQUIRE(w.begin_merger_automatic(h,12,p,native,e));const auto& n=native.work.rounds;const auto& d=n.last.last;const auto& c=d.common;
    CHECK(native.completed&&native.run_completed&&n.observed_pre_iteration_objective==8&&n.initial.rows[0].score==8&&n.initial.rows[0].ua_score==1&&c.rows[0].proper&&c.rows[0].boundary_entries==1&&
      c.rows[0].selection.selected_leaves==8&&c.baseline_score[0].score==7&&c.baseline_score[0].ua_score==1&&n.baseline_added==1&&n.alternatives_added==6&&n.public_add_attempts==7&&
      c.replay_batches_completed==3&&c.last.rank==5&&c.last.jobs[0].assignment.score==6&&c.last.jobs[0].assignment.ua_score==1&&
      d.evaluation_waves.attempted==3&&d.evaluation_waves.generated==6&&d.evaluation_waves.last_count==2&&d.evaluation_waves.working.owners==2&&
      c.phase.jobs[0].working.trial_started==56&&!n.refresh_completed&&n.merge.fragment_calls==7&&n.merge.fragment_context_attachments==7&&n.status.nodes==20&&n.status.edges==43);
    closed(n);inspect(w,h,typed,1,1,2,true,e);CHECK(typed.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));
    source_free(w,h,held,nullptr,directory,&expected,nullptr,e);
  }CHECK(!typed.current());
  {larch3::workspace w{script,options(true)};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=script.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};FILE* output=tmpfile();REQUIRE(output);
    REQUIRE(submit(f,w,"const unit=1048576;merger_optimize_begin(builder,1979,12,8,sampling(minimum_uniform,32*unit,32*unit),rounds(all_profitable,1,4,2,64,8,execution(1,2,4*unit,16*unit)));",output,e));
    char line[16384]{};REQUIRE(find(output,"merger_optimize_begin",0,line));policy_fields(line,2);wave_fields(line,native.work.rounds.last.last.evaluation_waves);
    CHECK(number(line,"last_proper",1)&&number(line,"last_whole",0)&&number(line,"last_selected_leaves",8)&&number(line,"baseline_added",1)&&number(line,"alternatives_added",6)&&
      number(line,"public_add_attempts",7)&&number(line,"last_all_profitable_pairs",6)&&number(line,"last_all_replay_batches_completed",3)&&number(line,"last_all_replay_ordinal",5));
    REQUIRE(find(output,"optimizer_progress",0,line));progress_fields(line,1,1,8,7,2);fclose(output);inspect(w,h,script,1,1,2,true,e);
    CHECK(script.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));source_free(w,h,held,&f,directory,&expected,nullptr,e);
  }CHECK(!script.current()&&!parse.current());}
} // namespace
int main(){oa::trajectory literal{};CHECK(oa::ladder(true,3,literal)&&oa::same(literal.output,oa::refresh_expected())&&literal.output.nodes==19&&literal.output.count==31&&literal.output.mutations==20);
  char directory[]="/tmp/ogi-all-execution-script-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i==1?ac::ct::emit(g,{.memory=&memory},e):fc::emit(i==0?star():proper(),g,{.memory=&memory},e);if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  star_pair(paths[0],directory);saved_pair(paths[1],directory);proper_pair(paths[2],directory);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("authored execution preserves explicit serial scan, ALL wave facts and whole/proper/saved source-free literal payloads");return failures?1:0;}
