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
void check(bool value,int line){if(!value){fprintf(stderr,"authored drift fanout science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model seed(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
// Distinct genotype/descendant-partition roles: STAR, AG, AG+CC, GG,
// A(GG), and AG+TT. Each child list is in canonical lexical clade order.
fc::model literal(){auto m=seed();m.nodes=20;m.state[12][0]=1;m.state[14][0]=2;m.state[18][0]=3;
  const auto root=[&](uint64_t id,const uint64_t* children,const float* weights,unsigned n){fc::add(m,0,id,0,-0.0f);for(unsigned i=0;i<n;++i)fc::add(m,id,children[i],i,weights[i]);};
  constexpr uint64_t ag[]{10,3,4,5,7,8,9},cc[]{10,3,12,7,8,9},gg[]{2,3,4,5,14,8,9},agg[]{16,3,4,5,8,9},tt[]{10,3,4,5,7,18};
  constexpr float agw[]{1,3,4,5,7,8,9},ccw[]{1,3,1,7,8,9},ggw[]{1,3,4,5,1,8,9},aggw[]{1,3,4,5,8,9},ttw[]{1,3,4,5,7,1};
  root(11,ag,agw,7);fc::add(m,10,2,0,1);fc::add(m,10,6,1,1);root(13,cc,ccw,6);fc::add(m,12,4,0,1);fc::add(m,12,5,1,1);
  root(15,gg,ggw,7);fc::add(m,14,6,0,1);fc::add(m,14,7,1,1);root(17,agg,aggw,6);fc::add(m,16,2,0,1);fc::add(m,16,14,1,1);
  root(19,tt,ttw,6);fc::add(m,18,8,0,1);fc::add(m,18,9,1,1);return m;}
wt::model initial(){const auto source=seed();wt::model m{};m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;for(unsigned p=0;p<3;++p)m.nodes[n].bases[p]=source.state[n][p];}
  for(uint64_t e=0;e<9;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return m;}
struct truth{wt::model endpoint{};cp::step walk{};radius_spr_rank ranks[6]{};uint64_t count{},valid[4]{},growth[4]{};
  bool initialize(bool keep_history=true){endpoint=initial();uint64_t rng=wt::keyed(1979,16),spent{};if(!cp::advance(endpoint,rng,spent,{2,128,1,1979,0,0},walk,keep_history)||!walk.scan.committed||spent)return false;
    wt::pair pairs[wt::pair_capacity]{},bounded[wt::pair_capacity]{};size_t size{},other{};if(!endpoint.enumerate(4,pairs,size)||size!=68||!endpoint.enumerate(2,bounded,other)||other!=size)return false;
    for(uint64_t i=0;i<size;++i){const auto& p=pairs[i];const auto& b=bounded[i];if(p.src!=b.src||p.dst!=b.dst||p.lca!=b.lca||p.valid!=b.valid||(p.valid&&(p.score!=b.score||p.ua!=b.ua)))return false;
      if(!p.valid)continue;++valid[i/17];growth[i/17]+=endpoint.nodes[endpoint.nodes[p.src].parent].degree==2?4:3;if(p.score>=6)continue;if(count==6)return false;
      radius_spr_rank r{.candidate_index=i,.src=p.src,.dst=p.dst,.lca=p.lca,.score=p.score,.ua_score=p.ua};uint64_t at=count++;
      while(at){const auto& a=ranks[at-1];if(a.score<r.score||(a.score==r.score&&(a.src<r.src||(a.src==r.src&&a.dst<r.dst))))break;ranks[at]=a;--at;}ranks[at]=r;}
    return !pairs[0].valid&&pairs[0].src==2&&pairs[0].dst==6&&pairs[0].lca==walk.scan.move.new_parent&&!pairs[31].valid&&pairs[31].src==6&&pairs[31].dst==2&&pairs[31].lca==walk.scan.move.new_parent;}};
void literals(){truth t{};REQUIRE(t.initialize());const auto& s=t.walk.scan;CHECK(s.count==56&&s.scored==56&&s.eligible==56&&s.ordinal==28&&s.chosen==28&&s.draws==1&&s.initial_rng==8210429923199636609ULL&&
    s.final_rng==1164400668813283478ULL&&t.walk.score==6&&!t.walk.ua&&t.endpoint.count==11&&t.endpoint.slots==67&&t.endpoint.edge_slots==180&&t.count==6);
  constexpr uint64_t ids[]{16,24,35,45,50,58},src[]{4,5,6,7,8,9},dst[]{5,4,7,6,9,8};for(unsigned k=0;k<6;++k){const auto& r=t.ranks[k];CHECK(r.candidate_index==ids[k]&&r.src==src[k]&&r.dst==dst[k]&&r.lca==1&&r.score==5&&!r.ua_score);
    auto changed=t.endpoint;changed.apply(r.src,r.dst);CHECK(changed.count==(k==2?11u:12u));}
  const auto m=literal();uint64_t mutations{};for(uint64_t e=0;e<m.edges;++e)for(unsigned p=0;p<3;++p)mutations+=m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p];CHECK(m.nodes==20&&m.edges==56&&mutations==30);}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,r,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
larch3::automatic_run_options policy(){larch3::automatic_run_options p{};p.total_iterations=3;auto& r=p.rounds;r.sample_seed=1979;r.max_iterations=r.patience=1;r.source_bytes=r.initial_tree_bytes=32*mib;
  r.sampling_policy=minimum_sampling_policy::full_minimum_trees;r.selection.switch_after=__UINT64_MAX__;r.selection.selection_seed=1979;r.selection.radius=2;r.selection.pair_cap=128;r.radii.max_stages=1;
  r.radii.refresh_whole=true;r.radii.refresh_seed=1979;r.radii.refresh_source_bytes=32*mib;r.explicit_scan_lanes=r.explicit_scoring=true;auto& s=r.radii.scoring;s.parsimony_coefficient=0;s.novelty_coefficient=1;s.delta_ceiling=-1;s.query_bytes=16*mib;s.scan_lanes=1;
  auto& d=p.drift;d.enabled=true;d.sample_seed=1979;d.objective_source_bytes=32*mib;d.walk={2,128,1,1979,0,0};d.fanout={2,128,6};d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;d.materialization={4,4*mib,16*mib};return p;}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* at=strstr(line,needle);if(!at)return false;at+=strlen(needle);if(*at<'0'||*at>'9')return false;
  char* end{};const auto value=strtoull(at,&end,10);return value==expected&&end>at&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[65536]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits=1){larch3::dispatch_result r{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,out,r,e)){fprintf(stderr,"drift fanout command %u/%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message);return false;}CHECK(r.committed_commands==commits);return true;}
void history(const merge_metrics& m){CHECK(m.graphs_added==11&&m.add_calls==11&&m.add_successes==11&&!m.add_failures&&m.source_nodes==122&&m.source_edges==111&&m.duplicate_nodes==92&&m.duplicate_edges==55&&!m.fragment_calls);}
void normal(const larch3::resident_merger_auto_chunk_report& r,unsigned iteration){const auto& n=r.work.rounds;const auto& d=n.last.last;CHECK(r.admitted&&r.completed&&r.first_iteration==iteration&&r.count==1&&n.completed_iterations==1&&
    n.initial.rows[0].id==12+iteration&&n.initial.rows[0].score==6&&!n.initial.rows[0].ua_score&&n.observed_pre_iteration_objective==6&&n.baseline_added==1&&!n.alternatives_added&&n.public_add_attempts==1&&
    d.shortlist_applied&&d.shortlist_limit==3&&d.eligible_candidates[0]==6&&d.shortlisted_candidates[0]==3&&d.evaluated[0]==3&&!d.negative[0]&&!d.selected_count[0]&&d.queries==3&&
    !n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes&&!d.common.controller.current_bytes&&!d.common.working[0].current_bytes&&!d.common.assigned[0].current_bytes&&!d.query[0].current_bytes);}
void scan_and_waves(const larch3::resident_merger_auto_drift_report& work,const truth& t){const auto& p=work.fanout_parallel_scan;const auto& n=p.native;const auto& s=n.scan;
  CHECK(p.attempted&&p.source_id==16&&n.journal_complete&&n.initialized_lanes==4&&n.active_lanes==4&&s.complete&&s.baseline_score==6&&!s.baseline_ua_score&&s.pairs==68&&s.invalid_pairs==2&&s.scored_pairs==66&&
    s.profitable_pairs==6&&s.ties==60&&!s.worse&&s.query_count==67&&s.ranked_moves==6&&s.initial_nodes==11&&s.initial_edges==10&&s.initial_node_slots==t.endpoint.slots&&s.initial_edge_slots==t.endpoint.edge_slots&&!s.node_slots&&!s.edge_slots&&p.batch.submitted==4&&p.batch.succeeded==4&&p.batch.workers_used==4);
  for(unsigned i=0;i<4;++i){const auto& l=p.lanes[i];CHECK(l.initialized&&l.begin==17*i&&l.end==17*(i+1)&&l.status==sampling_job_status::succeeded&&l.scan.pairs==17&&l.scan.scored_pairs==t.valid[i]&&
      l.scan.invalid_pairs==17-t.valid[i]&&l.scan.initial_node_slots==11&&l.scan.initial_edge_slots==10&&l.scan.node_slots==11+t.valid[i]&&l.scan.edge_slots==10+t.growth[i]);}
  const auto& w=work.fanout_materialization_waves;CHECK(w.lanes==4&&w.lane_reserved_bytes==80*mib&&w.attempted==2&&w.verified==2&&w.completed==2&&w.initialized_lanes==6&&w.submitted==6&&w.succeeded==6&&w.generated==6&&!w.queries&&!w.evaluated&&
    w.preparation_attempted==2&&w.preparation_completed==2&&w.preparation_submitted==6&&w.preparation_succeeded==6&&!w.preparation_failed&&w.last_count==2&&w.last_source_id==16&&w.last_batch.submitted==2&&w.last_batch.workers_used==2&&
    w.working.owners==4&&w.assigned.owners==4&&w.working.limit_bytes==16*mib&&w.assigned.limit_bytes==64*mib&&!w.working.current_bytes&&!w.assigned.current_bytes);
  for(unsigned i=0;i<2;++i){const auto& l=w.last[i];const auto& r=t.ranks[4+i];const auto& a=l.replay.assignment;CHECK(l.initialized&&l.rank==4+i&&l.source_id==16&&l.selected_count==6&&l.native_pairs==68&&
      l.replay.selected.candidate_index==r.candidate_index&&l.replay.selected.src==r.src&&l.replay.selected.dst==r.dst&&a.verified&&a.add_attempted&&a.added&&a.score==5&&!a.ua_score&&l.replay.rolled_back&&l.preparation.prepared&&l.prepared_add.added);}}
void report(const larch3::resident_merger_auto_chunk_report& r,const truth& t){normal(r,1);const auto& work=r.work;const auto& d=work.attempts[0][0];const auto& row=work.last[0];
  CHECK(work.attempted_drifts==1&&work.completed_drifts==1&&work.escapes==1&&work.public_add_attempts==9&&d.start==16&&d.entry_objective==6&&d.post_objective==5&&d.escaped&&!d.resumed&&d.baseline_added==1&&d.endpoint_added==1&&d.alternatives_added==6&&
    row.id==16&&row.status==sampling_job_status::succeeded&&row.initial_score==6&&row.score==6&&!row.ua_score&&row.accepted_steps==1&&row.neutral_commits==1&&row.fanout_ranked==6&&row.fanout_added==6&&row.last.chosen_index==28&&
    row.initial_rng_state==t.walk.scan.initial_rng&&row.final_rng_state==t.walk.scan.final_rng&&row.rng_draws==1&&row.fanout_depth_known&&row.fanout_endpoint_depth==2&&row.fanout_effective_radius==4&&
    !work.objective.source.current_bytes&&!work.objective.controller.current_bytes);scan_and_waves(work,t);history(work.rounds.merge);}
void state(const larch3::resident_merger_optimize_status_report& r,unsigned iteration){const auto& p=r.state.operation;const auto& d=p.drift;const auto& a=r.state.progress;
  CHECK(r.initialized&&!r.stale&&r.ready&&r.usable&&r.state.start==12&&r.state.count==1&&p.total_iterations==3&&p.rounds.radii.scoring.max_moves==1&&p.rounds.radii.scoring.novelty_coefficient==1&&
    d.enabled&&!d.every_step&&d.sample_seed==1979&&d.walk.move_seed==1979&&d.walk.max_steps==1&&d.max_attempts==1&&d.fanout.max_moves==6&&d.fanout_radius==larch3::fanout_radius_policy::endpoint_depth&&
    d.materialization.lanes==4&&d.materialization.work_bytes==4*mib&&d.materialization.output_bytes==16*mib&&a.next_iteration==iteration+1&&!a.terminal&&!a.failed&&a.pending_resume==bool(iteration)&&
    a.public_add_attempts==(iteration?10u:1u)&&a.best_observed_objective==6&&!a.idle_iterations);}
void response(FILE* out,unsigned iteration){char line[65536]{};REQUIRE(find(out,iteration?"merger_optimize_step":"merger_optimize_drift_begin",line));CHECK(number(line,"first_iteration",iteration)&&number(line,"completed",1));
  REQUIRE(find(out,"optimizer_drift_policy",line));CHECK(number(line,"fanout_max_moves",6)&&number(line,"fanout_radius_policy",1)&&number(line,"fanout_materialization_lanes",4)&&number(line,"fanout_materialization_work_bytes",4*mib)&&number(line,"fanout_materialization_output_bytes",16*mib));
  if(!iteration)return;REQUIRE(find(out,"optimizer_drift_summary",line));CHECK(number(line,"attempted_drifts",1)&&number(line,"escapes",1)&&number(line,"pending_resume",1)&&number(line,"drift_public_add_attempts",8)&&number(line,"public_add_attempts",9)&&
    number(line,"drift_baseline_added",1)&&number(line,"drift_endpoint_added",1)&&number(line,"drift_alternatives_added",6)&&number(line,"fanout_parallel_scan_pairs",68)&&number(line,"fanout_parallel_scan_scored_pairs",66)&&
    number(line,"fanout_parallel_scan_ranked_moves",6)&&number(line,"fanout_parallel_scan_query_count",67)&&number(line,"fanout_parallel_scan_batch_submitted",4)&&number(line,"fanout_parallel_scan_batch_workers_used",4)&&
    number(line,"fanout_materialization_generated",6)&&number(line,"fanout_materialization_completed",2)&&number(line,"fanout_materialization_preparation_succeeded",6)&&number(line,"fanout_materialization_working_owners",4)&&
    number(line,"fanout_materialization_output_owners",4)&&number(line,"fanout_materialization_working_current_bytes",0)&&number(line,"fanout_materialization_output_current_bytes",0)&&number(line,"fanout_materialization_lane0_candidate_index",50)&&number(line,"fanout_materialization_lane1_candidate_index",58));}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const larch3::resident_merger_optimize_status_report& copied,error& e){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));history(p.common.merge);CHECK(!retired.released.current_bytes);
  memory_budget scratch{16*mib},writer{8*mib};const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(wr::science(*g,literal(),scratch,e,'h'));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(wr::science(*g,literal(),scratch,e,'h')&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));
  FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_status_response(out,"copied",copied));char line[65536]{};REQUIRE(find(out,"optimizer_drift_policy",line));CHECK(number(line,"fanout_max_moves",6)&&number(line,"fanout_materialization_lanes",4));fclose(out);}
void run(const char* path,const char* directory,bool scripted){truth t{};REQUIRE(t.initialize(false));memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};const auto current=main.current(),reserved=w.reserved_bytes();
    larch3::command_frontend frontend{parse};larch3::resident_merger_optimize_status_report copied{};larch3::resident_merger_auto_chunk_report last{};
    for(unsigned i=0;i<2;++i){FILE* out=tmpfile();REQUIRE(out);if(scripted){const auto* command=i?"merger_optimize_step(builder,1);":
          "merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum_uniform,33554432,33554432),rounds(3,1,1,128,0,execution(1,1,0,0,scoring(0,1,16777216))),drift(uniform,final,1,0,0,1000,1000000,1,fanout(2*3,2+2,4194304,16777216)));";
        REQUIRE(submit(frontend,w,command,out,e));}
      else{if(!i)REQUIRE(w.begin_merger_automatic(h,12,policy(),last,e));else REQUIRE(w.step_merger_automatic(h,1,last,e));if(!i){normal(last,0);CHECK(!last.work.attempted_drifts);}else report(last,t);
        REQUIRE(larch3::write_merger_optimize_chunk_response(out,"copied",!i,last));}response(out,i);fclose(out);
      REQUIRE(w.inspect_merger_automatic(h,copied,e));state(copied,i);out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_status(builder);",out,e,0));char line[65536]{};REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"ready",1)&&number(line,"usable",1));
      REQUIRE(find(out,"optimizer_drift_policy",line));CHECK(number(line,"fanout_max_moves",6)&&number(line,"fanout_materialization_lanes",4));fclose(out);
      bool same=frozen.count==fitch_test::frozen::size(*input);if(same)frozen.transfer(*input,nullptr,same);CHECK(same&&frozen.live==input->memory->current()&&!memcmp(&frozen.metrics,&input->metrics,sizeof frozen.metrics)&&
        !memcmp(&frozen.genomes,&input->genome_storage.metrics(),sizeof frozen.genomes)&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16);}
    publish(w,h,held,directory,copied,e);if(!scripted){FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_chunk_response(out,"copied",false,last));response(out,1);fclose(out);}
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-drift-fanout-policy-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(seed(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  run(path,directory,false);run(path,directory,true);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("authored saved fanout K6/B4 reaches the independent endpoint, performs real SCAN/GEN/PREP and preserves exact source-free payloads");return failures?1:0;}
