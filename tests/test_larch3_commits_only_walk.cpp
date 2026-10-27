#include "weighted_radii_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_resume_response.hpp"
#include "../src/larch3_fanout_response.hpp"
#include "../src/larch3_checkpoint_fanout_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wt=radius_walk_test;namespace cp=checkpoint_test;namespace fc=final_context_test;namespace wr=weighted_radii_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
static_assert(fc::node_cap>=26&&fc::edge_cap>=67);
void check(bool value,int line){if(!value){fprintf(stderr,"resident commits-only walk science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model seed(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
// Literal genotype plus descendant-partition identities. Every list pairs its
// exact weight with the canonical lexical child partition, including the three
// distinct G-genotype partitions of {e,f,h} below the shared A-genotype fork.
fc::model literal(bool checkpoints=true){auto m=seed();m.nodes=checkpoints?26:24;constexpr unsigned guanine[]{10,15,18,21,22,23};for(auto n:guanine)m.state[n][0]=2;m.state[13][0]=1;
  const auto root=[&](uint64_t id,const uint64_t* children,const float* weights,unsigned n){fc::add(m,0,id,0,-0.0f);for(unsigned i=0;i<n;++i)fc::add(m,id,children[i],i,weights[i]);};
  constexpr uint64_t end[]{11,3,4,5,7,8},cc[]{11,3,13,7,8},gg[]{16,3,4,5,15,8},nested[]{19,3,4,5,8};
  constexpr float ew[]{1,3,4,5,7,8},cw[]{1,3,1,7,8},gw[]{1,3,4,5,1,8},nw[]{1,3,4,5,8};
  root(12,end,ew,6);fc::add(m,11,2,0,1);fc::add(m,11,10,1,1);fc::add(m,10,6,0,1);fc::add(m,10,9,1,1);
  root(14,cc,cw,5);fc::add(m,13,4,0,1);fc::add(m,13,5,1,1);root(17,gg,gw,6);fc::add(m,16,2,0,1);fc::add(m,16,9,1,1);fc::add(m,15,6,0,1);fc::add(m,15,7,1,1);
  root(20,nested,nw,5);fc::add(m,19,2,0,1);fc::add(m,19,18,1,1);fc::add(m,18,15,0,1);fc::add(m,18,9,1,1);
  fc::add(m,19,22,1,1);fc::add(m,22,6,0,1);fc::add(m,22,21,1,1);fc::add(m,21,7,0,1);fc::add(m,21,9,1,1);
  fc::add(m,19,23,1,1);fc::add(m,23,10,0,1);fc::add(m,23,7,1,1);if(checkpoints){constexpr uint64_t ag[]{24,3,4,5,7,8,9};constexpr float aw[]{1,3,4,5,7,8,9};
    root(25,ag,aw,7);fc::add(m,24,2,0,1);fc::add(m,24,6,1,1);}return m;}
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
  truth compact{};REQUIRE(compact.initialize(false));CHECK(compact.walk.steps[0].move.new_parent==10&&compact.walk.steps[1].move.new_parent==11&&compact.endpoint.slots==12&&compact.endpoint.edge_slots==15&&
    compact.walk.pairs==124&&compact.walk.scored==122&&compact.walk.queries==124&&compact.walk.final_rng==t.walk.final_rng&&compact.walk.draws==2&&compact.count==12);
  for(unsigned k=0;k<6;++k){const auto& r=compact.ranks[k];CHECK(r.candidate_index==ids[k]&&r.src==src[k]&&r.dst==(k==5?11u:dst[k])&&r.lca==1&&r.score==5&&!r.ua_score);}
  REQUIRE(compact.endpoint.score(score,ua,assigned));CHECK(compact.endpoint.nodes[11].bases[0]==0&&assigned[11][0]==2&&score==6&&!ua);
  const auto m=literal();uint64_t mutations{};for(uint64_t e=0;e<m.edges;++e)for(unsigned p=0;p<3;++p)mutations+=m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p];CHECK(m.nodes==26&&m.edges==67&&mutations==34&&minimum(m,0)==5);const auto final=literal(false);CHECK(final.nodes==24&&final.edges==57&&minimum(final,0)==5);}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,r,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
larch3::automatic_run_options policy(unsigned lanes){larch3::automatic_run_options p{};p.total_iterations=3;auto& r=p.rounds;r.sample_seed=1979;r.max_iterations=r.patience=1;r.source_bytes=r.initial_tree_bytes=32*mib;
  r.sampling_policy=minimum_sampling_policy::full_minimum_trees;r.selection.switch_after=__UINT64_MAX__;r.selection.selection_seed=1979;r.selection.radius=2;r.selection.pair_cap=128;r.radii.max_stages=1;
  r.radii.refresh_whole=true;r.radii.refresh_seed=1979;r.radii.refresh_source_bytes=32*mib;r.explicit_scan_lanes=r.explicit_scoring=true;auto& s=r.radii.scoring;s.parsimony_coefficient=0;s.novelty_coefficient=1;s.delta_ceiling=-1;s.query_bytes=16*mib;s.scan_lanes=1;
  auto& d=p.drift;d.enabled=d.every_step=true;d.sample_seed=1979;d.objective_source_bytes=32*mib;d.walk={2,128,2,1979,0,0};d.fanout={2,128,6};d.fanout_radius=larch3::fanout_radius_policy::endpoint_depth;d.materialization={lanes,lanes>1?4*mib:0,lanes>1?16*mib:0};return p;}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* at=strstr(line,needle);if(!at)return false;at+=strlen(needle);if(*at<'0'||*at>'9')return false;
  char* end{};const auto value=strtoull(at,&end,10);return value==expected&&end>at&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[65536]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits=1){larch3::dispatch_result r{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,out,r,e)){fprintf(stderr,"drift fanout command %u/%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message);return false;}CHECK(r.committed_commands==commits);return true;}
void history(const merge_metrics& m,bool saved,bool checkpoints=true){const uint64_t graphs=saved?12:checkpoints?10:9,nodes=saved?140:checkpoints?120:109,edges=saved?128:checkpoints?110:100;
  CHECK(m.graphs_added==graphs&&m.add_calls==graphs&&m.add_successes==graphs&&!m.add_failures&&m.source_nodes==nodes&&m.source_edges==edges&&m.duplicate_nodes==(saved?103u:checkpoints?85u:77u)&&m.duplicate_edges==(saved?61u:43u)&&!m.fragment_calls);}
struct frozen_source: fitch_test::frozen{const node* addresses[10]{};explicit frozen_source(const graph& g):fitch_test::frozen{g}{for(uint64_t i=0;i<g.nodes.size()&&i<10;++i)addresses[i]=&g.nodes[i];}};
void frozen(const frozen_source& f,const graph& g){bool same=f.count==fitch_test::frozen::size(g)&&g.nodes.size()==10;for(uint64_t i=0;same&&i<10;++i)same=f.addresses[i]==&g.nodes[i];if(same)f.transfer(g,nullptr,same);CHECK(same&&f.live==g.memory->current()&&
  !memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes));}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,bool saved,bool checkpoints,error& e){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));history(p.common.merge,saved,checkpoints);CHECK(!retired.released.current_bytes);
  memory_budget scratch{16*mib},writer{8*mib};const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(wr::science(*g,literal(checkpoints),scratch,e,'h'));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(wr::science(*g,literal(checkpoints),scratch,e,'h')&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));}
void segment(const radius_spr_walk_report& a,const wt::step& b,unsigned lanes){const auto& p=b.pairs[b.chosen];CHECK(a.attempted&&a.score_known&&a.completed_steps==1&&a.accepted_steps==1&&a.neutral_commits==1&&a.initial_score==6&&a.score==6&&!a.ua_score&&
    a.pairs==b.count&&a.scored_pairs==b.scored&&a.invalid_pairs==b.invalid&&a.query_count==1+b.scored&&a.initial_rng_state==b.initial_rng&&a.final_rng_state==b.final_rng&&a.rng_draws==b.draws&&
    a.last.chosen_index==b.chosen&&a.last.src==p.src&&a.last.dst==p.dst&&a.last.lca==p.lca&&a.last.move.new_parent==b.move.new_parent&&a.node_slots==b.final_nodes&&a.edge_slots==b.final_edges&&
    !a.last.history_complete&&!a.last.history_attempted&&!a.last.history_completed&&a.last.main_history==(lanes>1?radius_spr_walk_main_history::commits_only:radius_spr_walk_main_history::all_trials));}
void physical(const larch3::resident_parallel_checkpoint_report& p,const truth& t){const auto& x=p.execution;CHECK(p.main_history==radius_spr_walk_main_history::commits_only&&p.attempted&&p.completed&&p.count==1&&p.attempted_levels==2&&p.completed_levels==2&&p.last_level==1&&p.last_row==0&&p.source_id==16&&
    x.scan_calls==2&&x.submitted==8&&x.succeeded==8&&x.workers_requested==4&&x.workers_used==4&&!x.failed&&!x.cancelled&&!x.refresh_attempted&&!x.refresh_completed&&!x.refresh_allocations&&!x.refresh_copy_bytes&&!x.refresh_remap_bytes);
  for(unsigned k=0;k<2;++k){const auto& l=p.level[k];const auto& r=l.rows[0];CHECK(l.attempted&&l.completed&&l.active_rows==1&&l.attempted_rows==1&&l.completed_rows==1&&l.execution.scan_calls==1&&l.execution.submitted==4&&l.execution.succeeded==4&&
      !l.execution.refresh_attempted&&r.attempted&&r.completed&&r.execution.scan_calls==1&&r.execution.submitted==4&&r.execution.succeeded==4&&!r.execution.refresh_completed);}
  const auto& s=p.last_scan.scan;CHECK(p.last_scan.journal_complete&&s.complete&&s.pairs==68&&s.scored_pairs==66&&s.invalid_pairs==2&&s.query_count==67&&s.initial_node_slots==t.walk.steps[1].initial_nodes&&s.initial_edge_slots==t.walk.steps[1].initial_edges&&!s.node_slots&&!s.edge_slots);
  for(unsigned i=0;i<4;++i){const auto& l=p.lanes[i];CHECK(l.initialized&&l.status==sampling_job_status::succeeded&&l.begin==17*i&&l.end==17*(i+1)&&l.scan.scored_pairs==t.walk_valid[i]&&l.scan.node_slots==11+t.walk_valid[i]&&l.scan.edge_slots==10+t.walk_growth[i]);}}
void scan_and_waves(const larch3::resident_fanout_scan_report& p,const larch3::resident_parallel_evaluation_report& w,const truth& t){const auto& n=p.native;const auto& s=n.scan;
  CHECK(p.attempted&&p.source_id==16&&n.journal_complete&&n.initialized_lanes==4&&n.active_lanes==4&&s.complete&&s.baseline_score==6&&!s.baseline_ua_score&&s.pairs==78&&s.invalid_pairs==4&&s.scored_pairs==74&&
    s.profitable_pairs==12&&s.ties==62&&!s.worse&&s.query_count==75&&s.ranked_moves==6&&s.initial_nodes==12&&s.initial_edges==11&&s.initial_node_slots==t.endpoint.slots&&s.initial_edge_slots==t.endpoint.edge_slots&&!s.node_slots&&!s.edge_slots&&p.batch.submitted==4&&p.batch.succeeded==4&&p.batch.workers_used==4);
  for(unsigned i=0;i<4;++i){const auto& l=p.lanes[i];CHECK(l.initialized&&l.begin==t.begin[i]&&l.end==t.end[i]&&l.status==sampling_job_status::succeeded&&l.scan.pairs==t.end[i]-t.begin[i]&&l.scan.scored_pairs==t.valid[i]&&
      l.scan.invalid_pairs==t.end[i]-t.begin[i]-t.valid[i]&&l.scan.initial_node_slots==12&&l.scan.initial_edge_slots==11&&l.scan.node_slots==12+t.valid[i]&&l.scan.edge_slots==11+t.growth[i]);}
  CHECK(w.lanes==4&&w.lane_reserved_bytes==80*mib&&w.attempted==2&&w.verified==2&&w.completed==2&&w.initialized_lanes==6&&w.submitted==6&&w.succeeded==6&&w.generated==6&&!w.queries&&!w.evaluated&&
    w.preparation_attempted==2&&w.preparation_completed==2&&w.preparation_submitted==6&&w.preparation_succeeded==6&&!w.preparation_failed&&w.last_count==2&&w.last_source_id==16&&w.last_batch.submitted==2&&w.last_batch.workers_used==2&&
    w.working.owners==4&&w.assigned.owners==4&&w.working.limit_bytes==16*mib&&w.assigned.limit_bytes==64*mib&&!w.working.current_bytes&&!w.assigned.current_bytes);
  for(unsigned i=0;i<2;++i){const auto& l=w.last[i];const auto& r=t.ranks[4+i];const auto& a=l.replay.assignment;CHECK(l.initialized&&l.rank==4+i&&l.source_id==16&&l.selected_count==6&&l.native_pairs==78&&
      l.replay.selected.candidate_index==r.candidate_index&&l.replay.selected.src==r.src&&l.replay.selected.dst==r.dst&&a.verified&&a.add_attempted&&a.added&&a.score==5&&!a.ua_score&&l.replay.rolled_back&&l.preparation.prepared&&l.prepared_add.added);}}
void wire(FILE*,const char*,unsigned);
void final_control(const char* path,const char* directory,unsigned lanes,uint64_t& legacy_index){truth t{};REQUIRE(t.initialize(lanes==1));memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);frozen_source original{*input};const auto p=policy(lanes);
    larch3::resident_merger_walk_fanout_report r{};REQUIRE(w.walk_merger_fanout(h,1979,16,1,p.drift.walk,p.drift.fanout,p.drift.fanout_radius,p.drift.materialization,r,e));CHECK(r.common.completed&&r.common.baseline_added==1&&r.common.endpoint_added==1&&r.fanout.alternatives_added==6&&r.common.status.nodes==24&&r.common.status.edges==57);
    history(r.common.merge,false,false);const auto& m=r.common.phase.jobs[0].working;const auto& walk=r.common.phase.jobs[0].search;
    CHECK(m.planned_additional_node_slots==(lanes>1?2u:392u)&&m.trial_committed==2&&m.trial_rolled_back==(lanes>1?0u:202u)&&m.node_slots==(lanes>1?12u:214u)&&m.edge_slots==(lanes>1?15u:658u)&&
      walk.last.move.new_parent==t.walk.steps[1].move.new_parent&&walk.last.main_history==(lanes>1?radius_spr_walk_main_history::commits_only:radius_spr_walk_main_history::all_trials)&&r.common.phase.jobs[0].compact.remap_bytes==(lanes>1?96u:1072u));
    if(lanes==1)legacy_index=m.working_index_bytes;else{CHECK(m.working_index_bytes<legacy_index&&r.common.phase.parallel_walk.main_history==radius_spr_walk_main_history::commits_only&&r.common.phase.parallel_walk.execution.refresh_remap_bytes==88);scan_and_waves(r.fanout.parallel_scan,r.fanout.materialization_waves,t);}
    frozen(original,*input);publish(w,h,held,directory,false,false,e);
  }CHECK(!main.current());}
void direct(const char* path,const char* directory,unsigned lanes,uint64_t& legacy_index){truth t{};REQUIRE(t.initialize(lanes==1));memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);frozen_source original{*input};const auto current=main.current(),reserved=w.reserved_bytes();const auto p=policy(lanes);
    larch3::resident_merger_walk_checkpoints_fanout_report r{};REQUIRE(w.walk_merger_checkpoints_fanout(h,1979,16,1,p.drift.walk,p.drift.fanout,p.drift.fanout_radius,p.drift.materialization,r,e));const auto& c=r.common;const auto& f=r.fanout;
    CHECK(c.completed&&c.baseline_added==1&&c.checkpoint_eligible==2&&c.checkpoint_added==2&&c.attempted_levels==2&&c.completed_levels==2&&f.completed&&f.ranked_moves==6&&f.alternatives_added==6&&
      !c.source_budget.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes);history(c.merge,false);
    for(unsigned k=0;k<2;++k){const auto& l=c.level[k];const auto& j=l.jobs[0];segment(j.segment,t.walk.steps[k],lanes);CHECK(l.attempted&&l.joined&&l.successful&&l.verified&&l.completed&&l.active_rows==1&&l.eligible==1&&l.added==1&&
        l.assignment.started&&l.assignment.submitted==1&&l.assignment.succeeded==1&&j.active&&j.eligible&&!j.ended&&j.id==16&&j.status==sampling_job_status::succeeded&&j.checkpoint.verified&&j.checkpoint.added&&
        j.checkpoint.nodes==11+k&&j.checkpoint.edges==10+k&&j.checkpoint.score==6&&!j.checkpoint.ua_score&&j.checkpoint.mutations==6);
      if(lanes>1)CHECK(!l.search.started&&!l.search.submitted);else CHECK(l.search.started&&l.search.submitted==1&&l.search.succeeded==1);}
    const auto& a=c.final[0];CHECK(a.id==16&&a.initialized&&a.score_known&&!a.stopped&&a.accepted_steps==2&&a.checkpoint_added==2&&a.rng_state==t.walk.final_rng&&a.score==6&&!a.ua_score);
    const auto& m=c.phase.jobs[0].working;CHECK(m.planned_additional_node_slots==(lanes>1?2u:392u)&&m.trial_committed==2&&m.trial_rolled_back==(lanes>1?0u:202u)&&m.node_slots==(lanes>1?12u:214u)&&m.edge_slots==(lanes>1?15u:658u)&&f.jobs[0].depth_known&&f.jobs[0].endpoint_depth==3&&f.jobs[0].effective_radius==6&&f.jobs[0].search.pairs==78&&f.jobs[0].search.scored_pairs==74);
    CHECK(c.phase.jobs[0].compact.remap_bytes==(lanes>1?96u:1072u));if(lanes==1)legacy_index=m.working_index_bytes;else CHECK(m.working_index_bytes<legacy_index);
    for(unsigned k=0;k<6;++k){const auto& a=f.rank[k].jobs[0];CHECK(a.eligible&&a.rolled_back&&a.selected.candidate_index==ids[k]&&a.selected.src==src[k]&&a.selected.dst==t.ranks[k].dst&&a.assignment.verified&&a.assignment.added&&a.assignment.score==5&&!a.assignment.ua_score&&a.assignment.nodes==(k==2?12u:13u));}
    if(lanes>1){physical(f.checkpoint_walk,t);scan_and_waves(f.parallel_scan,f.materialization_waves,t);CHECK(!c.phase.search.started&&!c.phase.parallel_walk.attempted);}else CHECK(!f.checkpoint_walk.attempted&&!f.parallel_scan.attempted&&!f.materialization_waves.attempted);
    frozen(original,*input);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16);FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_walk_checkpoints_fanout_response(out,"copied",r));wire(out,"merger_walk_checkpoints_fanout",lanes);fclose(out);
    publish(w,h,held,directory,false,true,e);out=tmpfile();REQUIRE(out&&larch3::write_merger_walk_checkpoints_fanout_response(out,"retired",r));wire(out,"merger_walk_checkpoints_fanout",lanes);fclose(out);
  }CHECK(!main.current());}
void saved(const char* path,const char* directory){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);frozen_source original{*input};const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend frontend{parse};larch3::resident_merger_optimize_status_report copied{};
    for(unsigned iteration=0;iteration<2;++iteration){FILE* out=tmpfile();REQUIRE(out);const auto* command=iteration?"merger_optimize_step(builder,1);":
        "merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum_uniform,33554432,33554432),rounds(3,1,1,128,0,execution(1,1,0,0,scoring(0,1,16777216))),drift(uniform,checkpoints,2,0,0,1000,1000000,1,fanout(6,4,4194304,16777216)));";
      REQUIRE(submit(frontend,w,command,out,e));char line[65536]{};REQUIRE(find(out,iteration?"merger_optimize_step":"merger_optimize_drift_begin",line));CHECK(number(line,"first_iteration",iteration)&&number(line,"completed",1));
      if(iteration){wire(out,"optimizer_drift_summary",4);REQUIRE(find(out,"optimizer_drift_summary",line));CHECK(number(line,"attempted_drifts",1)&&number(line,"escapes",1)&&number(line,"drift_baseline_added",1)&&number(line,"drift_endpoint_added",0)&&number(line,"drift_checkpoint_added",2)&&number(line,"drift_alternatives_added",6)&&number(line,"drift_public_add_attempts",9)&&number(line,"public_add_attempts",10));}fclose(out);
      REQUIRE(w.inspect_merger_automatic(h,copied,e));const auto& s=copied.state;const auto& p=s.progress;CHECK(copied.ready&&copied.usable&&!copied.stale&&s.start==12&&s.count==1&&s.operation.drift.every_step&&s.operation.drift.walk.max_steps==2&&s.operation.drift.materialization.lanes==4&&
        p.next_iteration==iteration+1&&!p.terminal&&!p.failed&&p.pending_resume==bool(iteration)&&p.public_add_attempts==(iteration?11u:1u)&&p.best_observed_objective==6&&!p.idle_iterations);
      out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_status(builder);",out,e,0));REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"ready",1)&&number(line,"usable",1));fclose(out);
      frozen(original,*input);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16);}
    publish(w,h,held,directory,true,true,e);FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_status_response(out,"retired",copied));char line[65536]{};REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"ready",1)&&number(line,"count",1));fclose(out);
  }CHECK(!main.current()&&!parse.current());}
void wire(FILE* out,const char* tag,unsigned lanes){char line[65536]{};REQUIRE(find(out,tag,line));if(lanes==1){CHECK(!strstr(line,"checkpoint_parallel_")&&!strstr(line,"fanout_parallel_scan_")&&!strstr(line,"fanout_materialization_"));return;}
  CHECK(number(line,"checkpoint_parallel_main_history",1)&&number(line,"checkpoint_parallel_attempted",1)&&number(line,"checkpoint_parallel_completed",1)&&number(line,"checkpoint_parallel_count",1)&&number(line,"checkpoint_parallel_attempted_levels",2)&&number(line,"checkpoint_parallel_completed_levels",2)&&
    number(line,"checkpoint_parallel_last_level",1)&&number(line,"checkpoint_parallel_last_row",0)&&number(line,"checkpoint_parallel_source_id",16)&&number(line,"checkpoint_parallel_lanes",4)&&number(line,"checkpoint_parallel_scan_calls",2)&&number(line,"checkpoint_parallel_submitted",8)&&
    number(line,"checkpoint_parallel_succeeded",8)&&number(line,"checkpoint_parallel_failed",0)&&number(line,"checkpoint_parallel_cancelled",0)&&number(line,"checkpoint_parallel_workers_requested",4)&&number(line,"checkpoint_parallel_workers_used",4)&&
    number(line,"checkpoint_parallel_scan_pairs",68)&&number(line,"checkpoint_parallel_scan_scored_pairs",66)&&number(line,"checkpoint_parallel_scan_query_count",67)&&number(line,"checkpoint_parallel_scan_initial_node_slots",11)&&number(line,"checkpoint_parallel_scan_initial_edge_slots",12)&&!strstr(line,"checkpoint_parallel_scan_batch_"));
  for(unsigned k=0;k<2;++k){char key[128]{};snprintf(key,sizeof key,"checkpoint_parallel_level%u_scan_calls",k);CHECK(number(line,key,1));snprintf(key,sizeof key,"checkpoint_parallel_level%u_submitted",k);CHECK(number(line,key,4));
    snprintf(key,sizeof key,"checkpoint_parallel_level%u_row0_submitted",k);CHECK(number(line,key,4));snprintf(key,sizeof key,"checkpoint_parallel_level%u_row0_succeeded",k);CHECK(number(line,key,4));}
  CHECK(number(line,"fanout_parallel_scan_pairs",78)&&number(line,"fanout_parallel_scan_scored_pairs",74)&&number(line,"fanout_parallel_scan_query_count",75)&&number(line,"fanout_parallel_scan_batch_submitted",4)&&
    number(line,"fanout_materialization_generated",6)&&number(line,"fanout_materialization_completed",2)&&number(line,"fanout_materialization_preparation_succeeded",6)&&number(line,"fanout_materialization_working_owners",4)&&
    number(line,"fanout_materialization_output_owners",4)&&number(line,"fanout_materialization_working_current_bytes",0)&&number(line,"fanout_materialization_output_current_bytes",0)&&number(line,"fanout_materialization_lane0_candidate_index",50)&&number(line,"fanout_materialization_lane1_candidate_index",48));}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-resident-commits-only-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(seed(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  uint64_t final_index{},checkpoint_index{};final_control(path,directory,1,final_index);final_control(path,directory,4,final_index);direct(path,directory,1,checkpoint_index);direct(path,directory,4,checkpoint_index);saved(path,directory);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("resident commits-only banks retain exact final/checkpoint diversity, RNG, ordered payload and source-free owners while shrinking actual MAIN history and plans");return failures?1:0;}
