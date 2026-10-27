#include "weighted_radii_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wt=radius_walk_test;namespace cp=checkpoint_test;namespace fc=final_context_test;namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"resident parallel walk science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model seed(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
// Literal genotype plus descendant-partition identities. Every list pairs its
// exact weight with the canonical lexical child partition, including the three
// distinct G-genotype partitions of {e,f,h} below the shared A-genotype fork.
fc::model literal(){auto m=seed();m.nodes=24;constexpr unsigned guanine[]{10,15,18,21,22,23};for(auto n:guanine)m.state[n][0]=2;m.state[13][0]=1;
  const auto root=[&](uint64_t id,const uint64_t* children,const float* weights,unsigned n){fc::add(m,0,id,0,-0.0f);for(unsigned i=0;i<n;++i)fc::add(m,id,children[i],i,weights[i]);};
  constexpr uint64_t end[]{11,3,4,5,7,8},cc[]{11,3,13,7,8},gg[]{16,3,4,5,15,8},nested[]{19,3,4,5,8};
  constexpr float ew[]{1,3,4,5,7,8},cw[]{1,3,1,7,8},gw[]{1,3,4,5,1,8},nw[]{1,3,4,5,8};
  root(12,end,ew,6);fc::add(m,11,2,0,1);fc::add(m,11,10,1,1);fc::add(m,10,6,0,1);fc::add(m,10,9,1,1);
  root(14,cc,cw,5);fc::add(m,13,4,0,1);fc::add(m,13,5,1,1);root(17,gg,gw,6);fc::add(m,16,2,0,1);fc::add(m,16,9,1,1);fc::add(m,15,6,0,1);fc::add(m,15,7,1,1);
  root(20,nested,nw,5);fc::add(m,19,2,0,1);fc::add(m,19,18,1,1);fc::add(m,18,15,0,1);fc::add(m,18,9,1,1);
  fc::add(m,19,22,1,1);fc::add(m,22,6,0,1);fc::add(m,22,21,1,1);fc::add(m,21,7,0,1);fc::add(m,21,9,1,1);
  fc::add(m,19,23,1,1);fc::add(m,23,10,0,1);fc::add(m,23,7,1,1);return m;}
wt::model initial(){const auto source=seed();wt::model m{};m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;for(unsigned p=0;p<3;++p)m.nodes[n].bases[p]=source.state[n][p];}
  for(uint64_t e=0;e<9;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return m;}
constexpr uint64_t ids[]{18,27,40,49,50,48},src[]{4,5,6,7,7,7},dst[]{5,4,7,6,9,133};
struct truth{wt::model endpoint{};wt::transcript walk{};radius_spr_rank ranks[12]{};uint64_t count{},valid[4]{},growth[4]{},walk_valid[4]{},walk_growth[4]{},begin[4]{0,20,40,59},end[4]{20,40,59,78};
  bool initialize(bool keep_history=true){endpoint=initial();if(!wt::predict(endpoint,1979,16,2,128,2,walk,keep_history)||walk.accepted!=2)return false;
    auto prefix=initial();uint64_t rng=wt::keyed(1979,16);wt::step first{};if(!wt::scan(prefix,2,128,rng,first,keep_history))return false;
    for(uint64_t i=0;i<walk.steps[1].count;++i){const auto& pair=walk.steps[1].pairs[i];if(!pair.valid)continue;++walk_valid[i/17];walk_growth[i/17]+=prefix.nodes[prefix.nodes[pair.src].parent].degree==2?4:3;}
    wt::pair pairs[wt::pair_capacity]{},bounded[wt::pair_capacity]{};size_t size{},other{};if(!endpoint.enumerate(6,pairs,size)||size!=78||!endpoint.enumerate(4,bounded,other)||other!=size)return false;
    for(uint64_t i=0;i<size;++i){const auto& p=pairs[i];const auto& b=bounded[i];if(p.src!=b.src||p.dst!=b.dst||p.lca!=b.lca||p.valid!=b.valid||(p.valid&&(p.score!=b.score||p.ua!=b.ua)))return false;
      if(!p.valid)continue;unsigned lane{};while(i>=end[lane])++lane;++valid[lane];growth[lane]+=endpoint.nodes[endpoint.nodes[p.src].parent].degree==2?4:3;if(p.score>=6)continue;if(count==12)return false;
      radius_spr_rank r{.candidate_index=i,.src=p.src,.dst=p.dst,.lca=p.lca,.score=p.score,.ua_score=p.ua};uint64_t at=count++;
      while(at){const auto& a=ranks[at-1];if(a.score<r.score||(a.score==r.score&&(a.src<r.src||(a.src==r.src&&a.dst<r.dst))))break;ranks[at]=a;--at;}ranks[at]=r;}
    const uint64_t invalid[]{0,35,60,72},bad_dst[]{walk.steps[1].move.new_parent,9,6,2};for(unsigned n=0;n<4;++n)if(pairs[invalid[n]].valid||pairs[invalid[n]].dst!=bad_dst[n])return false;return true;}};
uint64_t minimum(const fc::model& m,uint64_t node){uint64_t total{};bool seen[fc::node_cap]{};
  for(uint64_t e=0;e<m.edges;++e)if(m.arcs[e].parent==node&&!seen[m.arcs[e].clade]){const auto clade=m.arcs[e].clade;seen[clade]=true;uint64_t best=__UINT64_MAX__;
    for(uint64_t k=0;k<m.edges;++k)if(m.arcs[k].parent==node&&m.arcs[k].clade==clade){const auto child=m.arcs[k].child;auto cost=minimum(m,child);
      for(unsigned p=0;p<3;++p)cost+=m.state[node][p]!=m.state[child][p];if(cost<best)best=cost;}total+=best;}return total;}
void literals(){truth t{};REQUIRE(t.initialize());const auto& a=t.walk.steps[0];const auto& b=t.walk.steps[1];CHECK(a.count==56&&a.scored==56&&a.chosen==28&&a.pairs[28].src==6&&a.pairs[28].dst==2&&a.move.new_parent==66&&
    b.count==68&&b.scored==66&&b.invalid==2&&b.eligible==66&&b.ordinal==59&&b.chosen==61&&b.pairs[61].src==9&&b.pairs[61].dst==6&&b.move.new_parent==133&&b.pairs[59].dst==66&&t.walk.pairs==124&&t.walk.scored==122&&t.walk.queries==124&&
    t.walk.initial_rng==8210429923199636609ULL&&t.walk.final_rng==12565115488136481963ULL&&t.walk.draws==2&&t.walk.score==6&&!t.walk.ua&&t.endpoint.count==12&&t.endpoint.slots==134&&t.endpoint.edge_slots==393&&t.count==12);
  for(unsigned k=0;k<6;++k){const auto& r=t.ranks[k];CHECK(r.candidate_index==ids[k]&&r.src==src[k]&&r.dst==dst[k]&&r.lca==1&&r.score==5&&!r.ua_score);auto changed=t.endpoint;changed.apply(r.src,r.dst);CHECK(changed.count==(k==2?12u:13u));}
  int32_t assigned[wt::capacity][3]{};uint64_t score{},ua{};REQUIRE(t.endpoint.score(score,ua,assigned));CHECK(t.endpoint.nodes[133].bases[0]==0&&assigned[133][0]==2&&score==6&&!ua);
  const auto m=literal();uint64_t mutations{};for(uint64_t e=0;e<m.edges;++e)for(unsigned p=0;p<3;++p)mutations+=m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p];CHECK(m.nodes==24&&m.edges==57&&mutations==28&&minimum(m,0)==5);}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,r,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
larch3::automatic_run_options policy(unsigned lanes){larch3::automatic_run_options p{};p.total_iterations=3;auto& r=p.rounds;r.sample_seed=1979;r.max_iterations=r.patience=1;r.source_bytes=r.initial_tree_bytes=32*mib;
  r.sampling_policy=minimum_sampling_policy::full_minimum_trees;r.selection.switch_after=__UINT64_MAX__;r.selection.selection_seed=1979;r.selection.radius=2;r.selection.pair_cap=128;r.radii.max_stages=1;
  r.radii.refresh_whole=true;r.radii.refresh_seed=1979;r.radii.refresh_source_bytes=32*mib;r.explicit_scan_lanes=r.explicit_scoring=true;auto& s=r.radii.scoring;s.parsimony_coefficient=0;s.novelty_coefficient=1;s.delta_ceiling=-1;s.query_bytes=16*mib;s.scan_lanes=1;
  auto& d=p.drift;d.enabled=true;d.sample_seed=1979;d.objective_source_bytes=32*mib;d.walk={2,128,2,1979,0,0};d.fanout={2,128,6};d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;d.materialization={lanes,lanes>1?4*mib:0,lanes>1?16*mib:0};return p;}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* at=strstr(line,needle);if(!at)return false;at+=strlen(needle);if(*at<'0'||*at>'9')return false;
  char* end{};const auto value=strtoull(at,&end,10);return value==expected&&end>at&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[65536]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits=1){larch3::dispatch_result r{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,out,r,e)){fprintf(stderr,"drift fanout command %u/%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message);return false;}CHECK(r.committed_commands==commits);return true;}
void history(const merge_metrics& m){CHECK(m.graphs_added==11&&m.add_calls==11&&m.add_successes==11&&!m.add_failures&&m.source_nodes==129&&m.source_edges==118&&m.duplicate_nodes==95&&m.duplicate_edges==61&&!m.fragment_calls);}
void normal(const larch3::resident_merger_auto_chunk_report& r,unsigned iteration){const auto& n=r.work.rounds;const auto& d=n.last.last;CHECK(r.admitted&&r.completed&&r.first_iteration==iteration&&r.count==1&&n.completed_iterations==1&&
    n.initial.rows[0].id==12+iteration&&n.initial.rows[0].score==6&&!n.initial.rows[0].ua_score&&n.observed_pre_iteration_objective==6&&n.baseline_added==1&&!n.alternatives_added&&n.public_add_attempts==1&&
    d.shortlist_applied&&d.shortlist_limit==3&&d.eligible_candidates[0]==6&&d.shortlisted_candidates[0]==3&&d.evaluated[0]==3&&!d.negative[0]&&!d.selected_count[0]&&d.queries==3&&
    !n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes&&!d.common.controller.current_bytes&&!d.common.working[0].current_bytes&&!d.common.assigned[0].current_bytes&&!d.query[0].current_bytes);}
void walk_parallel(const larch3::resident_merger_auto_drift_report& work,const truth& t,unsigned lanes){const auto& p=work.walk_parallel;
  if(lanes==1){CHECK(!p.attempted&&!p.completed&&!p.execution.scan_calls&&!p.execution.submitted);return;}const auto& x=p.execution;const auto& n=p.last_scan;const auto& s=n.scan;
  CHECK(p.attempted&&p.completed&&p.source_id==16&&x.scan_calls==2&&x.refresh_attempted==1&&x.refresh_completed==1&&x.refresh_remap_bytes==88&&x.refresh_allocations&&x.refresh_copy_bytes&&
    x.workers_requested==4&&x.workers_used==4&&x.submitted==8&&x.succeeded==8&&!x.failed&&!x.cancelled&&x.aggregate_reserved_bytes&&x.scan_ns<=x.total_ns&&x.refresh_ns<=x.total_ns);
  CHECK(n.journal_complete&&n.initialized_lanes==4&&n.active_lanes==4&&s.complete&&s.baseline_scored&&s.baseline_score==6&&!s.baseline_ua_score&&s.pairs==68&&s.scored_pairs==66&&s.invalid_pairs==2&&
    s.profitable_pairs==6&&s.ties==60&&!s.worse&&s.query_count==67&&s.initial_nodes==11&&s.initial_edges==10&&s.initial_node_slots==t.walk.steps[1].initial_nodes&&s.initial_edge_slots==t.walk.steps[1].initial_edges&&!s.node_slots&&!s.edge_slots);
  for(unsigned i=0;i<4;++i){const auto& l=p.lanes[i];CHECK(l.initialized&&l.status==sampling_job_status::succeeded&&l.begin==17*i&&l.end==17*(i+1)&&l.scan.pairs==17&&l.scan.scored_pairs==t.walk_valid[i]&&
    l.scan.invalid_pairs==17-t.walk_valid[i]&&l.scan.initial_node_slots==11&&l.scan.initial_edge_slots==10&&l.scan.node_slots==11+t.walk_valid[i]&&l.scan.edge_slots==10+t.walk_growth[i]);}}
void scan_and_waves(const larch3::resident_merger_auto_drift_report& work,const truth& t){const auto& p=work.fanout_parallel_scan;const auto& n=p.native;const auto& s=n.scan;
  CHECK(p.attempted&&p.source_id==16&&n.journal_complete&&n.initialized_lanes==4&&n.active_lanes==4&&s.complete&&s.baseline_score==6&&!s.baseline_ua_score&&s.pairs==78&&s.invalid_pairs==4&&s.scored_pairs==74&&
    s.profitable_pairs==12&&s.ties==62&&!s.worse&&s.query_count==75&&s.ranked_moves==6&&s.initial_nodes==12&&s.initial_edges==11&&s.initial_node_slots==t.endpoint.slots&&s.initial_edge_slots==t.endpoint.edge_slots&&!s.node_slots&&!s.edge_slots&&p.batch.submitted==4&&p.batch.succeeded==4&&p.batch.workers_used==4);
  for(unsigned i=0;i<4;++i){const auto& l=p.lanes[i];CHECK(l.initialized&&l.begin==t.begin[i]&&l.end==t.end[i]&&l.status==sampling_job_status::succeeded&&l.scan.pairs==t.end[i]-t.begin[i]&&l.scan.scored_pairs==t.valid[i]&&
      l.scan.invalid_pairs==t.end[i]-t.begin[i]-t.valid[i]&&l.scan.initial_node_slots==12&&l.scan.initial_edge_slots==11&&l.scan.node_slots==12+t.valid[i]&&l.scan.edge_slots==11+t.growth[i]);}
  const auto& w=work.fanout_materialization_waves;CHECK(w.lanes==4&&w.lane_reserved_bytes==80*mib&&w.attempted==2&&w.verified==2&&w.completed==2&&w.initialized_lanes==6&&w.submitted==6&&w.succeeded==6&&w.generated==6&&!w.queries&&!w.evaluated&&
    w.preparation_attempted==2&&w.preparation_completed==2&&w.preparation_submitted==6&&w.preparation_succeeded==6&&!w.preparation_failed&&w.last_count==2&&w.last_source_id==16&&w.last_batch.submitted==2&&w.last_batch.workers_used==2&&
    w.working.owners==4&&w.assigned.owners==4&&w.working.limit_bytes==16*mib&&w.assigned.limit_bytes==64*mib&&!w.working.current_bytes&&!w.assigned.current_bytes);
  for(unsigned i=0;i<2;++i){const auto& l=w.last[i];const auto& r=t.ranks[4+i];const auto& a=l.replay.assignment;CHECK(l.initialized&&l.rank==4+i&&l.source_id==16&&l.selected_count==6&&l.native_pairs==78&&
      l.replay.selected.candidate_index==r.candidate_index&&l.replay.selected.src==r.src&&l.replay.selected.dst==r.dst&&a.verified&&a.add_attempted&&a.added&&a.score==5&&!a.ua_score&&l.replay.rolled_back&&l.preparation.prepared&&l.prepared_add.added);}}
void report(const larch3::resident_merger_auto_chunk_report& r,const truth& t,unsigned lanes){normal(r,1);const auto& work=r.work;const auto& d=work.attempts[0][0];const auto& row=work.last[0];
  CHECK(work.attempted_drifts==1&&work.completed_drifts==1&&work.escapes==1&&work.public_add_attempts==9&&d.start==16&&d.entry_objective==6&&d.post_objective==5&&d.escaped&&!d.resumed&&d.baseline_added==1&&d.endpoint_added==1&&d.alternatives_added==6&&
    row.id==16&&row.status==sampling_job_status::succeeded&&row.initial_score==6&&row.score==6&&!row.ua_score&&row.accepted_steps==2&&row.neutral_commits==2&&row.fanout_ranked==6&&row.fanout_added==6&&row.last.chosen_index==61&&
    row.initial_rng_state==t.walk.initial_rng&&row.final_rng_state==t.walk.final_rng&&row.rng_draws==2&&row.fanout_depth_known&&row.fanout_endpoint_depth==3&&row.fanout_effective_radius==6&&
    !work.objective.source.current_bytes&&!work.objective.controller.current_bytes);const auto& last=row.last;CHECK(last.src==9&&last.dst==6&&last.lca==1&&last.move.new_parent==t.walk.steps[1].move.new_parent&&last.scan.pairs==68&&last.scan.scored_pairs==66&&last.scan.node_slots==t.walk.steps[1].scan_nodes&&last.scan.edge_slots==t.walk.steps[1].scan_edges);
  CHECK(!last.history_complete&&!last.history_attempted&&!last.history_completed&&last.main_history==(lanes>1?radius_spr_walk_main_history::commits_only:radius_spr_walk_main_history::all_trials));walk_parallel(work,t,lanes);if(lanes>1)scan_and_waves(work,t);else CHECK(!work.fanout_parallel_scan.attempted&&!work.fanout_materialization_waves.attempted);history(work.rounds.merge);}
void state(const larch3::resident_merger_optimize_status_report& r,unsigned iteration,unsigned lanes){const auto& p=r.state.operation;const auto& d=p.drift;const auto& a=r.state.progress;
  CHECK(r.initialized&&!r.stale&&r.ready&&r.usable&&r.state.start==12&&r.state.count==1&&p.total_iterations==3&&p.rounds.radii.scoring.max_moves==1&&p.rounds.radii.scoring.novelty_coefficient==1&&
    d.enabled&&!d.every_step&&d.sample_seed==1979&&d.walk.move_seed==1979&&d.walk.max_steps==2&&d.max_attempts==1&&d.fanout.max_moves==6&&d.fanout_radius==larch3::fanout_radius_policy::endpoint_depth&&
    d.materialization.lanes==lanes&&d.materialization.work_bytes==(lanes>1?4*mib:0)&&d.materialization.output_bytes==(lanes>1?16*mib:0)&&a.next_iteration==iteration+1&&!a.terminal&&!a.failed&&a.pending_resume==bool(iteration)&&
    a.public_add_attempts==(iteration?10u:1u)&&a.best_observed_objective==6&&!a.idle_iterations);}
void response(FILE* out,unsigned iteration,unsigned lanes){char line[65536]{};REQUIRE(find(out,iteration?"merger_optimize_step":"merger_optimize_drift_begin",line));CHECK(number(line,"first_iteration",iteration)&&number(line,"completed",1));
  REQUIRE(find(out,"optimizer_drift_policy",line));CHECK(number(line,"fanout_max_moves",6)&&number(line,"fanout_radius_policy",1));if(lanes>1)CHECK(number(line,"fanout_materialization_lanes",lanes)&&number(line,"fanout_materialization_work_bytes",4*mib)&&number(line,"fanout_materialization_output_bytes",16*mib));else CHECK(!strstr(line,"fanout_materialization_"));
  if(!iteration)return;REQUIRE(find(out,"optimizer_drift_summary",line));CHECK(number(line,"attempted_drifts",1)&&number(line,"escapes",1)&&number(line,"pending_resume",1)&&number(line,"drift_public_add_attempts",8)&&number(line,"public_add_attempts",9)&&
    number(line,"drift_baseline_added",1)&&number(line,"drift_endpoint_added",1)&&number(line,"drift_alternatives_added",6));if(lanes==1){CHECK(!strstr(line,"fanout_parallel_scan_")&&!strstr(line,"fanout_materialization_")&&!strstr(line,"walk_parallel_"));return;}
  CHECK(number(line,"walk_parallel_attempted",1)&&number(line,"walk_parallel_completed",1)&&number(line,"walk_parallel_source_id",16)&&number(line,"walk_parallel_lanes",4)&&
    number(line,"walk_parallel_scan_calls",2)&&number(line,"walk_parallel_refresh_attempted",1)&&number(line,"walk_parallel_refresh_completed",1)&&number(line,"walk_parallel_refresh_remap_bytes",88)&&
    number(line,"walk_parallel_workers_requested",4)&&number(line,"walk_parallel_workers_used",4)&&number(line,"walk_parallel_submitted",8)&&number(line,"walk_parallel_succeeded",8)&&number(line,"walk_parallel_failed",0)&&number(line,"walk_parallel_cancelled",0)&&
    number(line,"walk_parallel_scan_pairs",68)&&number(line,"walk_parallel_scan_scored_pairs",66)&&number(line,"walk_parallel_scan_invalid_pairs",2)&&number(line,"walk_parallel_scan_query_count",67)&&
    number(line,"walk_parallel_scan_initial_node_slots",11)&&number(line,"walk_parallel_scan_initial_edge_slots",12)&&number(line,"walk_parallel_scan_node_slots",0)&&number(line,"walk_parallel_scan_edge_slots",0)&&!strstr(line,"walk_parallel_scan_batch_"));
  truth t{};REQUIRE(t.initialize(false));for(unsigned i=0;i<4;++i){char key[128]{};snprintf(key,sizeof key,"walk_parallel_scan_lane%u_begin",i);CHECK(number(line,key,17*i));snprintf(key,sizeof key,"walk_parallel_scan_lane%u_end",i);CHECK(number(line,key,17*(i+1)));
    snprintf(key,sizeof key,"walk_parallel_scan_lane%u_scored_pairs",i);CHECK(number(line,key,t.walk_valid[i]));snprintf(key,sizeof key,"walk_parallel_scan_lane%u_node_slots",i);CHECK(number(line,key,11+t.walk_valid[i]));
    snprintf(key,sizeof key,"walk_parallel_scan_lane%u_edge_slots",i);CHECK(number(line,key,10+t.walk_growth[i]));}
  CHECK(number(line,"fanout_parallel_scan_pairs",78)&&number(line,"fanout_parallel_scan_scored_pairs",74)&&
    number(line,"fanout_parallel_scan_ranked_moves",6)&&number(line,"fanout_parallel_scan_query_count",75)&&number(line,"fanout_parallel_scan_batch_submitted",4)&&number(line,"fanout_parallel_scan_batch_workers_used",4)&&
    number(line,"fanout_materialization_generated",6)&&number(line,"fanout_materialization_completed",2)&&number(line,"fanout_materialization_preparation_succeeded",6)&&number(line,"fanout_materialization_working_owners",4)&&
    number(line,"fanout_materialization_output_owners",4)&&number(line,"fanout_materialization_working_current_bytes",0)&&number(line,"fanout_materialization_output_current_bytes",0)&&number(line,"fanout_materialization_lane0_candidate_index",50)&&number(line,"fanout_materialization_lane1_candidate_index",48));}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const larch3::resident_merger_optimize_status_report& copied,unsigned lanes,error& e){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));history(p.common.merge);CHECK(!retired.released.current_bytes);
  memory_budget scratch{16*mib},writer{8*mib};const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(wr::science(*g,literal(),scratch,e,'h'));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(wr::science(*g,literal(),scratch,e,'h')&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));
  FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_status_response(out,"copied",copied));char line[65536]{};REQUIRE(find(out,"optimizer_drift_policy",line));CHECK(number(line,"fanout_max_moves",6));if(lanes>1)CHECK(number(line,"fanout_materialization_lanes",lanes));else CHECK(!strstr(line,"fanout_materialization_"));fclose(out);}
void run(const char* path,const char* directory,unsigned lanes,bool scripted){truth t{};REQUIRE(t.initialize(lanes==1));memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};const auto current=main.current(),reserved=w.reserved_bytes();
    larch3::command_frontend frontend{parse};larch3::resident_merger_optimize_status_report copied{};larch3::resident_merger_auto_chunk_report last{};
    for(unsigned i=0;i<2;++i){FILE* out=tmpfile();REQUIRE(out);if(scripted){const auto* command=i?"merger_optimize_step(builder,1);":
          "merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum_uniform,33554432,33554432),rounds(3,1,1,128,0,execution(1,1,0,0,scoring(0,1,16777216))),drift(uniform,final,2,0,0,1000,1000000,1,fanout(2*3,2+2,4194304,16777216)));";
        REQUIRE(submit(frontend,w,command,out,e));}
      else{if(!i)REQUIRE(w.begin_merger_automatic(h,12,policy(lanes),last,e));else REQUIRE(w.step_merger_automatic(h,1,last,e));if(!i){normal(last,0);CHECK(!last.work.attempted_drifts);}else report(last,t,lanes);
        REQUIRE(larch3::write_merger_optimize_chunk_response(out,"copied",!i,last));}response(out,i,lanes);fclose(out);
      REQUIRE(w.inspect_merger_automatic(h,copied,e));state(copied,i,lanes);out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_status(builder);",out,e,0));char line[65536]{};REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"ready",1)&&number(line,"usable",1));
      REQUIRE(find(out,"optimizer_drift_policy",line));CHECK(number(line,"fanout_max_moves",6));if(lanes>1)CHECK(number(line,"fanout_materialization_lanes",lanes));else CHECK(!strstr(line,"fanout_materialization_"));fclose(out);
      bool same=frozen.count==fitch_test::frozen::size(*input);if(same)frozen.transfer(*input,nullptr,same);CHECK(same&&frozen.live==input->memory->current()&&!memcmp(&frozen.metrics,&input->metrics,sizeof frozen.metrics)&&
        !memcmp(&frozen.genomes,&input->genome_storage.metrics(),sizeof frozen.genomes)&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16);}
    publish(w,h,held,directory,copied,lanes,e);if(!scripted){FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_chunk_response(out,"copied",false,last));response(out,1,lanes);fclose(out);}
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-parallel-walk-trajectory-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(seed(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  run(path,directory,1,false);run(path,directory,4,false);run(path,directory,4,true);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("resident parallel WALK preserves the full two-step trajectory and exact endpoint/fanout union across native and authored saved flows");return failures?1:0;}
