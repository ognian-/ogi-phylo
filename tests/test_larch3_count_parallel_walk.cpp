#include "weighted_radii_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_resume_response.hpp"
#include "../src/larch3_fanout_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wt=radius_walk_test;namespace cp=checkpoint_test;namespace fc=final_context_test;namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
static_assert(fc::node_cap>=30&&fc::edge_cap>=90);
void check(bool value,int line){if(!value){fprintf(stderr,"counted parallel walk science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model seed(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
// Literal genotype plus descendant-partition identities. Every list pairs its
// exact weight with the canonical lexical child partition, including the three
// distinct G-genotype partitions of {e,f,h} below the shared A-genotype fork.
fc::model literal(){auto m=seed();m.nodes=30;constexpr unsigned guanine[]{10,15,18,21,22,23};for(auto n:guanine)m.state[n][0]=2;m.state[13][0]=1;
  const auto root=[&](uint64_t id,const uint64_t* children,const float* weights,unsigned n){fc::add(m,0,id,0,-0.0f);for(unsigned i=0;i<n;++i)fc::add(m,id,children[i],i,weights[i]);};
  constexpr uint64_t end[]{11,3,4,5,7,8},cc[]{11,3,13,7,8},gg[]{16,3,4,5,15,8},nested[]{19,3,4,5,8};
  constexpr float ew[]{1,3,4,5,7,8},cw[]{1,3,1,7,8},gw[]{1,3,4,5,1,8},nw[]{1,3,4,5,8};
  root(12,end,ew,6);fc::add(m,11,2,0,1);fc::add(m,11,10,1,1);fc::add(m,10,6,0,1);fc::add(m,10,9,1,1);
  root(14,cc,cw,5);fc::add(m,13,4,0,1);fc::add(m,13,5,1,1);root(17,gg,gw,6);fc::add(m,16,2,0,1);fc::add(m,16,9,1,1);fc::add(m,15,6,0,1);fc::add(m,15,7,1,1);
  root(20,nested,nw,5);fc::add(m,19,2,0,1);fc::add(m,19,18,1,1);fc::add(m,18,15,0,1);fc::add(m,18,9,1,1);
  fc::add(m,19,22,1,1);fc::add(m,22,6,0,1);fc::add(m,22,21,1,1);fc::add(m,21,7,0,1);fc::add(m,21,9,1,1);
  fc::add(m,19,23,1,1);fc::add(m,23,10,0,1);fc::add(m,23,7,1,1);
  constexpr uint64_t befh[]{2,25,4,5,21,8},becc[]{2,25,13,21,8},efh[]{2,3,4,5,18,8},bef[]{2,28,4,5,8,9};
  constexpr float befw[]{2,1,4,5,1,8},bccw[]{2,1,1,1,8},efhw[]{2,1,4,5,1,8},bfw[]{2,1,4,5,8,1};
  root(24,befh,befw,6);fc::add(m,25,3,0,1);fc::add(m,25,6,1,1);root(26,becc,bccw,5);root(27,efh,efhw,6);
  fc::add(m,27,23,4,1);fc::add(m,27,22,4,1);root(29,bef,bfw,6);fc::add(m,28,3,0,1);fc::add(m,28,15,1,1);return m;}
wt::model initial(){const auto source=seed();wt::model m{};m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;for(unsigned p=0;p<3;++p)m.nodes[n].bases[p]=source.state[n][p];}
  for(uint64_t e=0;e<9;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return m;}
constexpr uint64_t ids[2][6]{{18,27,40,49,50,48},{18,27,42,41,40,50}},src[2][6]{{4,5,6,7,7,7},{4,5,6,6,6,7}},dst[2][6]{{5,4,7,6,9,133},{5,4,7,9,133,6}};
struct truth{wt::model endpoint[2]{};wt::transcript walk[2]{};radius_spr_rank ranks[2][12]{};uint64_t count[2]{},pairs[2]{},valid[2]{},growth[2]{},selected_growth[2]{},walk_valid[2][4]{},walk_growth[2][4]{},lane_valid[2][4]{},lane_growth[2][4]{},lane_begin[2][4]{},lane_end[2][4]{};
  bool initialize(bool keep_history=true){for(unsigned row=0;row<2;++row){auto& tree=endpoint[row];tree=initial();if(!wt::predict(tree,1979,16+row,2,128,2,walk[row],keep_history)||walk[row].accepted!=2)return false;
      auto before=initial();uint64_t rng=wt::keyed(1979,16+row);wt::step first{};if(!wt::scan(before,2,128,rng,first,keep_history))return false;
      for(uint64_t n=0;n<walk[row].steps[1].count;++n){const auto& p=walk[row].steps[1].pairs[n];if(!p.valid)continue;++walk_valid[row][n/17];walk_growth[row][n/17]+=before.nodes[before.nodes[p.src].parent].degree==2?4:3;}
      wt::pair candidates[wt::pair_capacity]{};size_t size{};if(!tree.enumerate(row?4:6,candidates,size)||size!=(row?82u:78u))return false;pairs[row]=size;uint64_t begin{};
      for(unsigned lane=0;lane<4;++lane){lane_begin[row][lane]=begin;begin+=size/4+(lane<size%4);lane_end[row][lane]=begin;}
      for(uint64_t n=0;n<size;++n){const auto& p=candidates[n];if(!p.valid)continue;++valid[row];const auto edges=tree.nodes[tree.nodes[p.src].parent].degree==2?4:3;growth[row]+=edges;unsigned lane{};
        while(n>=lane_end[row][lane])++lane;++lane_valid[row][lane];lane_growth[row][lane]+=edges;if(p.score>=6)continue;if(count[row]==12)return false;
        radius_spr_rank r{.candidate_index=n,.src=p.src,.dst=p.dst,.lca=p.lca,.score=p.score,.ua_score=p.ua};uint64_t at=count[row]++;
        while(at){const auto& a=ranks[row][at-1];if(a.score<r.score||(a.score==r.score&&(a.src<r.src||(a.src==r.src&&a.dst<r.dst))))break;ranks[row][at]=a;--at;}ranks[row][at]=r;}
      for(unsigned k=0;k<6;++k)selected_growth[row]+=tree.nodes[tree.nodes[ranks[row][k].src].parent].degree==2?4:3;}
    return true;}};
uint64_t minimum(const fc::model& m,uint64_t node){uint64_t total{};bool seen[fc::node_cap]{};
  for(uint64_t e=0;e<m.edges;++e)if(m.arcs[e].parent==node&&!seen[m.arcs[e].clade]){const auto clade=m.arcs[e].clade;seen[clade]=true;uint64_t best=__UINT64_MAX__;
    for(uint64_t k=0;k<m.edges;++k)if(m.arcs[k].parent==node&&m.arcs[k].clade==clade){const auto child=m.arcs[k].child;auto cost=minimum(m,child);
      for(unsigned p=0;p<3;++p)cost+=m.state[node][p]!=m.state[child][p];if(cost<best)best=cost;}total+=best;}return total;}
void literals(){truth t{};REQUIRE(t.initialize());constexpr uint64_t chosen[2][2]{{28,61},{29,42}},state[]{12565115488136481963ULL,6426654615132277302ULL};
  for(unsigned row=0;row<2;++row){const auto& w=t.walk[row];CHECK(w.steps[0].count==56&&w.steps[0].scored==56&&w.steps[0].chosen==chosen[row][0]&&w.steps[0].move.new_parent==66&&
      w.steps[1].count==68&&w.steps[1].scored==66&&w.steps[1].invalid==2&&w.steps[1].chosen==chosen[row][1]&&w.steps[1].move.new_parent==133&&w.pairs==124&&w.scored==122&&w.queries==124&&
      w.final_rng==state[row]&&w.draws==2&&w.score==6&&!w.ua&&t.endpoint[row].count==12&&t.endpoint[row].slots==134&&t.endpoint[row].edge_slots==393&&t.count[row]==12&&t.valid[row]==(row?78u:74u));
    for(unsigned k=0;k<6;++k){const auto& r=t.ranks[row][k];CHECK(r.candidate_index==ids[row][k]&&r.src==src[row][k]&&r.dst==dst[row][k]&&r.lca==1&&r.score==5&&!r.ua_score);
      auto changed=t.endpoint[row];changed.apply(r.src,r.dst);CHECK(changed.count==(row?(k<2?13u:12u):(k==2?12u:13u)));}}
  const auto m=literal();uint64_t mutations{};for(uint64_t e=0;e<m.edges;++e)for(unsigned p=0;p<3;++p)mutations+=m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p];CHECK(m.nodes==30&&m.edges==90&&mutations==47&&minimum(m,0)==5);}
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
void history(const merge_metrics& m,bool saved){CHECK(m.graphs_added==(saved?21u:17u)&&m.add_calls==m.graphs_added&&m.add_successes==m.graphs_added&&!m.add_failures&&
  m.source_nodes==(saved?245u:205u)&&m.source_edges==(saved?224u:188u)&&m.duplicate_nodes==(saved?195u:159u)&&m.duplicate_edges==(saved?134u:98u)&&!m.fragment_calls);}
void walked(const radius_spr_walk_report& w,const truth& t,unsigned row,unsigned lanes){const auto& p=t.walk[row];const auto& last=w.last;const auto& q=p.steps[1];
  CHECK(w.attempted&&w.score_known&&w.step_limit_reached&&!w.no_eligible&&w.attempted_steps==2&&w.completed_steps==2&&w.accepted_steps==2&&w.neutral_commits==2&&!w.profitable_commits&&
    w.initial_score==6&&w.score==6&&!w.ua_score&&w.pairs==124&&w.scored_pairs==122&&w.invalid_pairs==2&&w.query_count==124&&w.initial_rng_state==p.initial_rng&&w.final_rng_state==p.final_rng&&w.rng_draws==2&&
    w.node_slots==t.endpoint[row].slots&&w.edge_slots==t.endpoint[row].edge_slots&&last.chosen_index==q.chosen&&last.src==q.pairs[q.chosen].src&&last.dst==q.pairs[q.chosen].dst&&last.move.new_parent==q.move.new_parent&&last.scan.node_slots==q.scan_nodes&&last.scan.edge_slots==q.scan_edges);
  CHECK(!last.history_complete&&!last.history_attempted&&!last.history_completed&&last.main_history==(lanes>1?radius_spr_walk_main_history::commits_only:radius_spr_walk_main_history::all_trials));}
void frozen(const fitch_test::frozen& f,const graph& g){bool same=f.count==fitch_test::frozen::size(g);if(same)f.transfer(g,nullptr,same);CHECK(same&&f.live==g.memory->current()&&
  !memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes));}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,bool saved,error& e){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));history(p.common.merge,saved);CHECK(!retired.released.current_bytes);
  memory_budget scratch{16*mib},writer{8*mib};const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(wr::science(*g,literal(),scratch,e,'h'));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(wr::science(*g,literal(),scratch,e,'h')&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));}
void physical(const larch3::resident_parallel_walk_report&,const larch3::resident_fanout_scan_report&,const larch3::resident_parallel_evaluation_report&,const truth&);
void wire(FILE*,const char*,bool);
void direct(const char* path,const char* directory,unsigned lanes){truth t{};REQUIRE(t.initialize(lanes==1));memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen original{*input};const auto current=main.current(),reserved=w.reserved_bytes();
    const auto p=policy(lanes);larch3::resident_merger_walk_fanout_report report{};REQUIRE(w.walk_merger_fanout(h,1979,16,2,p.drift.walk,p.drift.fanout,p.drift.fanout_radius,p.drift.materialization,report,e));const auto& c=report.common;const auto& f=report.fanout;
    CHECK(c.attempted&&c.completed&&c.count==2&&c.start==16&&c.baseline_added==2&&c.endpoint_added==2&&f.completed&&f.ranked_moves==12&&f.alternatives_added==12&&!c.source_budget.current_bytes&&!c.controller.current_bytes);history(c.merge,false);
    for(unsigned row=0;row<2;++row){const auto& job=c.phase.jobs[row];walked(job.search,t,row,lanes);CHECK(job.id==16+row&&job.status==sampling_job_status::succeeded&&c.baseline[row].verified&&c.baseline[row].added&&c.baseline[row].score==6&&!c.baseline[row].ua_score&&
        c.endpoint[row].verified&&c.endpoint[row].added&&c.endpoint[row].score==6&&!c.endpoint[row].ua_score&&c.endpoint[row].nodes==12&&c.endpoint[row].edges==11&&c.endpoint[row].mutations==6&&
        job.working.trial_committed==2&&job.working.trial_rolled_back==(lanes>1?0u:122+t.valid[row]+6)&&job.working.node_slots==(lanes>1?12u:134+t.valid[row]+6)&&
        job.working.edge_slots==(lanes>1?15u:393+t.growth[row]+t.selected_growth[row])&&!c.working[row].current_bytes&&!c.assigned[row].current_bytes);
      CHECK(f.jobs[row].id==16+row&&f.jobs[row].status==sampling_job_status::succeeded&&f.jobs[row].depth_known&&f.jobs[row].endpoint_depth==(row?2u:3u)&&f.jobs[row].effective_radius==(row?4u:6u)&&
        f.jobs[row].search.pairs==t.pairs[row]&&f.jobs[row].search.scored_pairs==t.valid[row]&&f.jobs[row].search.profitable_pairs==12&&f.jobs[row].search.ranked_moves==6);
      for(unsigned k=0;k<6;++k){const auto& r=f.rank[k];const auto& a=r.jobs[row];CHECK(r.rank==k&&r.eligible==2&&r.added==2&&a.eligible&&a.rolled_back&&a.selected.candidate_index==ids[row][k]&&a.selected.src==src[row][k]&&a.selected.dst==t.ranks[row][k].dst&&
          a.assignment.verified&&a.assignment.added&&a.assignment.score==5&&!a.assignment.ua_score&&a.assignment.nodes==(row?(k<2?13u:12u):(k==2?12u:13u)));if(lanes>1)CHECK(!r.batch.started&&!r.batch.submitted);}}
    if(lanes>1){CHECK(!c.phase.search.started&&!c.phase.search.submitted);physical(c.phase.parallel_walk,f.parallel_scan,f.materialization_waves,t);}else CHECK(!c.phase.parallel_walk.attempted&&!f.parallel_scan.attempted&&!f.materialization_waves.attempted);
    frozen(original,*input);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16);FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_walk_fanout_response(out,"copied",report));wire(out,"merger_walk_fanout",lanes>1);fclose(out);
    publish(w,h,held,directory,false,e);out=tmpfile();REQUIRE(out&&larch3::write_merger_walk_fanout_response(out,"copied",report));wire(out,"merger_walk_fanout",lanes>1);fclose(out);
  }CHECK(!main.current());}
void saved(const char* path,const char* directory){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen original{*input};const auto current=main.current(),reserved=w.reserved_bytes();
    larch3::command_frontend frontend{parse};larch3::resident_merger_optimize_status_report copied{};
    for(unsigned iteration=0;iteration<2;++iteration){FILE* out=tmpfile();REQUIRE(out);const auto* command=iteration?"merger_optimize_step(builder,1);":
        "merger_optimize_drift_begin(builder,1979,8,0,sampling(minimum_uniform,33554432,33554432),rounds(3,1,1,128,0,execution(1,1,0,0,scoring(0,1,16777216))),drift(uniform,final,2,0,0,1000,1000000,1,fanout(6,4,4194304,16777216)),2);";
      REQUIRE(submit(frontend,w,command,out,e));char line[65536]{};REQUIRE(find(out,iteration?"merger_optimize_step":"merger_optimize_drift_begin",line));CHECK(number(line,"first_iteration",iteration)&&number(line,"completed",1));
      if(iteration){wire(out,"optimizer_drift_summary",true);REQUIRE(find(out,"optimizer_drift_summary",line));CHECK(number(line,"attempted_drifts",1)&&number(line,"escapes",1)&&number(line,"drift_baseline_added",2)&&number(line,"drift_endpoint_added",2)&&number(line,"drift_alternatives_added",12)&&number(line,"drift_public_add_attempts",16)&&number(line,"public_add_attempts",18));}fclose(out);
      REQUIRE(w.inspect_merger_automatic(h,copied,e));const auto& s=copied.state;const auto& progress=s.progress;CHECK(copied.ready&&copied.usable&&!copied.stale&&s.start==8&&s.count==2&&s.operation.total_iterations==3&&s.operation.drift.walk.max_steps==2&&
        s.operation.drift.fanout.max_moves==6&&s.operation.drift.materialization.lanes==4&&progress.next_iteration==iteration+1&&!progress.terminal&&!progress.failed&&progress.pending_resume==bool(iteration)&&progress.public_add_attempts==(iteration?20u:2u)&&progress.best_observed_objective==6&&!progress.idle_iterations);
      out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_status(builder);",out,e,0));REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"count",2)&&number(line,"ready",1)&&number(line,"usable",1));fclose(out);
      frozen(original,*input);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16);}
    publish(w,h,held,directory,true,e);FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_status_response(out,"copied",copied));char line[65536]{};REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"count",2)&&number(line,"ready",1));fclose(out);
  }CHECK(!main.current()&&!parse.current());}
void physical(const larch3::resident_parallel_walk_report& p,const larch3::resident_fanout_scan_report& q,const larch3::resident_parallel_evaluation_report& w,const truth& t){const auto& x=p.execution;
  CHECK(p.attempted&&p.completed&&p.count==2&&p.attempted_rows==2&&p.completed_rows==2&&p.last_row==1&&p.source_id==17&&x.scan_calls==4&&x.refresh_attempted==2&&x.refresh_completed==2&&
    x.workers_requested==4&&x.workers_used==4&&x.submitted==16&&x.succeeded==16&&!x.failed&&!x.cancelled&&x.refresh_remap_bytes==88&&x.refresh_allocations&&x.refresh_copy_bytes);
  uint64_t allocations{},copies{};for(unsigned row=0;row<2;++row){const auto& r=p.rows[row];const auto& a=r.execution;CHECK(r.attempted&&r.completed&&a.scan_calls==2&&a.refresh_attempted==1&&a.refresh_completed==1&&
      a.submitted==8&&a.succeeded==8&&!a.failed&&!a.cancelled&&a.workers_requested==4&&a.workers_used==4&&a.refresh_remap_bytes==88&&a.refresh_allocations&&a.refresh_copy_bytes);allocations+=a.refresh_allocations;copies+=a.refresh_copy_bytes;}
  CHECK(x.refresh_allocations==allocations&&x.refresh_copy_bytes==copies);const auto& last=p.last_scan.scan;CHECK(p.last_scan.journal_complete&&last.complete&&last.pairs==68&&last.scored_pairs==66&&last.invalid_pairs==2&&
    last.query_count==67&&last.baseline_score==6&&!last.baseline_ua_score&&last.initial_node_slots==11&&last.initial_edge_slots==12&&!last.node_slots&&!last.edge_slots);
  for(unsigned i=0;i<4;++i){const auto& l=p.lanes[i];CHECK(l.initialized&&l.status==sampling_job_status::succeeded&&l.begin==17*i&&l.end==17*(i+1)&&l.scan.scored_pairs==t.walk_valid[1][i]&&
    l.scan.node_slots==11+t.walk_valid[1][i]&&l.scan.edge_slots==10+t.walk_growth[1][i]);}
  const auto& scan=q.native.scan;CHECK(q.attempted&&q.count==2&&q.attempted_scans==2&&q.completed_scans==2&&q.last_row==1&&q.source_id==17&&q.total_batch.submitted==8&&q.total_batch.succeeded==8&&q.total_batch.workers_used==4&&
    !q.total_batch.failed&&!q.total_batch.cancelled&&q.batch.submitted==4&&q.batch.succeeded==4&&q.batch.workers_used==4&&q.native.journal_complete&&scan.complete&&scan.pairs==82&&scan.scored_pairs==78&&scan.invalid_pairs==4&&
    scan.profitable_pairs==12&&scan.ties==66&&!scan.worse&&scan.query_count==79&&scan.ranked_moves==6&&scan.baseline_score==6&&!scan.baseline_ua_score&&scan.initial_node_slots==12&&scan.initial_edge_slots==15&&!scan.node_slots&&!scan.edge_slots);
  for(unsigned i=0;i<4;++i){const auto& l=q.lanes[i];CHECK(l.initialized&&l.status==sampling_job_status::succeeded&&l.begin==t.lane_begin[1][i]&&l.end==t.lane_end[1][i]&&l.scan.pairs==t.lane_end[1][i]-t.lane_begin[1][i]&&
    l.scan.scored_pairs==t.lane_valid[1][i]&&l.scan.node_slots==12+t.lane_valid[1][i]&&l.scan.edge_slots==11+t.lane_growth[1][i]);}
  CHECK(w.lanes==4&&w.lane_reserved_bytes==80*mib&&w.attempted==3&&w.verified==3&&w.completed==3&&w.generated==12&&w.initialized_lanes==12&&w.submitted==12&&w.succeeded==12&&!w.failed&&!w.queries&&!w.evaluated&&
    w.preparation_attempted==3&&w.preparation_completed==3&&w.preparation_submitted==12&&w.preparation_succeeded==12&&!w.preparation_failed&&w.last_count==4&&w.last_batch.submitted==4&&w.last_batch.workers_used==4&&
    w.working.owners==4&&w.assigned.owners==4&&w.working.limit_bytes==16*mib&&w.assigned.limit_bytes==64*mib&&!w.working.current_bytes&&!w.assigned.current_bytes);
  for(unsigned i=0;i<4;++i){const auto row=i%2,rank=4+i/2;const auto& l=w.last[i];const auto& r=t.ranks[row][rank];const auto& a=l.replay.assignment;CHECK(l.initialized&&l.row==row&&l.source_id==16+row&&l.rank==rank&&l.selected_count==6&&l.native_pairs==t.pairs[row]&&
      l.replay.selected.candidate_index==r.candidate_index&&l.replay.selected.src==r.src&&l.replay.selected.dst==r.dst&&l.replay.rolled_back&&a.verified&&a.added&&a.score==5&&!a.ua_score&&a.nodes==(row?12u:13u)&&l.preparation.prepared&&l.prepared_add.added);}}
void wire(FILE* out,const char* tag,bool parallel){char line[65536]{};REQUIRE(find(out,tag,line));if(!parallel){CHECK(!strstr(line,"walk_parallel_")&&!strstr(line,"fanout_parallel_scan_")&&!strstr(line,"fanout_materialization_"));return;}
  CHECK(number(line,"walk_parallel_attempted",1)&&number(line,"walk_parallel_completed",1)&&number(line,"walk_parallel_source_id",17)&&number(line,"walk_parallel_lanes",4)&&
    number(line,"walk_parallel_scan_calls",4)&&number(line,"walk_parallel_refresh_attempted",2)&&number(line,"walk_parallel_refresh_completed",2)&&number(line,"walk_parallel_refresh_remap_bytes",88)&&
    number(line,"walk_parallel_workers_requested",4)&&number(line,"walk_parallel_workers_used",4)&&number(line,"walk_parallel_submitted",16)&&number(line,"walk_parallel_succeeded",16)&&number(line,"walk_parallel_failed",0)&&number(line,"walk_parallel_cancelled",0)&&
    number(line,"walk_parallel_scan_pairs",68)&&number(line,"walk_parallel_scan_scored_pairs",66)&&number(line,"walk_parallel_scan_query_count",67)&&number(line,"walk_parallel_scan_initial_node_slots",11)&&number(line,"walk_parallel_scan_initial_edge_slots",12)&&!strstr(line,"walk_parallel_scan_batch_"));
  CHECK(number(line,"fanout_parallel_scan_source_id",17)&&number(line,"fanout_parallel_scan_pairs",82)&&number(line,"fanout_parallel_scan_scored_pairs",78)&&number(line,"fanout_parallel_scan_query_count",79)&&
    number(line,"fanout_parallel_scan_batch_submitted",4)&&number(line,"fanout_parallel_scan_batch_succeeded",4)&&number(line,"fanout_parallel_scan_initial_node_slots",12)&&number(line,"fanout_parallel_scan_initial_edge_slots",15)&&
    number(line,"fanout_materialization_generated",12)&&number(line,"fanout_materialization_attempted",3)&&number(line,"fanout_materialization_completed",3)&&number(line,"fanout_materialization_preparation_succeeded",12)&&
    number(line,"fanout_materialization_working_owners",4)&&number(line,"fanout_materialization_output_owners",4)&&number(line,"fanout_materialization_working_current_bytes",0)&&number(line,"fanout_materialization_output_current_bytes",0));
  for(unsigned i=0;i<4;++i){const auto row=i%2,rank=4+i/2;char key[128]{};snprintf(key,sizeof key,"fanout_materialization_lane%u_row",i);CHECK(number(line,key,row));
    snprintf(key,sizeof key,"fanout_materialization_lane%u_source_id",i);CHECK(number(line,key,16+row));snprintf(key,sizeof key,"fanout_materialization_lane%u_rank",i);CHECK(number(line,key,rank));
    snprintf(key,sizeof key,"fanout_materialization_lane%u_candidate_index",i);CHECK(number(line,key,ids[row][rank]));}}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-count-parallel-walk-science-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(seed(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  direct(path,directory,1);direct(path,directory,4);saved(path,directory);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("counted parallel trajectories reuse one bank, preserve per-row RNG and ordered fanout imports, and publish the exact source-free union");return failures?1:0;}
