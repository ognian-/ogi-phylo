#include "weighted_refresh_fixture.hpp"
#include "minimum_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wr=weighted_radii_test;namespace wt=radius_walk_test;namespace wb=weighted_best_test;
namespace fc=final_context_test;namespace rf=weighted_refresh_test;namespace mt=minimum_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"weighted selected preparation science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model star(unsigned families=0){fc::model m{};m.nodes=10+2*families;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=8+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,0,root,0,-0.0f);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,2+i,clade++,float(i+2));}
    fc::add(m,graft,2+2*color,0,1);fc::add(m,graft,3+2*color,1,1);}return m;}
wt::model initial(){const auto source=star();wt::model m{};m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;
    for(unsigned s=0;s<3;++s)m.nodes[n].bases[s]=source.state[n][s];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;
    m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return m;}
uint64_t partitions(const wt::model& m,wb::partition* out){uint64_t masks[wt::capacity]{},order[wt::capacity]{m.root},size=1,count{};
  for(uint64_t i=0;i<size;++i)for(uint64_t c=0;c<m.nodes[order[i]].degree;++c)order[size++]=m.nodes[order[i]].children[c];
  for(uint64_t i=size;i--;){const auto n=order[i];const auto& node=m.nodes[n];if(node.kind==node_kind::leaf)masks[n]=uint64_t{1}<<(n-2);
    else for(uint64_t c=0;c<node.degree;++c)masks[n]|=masks[node.children[c]];
    if(n==m.root||node.kind!=node_kind::inner)continue;auto& p=out[count++];p.degree=node.degree;
    for(uint64_t c=0;c<node.degree;++c)p.parts[c]=masks[node.children[c]];
    for(uint64_t a=1;a<p.degree;++a)for(uint64_t b=a;b&&p.parts[b]<p.parts[b-1];--b){const auto v=p.parts[b];p.parts[b]=p.parts[b-1];p.parts[b-1]=v;}}
  return count;}
uint64_t novelty(const wt::model& before,const wt::model& after){wb::partition a[16]{},b[16]{};const auto na=partitions(before,a),nb=partitions(after,b);uint64_t novel{};
  for(uint64_t i=0;i<nb;++i){bool found{};for(uint64_t j=0;j<na;++j)found|=wb::equal(b[i],a[j]);novel+=!found;}return novel;}
fc::model contexts(bool final=false){fc::model m{};m.nodes=final?17:15;m.state[1][0]=1;m.state[2][0]=2;
  m.state[3][0]=m.state[4][0]=m.state[6][0]=1;m.state[5][0]=2;
  for(unsigned i=0;i<8;++i){m.name[7+i]=uint8_t('a'+i);m.state[7+i][0]=i<5?1:2;}
  fc::add(m,0,1,0,-0.0f);fc::add(m,0,2,0,-0.0f);
  fc::add(m,1,3,0,17);fc::add(m,1,10,1,31);fc::add(m,1,11,2,32);fc::add(m,1,5,3,33);
  fc::add(m,2,3,0,17);fc::add(m,2,6,1,34);fc::add(m,2,12,2,35);fc::add(m,2,13,3,36);fc::add(m,2,14,4,37);
  fc::add(m,3,4,0,19);fc::add(m,3,9,1,18);fc::add(m,4,7,0,20);fc::add(m,4,8,1,21);
  fc::add(m,5,12,0,38);fc::add(m,5,13,1,39);fc::add(m,5,14,2,40);fc::add(m,6,10,0,41);fc::add(m,6,11,1,42);
  if(final){m.state[15][0]=m.state[16][0]=1;fc::add(m,1,15,0,17);fc::add(m,2,15,0,17);
    fc::add(m,15,16,0,1);fc::add(m,15,8,1,1);fc::add(m,16,7,0,1);fc::add(m,16,9,1,1);}return m;}
fc::model context_tree(bool g){const auto all=contexts();fc::model out{};uint64_t map[17]{};bool keep[17]{};
  for(uint64_t n=0;n<15;++n){keep[n]=n!=uint64_t(g?1:2)&&n!=uint64_t(g?5:6);if(!keep[n])continue;const auto at=out.nodes++;map[n]=at;out.name[at]=all.name[n];
    for(unsigned s=0;s<3;++s)out.state[at][s]=all.state[n][s];}
  for(uint64_t e=0;e<all.edges;++e){const auto& a=all.arcs[e];if(keep[a.parent]&&keep[a.child])fc::add(out,map[a.parent],map[a.child],a.clade,a.weight);}return out;}
wt::model tree(const fc::model& in){wt::model out{};out.slots=out.count=out.source_nodes=in.nodes;out.edge_slots=in.edges;
  for(uint64_t n=0;n<in.nodes;++n){out.active[n]=n;out.nodes[n].active=true;out.nodes[n].kind=!n?node_kind::ua:in.name[n]?node_kind::leaf:node_kind::inner;
    for(unsigned s=0;s<3;++s)out.nodes[n].bases[s]=in.state[n][s];}
  for(uint64_t e=0;e<in.edges;++e){const auto& a=in.arcs[e];out.edges[e]={a.parent,a.child,a.weight,true};out.nodes[a.child].parent=a.parent;out.nodes[a.child].incoming=e;
    out.nodes[a.parent].children[out.nodes[a.parent].degree++]=a.child;}return out;}
fc::model ragged(bool final=false){fc::model m{};m.nodes=final?14:12;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  m.state[11][0]=1;fc::add(m,0,10,0,-0.0f);fc::add(m,10,2,0,2);fc::add(m,10,3,1,3);fc::add(m,10,11,2,1);
  for(unsigned i=4;i<8;++i)fc::add(m,10,2+i,i-1,float(i+2));fc::add(m,11,4,0,1);fc::add(m,11,5,1,1);
  if(final){m.state[13][0]=2;fc::add(m,0,12,0,-0.0f);fc::add(m,12,2,0,2);fc::add(m,12,3,1,3);fc::add(m,12,11,2,1);fc::add(m,12,13,3,1);
    fc::add(m,12,8,4,8);fc::add(m,12,9,5,9);fc::add(m,13,6,0,1);fc::add(m,13,7,1,1);}return m;}
uint64_t named_partitions(const rf::named_tree& in,wb::partition* out){const auto& t=in.tree;uint64_t order[wt::capacity]{t.root},size=1,masks[wt::capacity]{},count{};
  for(uint64_t i=0;i<size;++i)for(uint64_t c=0;c<t.nodes[order[i]].degree;++c)order[size++]=t.nodes[order[i]].children[c];
  for(uint64_t i=size;i--;){const auto n=order[i];const auto& node=t.nodes[n];if(in.names[n])masks[n]=uint64_t{1}<<(in.names[n]-'a');else for(uint64_t c=0;c<node.degree;++c)masks[n]|=masks[node.children[c]];
    if(n==t.root||node.kind!=node_kind::inner)continue;auto& p=out[count++];p.degree=node.degree;for(uint64_t c=0;c<node.degree;++c)p.parts[c]=masks[node.children[c]];
    for(uint64_t a=1;a<p.degree;++a)for(uint64_t b=a;b&&p.parts[b]<p.parts[b-1];--b){const auto x=p.parts[b];p.parts[b]=p.parts[b-1];p.parts[b-1]=x;}}return count;}
void ragged_costs(){rf::named_tree base{},paired{};base.tree=initial();for(unsigned i=0;i<8;++i)base.names[2+i]=uint8_t('a'+i);auto raw=base;raw.tree.apply(4,5);REQUIRE(rf::canonical_fitch(raw,paired));
  wb::partition prefix[32]{};const auto first=named_partitions(base,prefix),total=first+named_partitions(paired,prefix+first);constexpr uint64_t star_ids[]{16,23,32},pair_ids[]{27,35,45};
  for(unsigned pair=0;pair<2;++pair){const auto in=pair?paired:base;uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(in.tree.score(score,ua,assigned));wt::pair moves[wt::pair_capacity]{};size_t size{};
    REQUIRE(in.tree.enumerate(2,moves,size));uint64_t kept{};for(uint64_t i=0;i<size;++i)if(moves[i].valid&&moves[i].score<score){if(kept==3)break;
      CHECK(i==(pair?pair_ids[kept]:star_ids[kept])&&moves[i].score+1==score&&!moves[i].ua);auto changed=in;changed.tree.apply(moves[i].src,moves[i].dst);wb::partition parts[16]{};const auto n=named_partitions(changed,parts);uint64_t novel{};
      for(uint64_t p=0;p<n;++p){bool found{};for(uint64_t q=0;q<total;++q)found|=wb::equal(parts[p],prefix[q]);novel+=!found;}
      CHECK(novel==(pair||kept==2?2u:0u)&&3*(int64_t(moves[i].score)-int64_t(score))+int64_t(novel)==(pair||kept==2?-1:-3));++kept;}CHECK(kept==3);}}
constexpr uint64_t ids[]{16,23,32,39,48,55};
void literals(){ragged_costs();const auto base=initial();uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(base.score(score,ua,assigned));CHECK(score==6&&!ua);
  wt::pair pairs[wt::pair_capacity]{};size_t count{};REQUIRE(base.enumerate(2,pairs,count));uint64_t selected{};
  for(uint64_t i=0;i<count;++i)if(pairs[i].valid&&pairs[i].score<score){REQUIRE(selected<6);auto moved=base;moved.apply(pairs[i].src,pairs[i].dst);const auto novel=novelty(base,moved);
    CHECK(i==ids[selected]&&pairs[i].src==4+selected&&pairs[i].dst==(selected%2?3+selected:5+selected)&&pairs[i].score==5&&!pairs[i].ua&&novel==2&&3*(int64_t(pairs[i].score)-int64_t(score))+int64_t(novel)==-1);++selected;}
  CHECK(count==56&&selected==6);for(unsigned g=0;g<2;++g){const auto source=context_tree(g);const auto model=tree(source);REQUIRE(model.score(score,ua,assigned));CHECK(score==2+g&&ua==1);
    for(uint64_t n=0;n<source.nodes;++n)for(unsigned p=0;p<3;++p)CHECK(assigned[n][p]==source.state[n][p]);auto fragment=wb::proper();fragment.nodes[0].bases[0]=g?2:1;wb::prediction prediction{};
    REQUIRE(wb::predict(fragment,2,1,-1,0,false,false,prediction));CHECK(prediction.baseline==g&&prediction.ua==g&&prediction.evaluated==4&&prediction.negative==4&&prediction.best[0].index==2&&prediction.best[0].novelty==2&&prediction.best[0].cost==-2);}
  const fc::model outputs[]{star(3),contexts(true),ragged(true)};constexpr uint64_t nodes[]{16,17,14},edges[]{39,26,28},mutations[]{21,6,15};
  for(unsigned i=0;i<3;++i){uint64_t m{};for(uint64_t e=0;e<outputs[i].edges;++e)for(unsigned p=0;p<3;++p)m+=outputs[i].state[outputs[i].arcs[e].parent][p]!=outputs[i].state[outputs[i].arcs[e].child][p];
    CHECK(outputs[i].nodes==nodes[i]&&outputs[i].edges==edges[i]&&m==mutations[i]);}}
struct inventory{larch3::object_handle h[16]{};size_t count{};void add(larch3::object_handle v){h[count++]=v;}};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool load(larch3::workspace& w,const char* name,const char* path,inventory& held,larch3::object_handle& out,error& e){if(!w.load(name,path,out,e))return false;held.add(out);return true;}
bool fill(larch3::workspace& w,const char* path,inventory& held,error& e){while(held.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(held.count));larch3::object_handle out{};
  if(!load(w,name,path,held,out,e))return false;}return w.object_count()==16;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{},oracle{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_prepared_publish_report published{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e)||!w.publish_merger_prepared("oracle",h,oracle,published,e))return false;held.add(oracle);return fill(w,path,held,e);}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
larch3::automatic_round_options policy(unsigned lanes){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;
  p.sampling_policy=minimum_sampling_policy::full_minimum_trees;p.selection.switch_after=__UINT64_MAX__;p.selection.radius=2;p.selection.pair_cap=64;p.radii.max_stages=1;p.explicit_scan_lanes=p.explicit_scoring=true;
  auto& s=p.radii.scoring;s.parsimony_coefficient=3;s.novelty_coefficient=1;s.delta_ceiling=-1;s.max_moves=6;s.query_bytes=16*mib;s.scan_lanes=1;s.evaluation_lanes=lanes;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;return p;}
void closed(const larch3::resident_merger_auto_best_report& d,uint64_t count){const auto& c=d.common;CHECK(!c.controller.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&
  !d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes&&!d.selected_waves.working.current_bytes&&!d.selected_waves.assigned.current_bytes);
  for(uint64_t row=0;row<count;++row)CHECK(!c.working[row].current_bytes&&!c.assigned[row].current_bytes&&!c.extracted[row].current_bytes&&!d.query[row].current_bytes);}
void selected_phase(const larch3::resident_merger_auto_best_report& d,unsigned lanes,uint64_t eval_calls,uint64_t eval_jobs,uint64_t selected_calls,uint64_t selected_jobs,uint64_t last_count){
  const auto& eval=d.evaluation_waves;const auto& selected=d.selected_waves;CHECK(d.evaluation_complete&&eval.lanes==lanes&&eval.attempted==eval_calls&&eval.verified==eval_calls&&eval.completed==eval_calls&&
    eval.generated==eval_jobs&&eval.submitted==eval_jobs&&eval.succeeded==eval_jobs&&eval.queries==eval_jobs&&eval.evaluated==eval_jobs&&!eval.preparation_attempted&&!eval.failed&&!eval.cancelled&&
    eval.working.owners==lanes&&eval.assigned.owners==lanes&&eval.lane_reserved_bytes==lanes*20*mib&&eval.working.limit_bytes==lanes*4*mib&&eval.assigned.limit_bytes==lanes*16*mib);
  CHECK(selected.lanes==lanes&&!selected.lane_reserved_bytes&&!selected.working.owners&&!selected.assigned.owners&&!selected.working.limit_bytes&&!selected.assigned.limit_bytes&&
    !selected.working.allocations&&!selected.assigned.allocations&&!selected.working.tracked_copy_bytes&&!selected.assigned.tracked_copy_bytes&&selected.attempted==selected_calls&&
    selected.verified==selected_calls&&selected.completed==selected_calls&&selected.generated==selected_jobs&&selected.submitted==selected_jobs&&selected.succeeded==selected_jobs&&
    selected.initialized_lanes==selected_jobs&&!selected.failed&&!selected.cancelled&&!selected.queries&&!selected.evaluated&&selected.preparation_attempted==selected_calls&&
    selected.preparation_completed==selected_calls&&selected.preparation_submitted==selected_jobs&&selected.preparation_succeeded==selected_jobs&&!selected.preparation_failed&&!selected.preparation_cancelled&&
    selected.last_count==last_count&&selected.last_batch.started&&selected.last_batch.succeeded==last_count&&selected.last_preparation_batch.started&&selected.last_preparation_batch.succeeded==last_count);
  for(uint64_t i=0;i<eval.last_count;++i){const auto& lane=eval.last[i];CHECK(!lane.selected_count&&lane.term.complete&&!lane.replay.assignment.add_attempted&&!lane.replay.assignment.added&&
      !lane.preparation.attempted&&!lane.prepared_add.attempted&&!lane.prepared_fragment.attempted);}
  for(uint64_t i=0;i<last_count;++i){const auto& lane=selected.last[i];const auto& p=lane.preparation;CHECK(lane.initialized&&lane.replay.begun&&lane.replay.rolled_back&&lane.replay.assignment.verified&&
      lane.replay.assignment.add_attempted&&lane.replay.assignment.added&&!lane.term.attempted&&lane.selected_count&&lane.rank<lane.selected_count&&lane.preparation_status==merge_preparation_status::succeeded&&
      p.attempted&&p.prepared&&p.scope==merge_preparation_scope::structural&&p.problem==errc::none&&p.structural_nodes==p.source_nodes&&p.structural_clade_edges==p.source_edges&&
      p.structural_partition_entries==p.source_edges+p.structural_names&&!p.structural_generated_names&&p.budget_current_bytes&&p.budget_peak_bytes<=4*mib);}
  for(uint64_t i=last_count;i<4;++i)CHECK(!selected.last[i].initialized&&!selected.last[i].preparation.attempted&&!selected.last[i].prepared_add.attempted&&!selected.last[i].prepared_fragment.attempted);}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const fc::model& expected,error& e){for(size_t i=0;i<held.count;++i)REQUIRE(w.drop_graph(held.h[i],e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));
  CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(wr::science(*g,expected,scratch,e,'h'));
  static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&
    w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(wr::science(*g,expected,scratch,e,'h')&&w.object_count()==1&&!writer.current()&&!scratch.current()&&
      encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);if(!p)return false;p+=strlen(needle);char* end{};
  const auto n=strtoull(p,&end,10);return end>p&&n==expected&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[65536]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e){larch3::dispatch_result d{};return f.begin(text(command),e)&&f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,out,d,e)&&d.committed_commands==1;}
void whole(const char* path,const char* directory,unsigned lanes,uint64_t& serial_reservation){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,1,policy(lanes),n,e));const auto& d=n.last.last;const auto& c=d.common;
    CHECK(n.completed&&n.baseline_added==1&&n.alternatives_added==6&&n.public_add_attempts==7&&n.observed_pre_iteration_objective==6&&n.status.nodes==16&&n.status.edges==39&&d.evaluated[0]==6&&
      d.negative[0]==6&&d.selected_count[0]==6&&d.queries==6&&d.evaluation_batches_completed==(lanes==1?6u:2u)&&c.replay_batches_completed==(lanes==1?6u:2u)&&c.last.rank==5&&c.last.jobs[0].assignment.added&&
      n.merge.graphs_added==8&&n.merge.source_nodes==86&&n.merge.source_edges==78&&n.merge.duplicate_nodes==63&&n.merge.duplicate_edges==39);
    for(unsigned k=0;k<6;++k){const auto& r=d.selected[0][k];CHECK(r.move.candidate_index==ids[k]&&r.move.score==5&&!r.move.ua_score&&r.parsimony_delta==-1&&r.novel_partitions==2&&r.cost==-1);}
    const uint64_t trials=lanes==1?68:56;CHECK(c.phase.jobs[0].working.trial_started==trials&&c.phase.jobs[0].working.trial_rolled_back==trials&&!c.phase.jobs[0].working.trial_committed&&
      c.phase.jobs[0].working.node_slots==10+trials&&c.phase.jobs[0].working.edge_slots==9+3*trials&&!n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes);
    if(lanes==1){serial_reservation=n.reserved_bytes;CHECK(!d.selected_waves.lanes&&!d.selected_waves.attempted&&!d.evaluation_waves.lanes);}
    else{selected_phase(d,4,2,6,2,6,2);CHECK(n.reserved_bytes==serial_reservation+80*mib&&d.evaluation_last.rank==5&&d.evaluation_last.jobs[0].selected.candidate_index==55&&d.cost_last[0].complete&&d.cost_last[0].cost==-1);
      for(unsigned i=0;i<2;++i){const auto& lane=d.selected_waves.last[i];const auto& p=lane.preparation;CHECK(lane.row==0&&lane.source_id==12&&!lane.generation&&lane.rank==4+i&&lane.selected_count==6&&
        lane.native_pairs==56&&lane.replay.selected.candidate_index==ids[4+i]&&lane.replay.assignment.score==5&&!lane.replay.assignment.ua_score&&p.kind==merge_preparation_kind::complete&&
        p.source_nodes==11&&p.source_edges==10&&p.structural_names==8&&!p.boundary_entries&&lane.prepared_add.structural&&lane.prepared_add.added&&!lane.prepared_fragment.attempted);}}
    closed(d,1);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,star(3),e);
    if(lanes>1){FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_response(out,"copied",n));char line[65536]{};REQUIRE(find(out,"merger_optimize",line));
      CHECK(number(line,"last_candidate_wave_generated",6)&&number(line,"last_candidate_wave_queries",6)&&number(line,"last_selected_wave_generated",6)&&
        number(line,"last_selected_wave_preparation_succeeded",6)&&number(line,"last_selected_wave_completed",2));fclose(out);}
  }CHECK(!main.current());}
void proper(const char* cpath,const char* gpath,const char* directory){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::object_handle source[2]{},assigned[2]{};larch3::merger_handle h{};REQUIRE(load(w,"C",cpath,held,source[0],e)&&load(w,"G",gpath,held,source[1],e));
    larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report add{};REQUIRE(w.begin_merger("builder",source[0],h,begin,e)&&w.add_merger(h,source[1],add,e));
    for(unsigned i=0;i<2;++i){char rawname[24]{},name[24]{};snprintf(rawname,sizeof rawname,"raw%u",i);snprintf(name,sizeof name,"assigned%u",i);larch3::object_handle raw{},out[4]{};
      REQUIRE(w.sample(rawname,source[i],1979,12+i,raw,e));held.add(raw);const larch3::resident_fitch_request request{raw,name};larch3::resident_fitch_report report{};REQUIRE(w.fitch_trees(&request,1,out,report,e));assigned[i]=out[0];held.add(assigned[i]);
      const auto* original=w.graph_view(raw,e);const auto* ready=w.graph_view(assigned[i],e);REQUIRE(original&&ready);uint64_t score{},ua{};
      CHECK(wr::science(*original,context_tree(i),scratch,e,'h')&&fitch_test::exact(*original,*ready,score,ua,e)&&score==2+i&&ua==1&&fitch_test::base(*ready,1,1)==int32_t(1+i));}
    REQUIRE(fill(w,cpath,held,e));const auto* ctree=w.graph_view(assigned[0],e);const auto* gtree=w.graph_view(assigned[1],e);REQUIRE(ctree&&gtree);fitch_test::frozen frozen_c{*ctree},frozen_g{*gtree};
    const auto current=main.current(),reserved=w.reserved_bytes();const larch3::automatic_clade_options selection{.iteration=1,.switch_after=1,.min_leaves=3,.max_leaves=3,.selection_seed=1979,.radius=2,.pair_cap=32};
    larch3::weighted_collect_options p{.parsimony_coefficient=1,.novelty_coefficient=-1,.delta_ceiling=0,.max_moves=1,.query_bytes=16*mib};p.scan_lanes=1;p.evaluation_lanes=3;p.evaluation_work_bytes=4*mib;p.evaluation_output_bytes=16*mib;
    larch3::resident_merger_auto_best_report d{};REQUIRE(w.collect_merger_auto_best(h,assigned,2,12,selection,p,d,e));const auto& c=d.common;selected_phase(d,3,3,8,1,2,2);
    CHECK(c.baseline_added==2&&c.alternatives_added==2&&c.fragment_baselines_added==2&&c.fragment_alternatives_added==2&&c.replay_batches_completed==1&&c.status.nodes==17&&c.status.edges==26&&
      c.merge.graphs_added==2&&c.merge.source_nodes==26&&c.merge.source_edges==24&&c.merge.fragment_calls==4&&c.merge.fragment_context_attachments==8&&c.merge.duplicate_nodes==28&&c.merge.duplicate_edges==22);
    for(unsigned row=0;row<2;++row){const auto& lane=d.selected_waves.last[row];const auto& prep=lane.preparation;const auto& a=lane.prepared_fragment;CHECK(c.rows[row].proper&&c.rows[row].boundary_entries==1&&
      c.baseline_score[row].score==row&&c.baseline_score[row].ua_score==row&&d.evaluated[row]==4&&d.negative[row]==4&&d.selected_count[row]==1&&d.selected[row][0].move.candidate_index==2&&d.selected[row][0].cost==-2&&
      lane.row==row&&lane.source_id==12+row&&!lane.generation&&!lane.rank&&lane.selected_count==1&&lane.native_pairs==8&&lane.replay.selected.candidate_index==2&&lane.replay.assignment.score==row&&lane.replay.assignment.ua_score==row&&
      prep.kind==merge_preparation_kind::anchored_tree&&prep.source_nodes==6&&prep.source_edges==5&&prep.structural_names==3&&prep.boundary_entries==1&&a.attached&&a.local_staged&&a.structural_nodes==5&&
      a.work.internal_edges==4&&a.work.context_attachments==2&&!lane.prepared_add.attempted);}
    CHECK(d.evaluation_waves.last_count==2&&d.evaluation_waves.last[0].row==1&&d.evaluation_waves.last[0].replay.selected.candidate_index==6&&
      d.evaluation_waves.last[1].replay.selected.candidate_index==7&&d.evaluation_last.rank==7&&d.cost_last[1].complete&&d.cost_last[1].cost==-2);
    closed(d,2);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen_c,*ctree)&&unchanged(frozen_g,*gtree));publish(w,h,held,directory,contexts(true),e);
  }CHECK(!main.current()&&!scratch.current());}
void counted_script(const char* path,const char* directory){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);CHECK(wr::science(*source,ragged(),scratch,e,'h'));
    mt::worlds worlds{};REQUIRE(worlds.enumerate(*source));CHECK(worlds.count==2);constexpr uint64_t scores[]{5,5,6,5};for(unsigned row=0;row<4;++row){mt::tree sampled{};REQUIRE(mt::oracle(*source,worlds,1979,12+row,sampled,false));CHECK(sampled.cost==scores[row]);}
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};FILE* out=tmpfile();REQUIRE(out&&submit(f,w,
      "merger_optimize(builder,1979,12,4,sampling(all_local,33554432,33554432),rounds(1,4,1,128,1,execution(1,4,4194304,16777216,scoring(3,1,16777216))));",out,e));char line[65536]{};REQUIRE(find(out,"merger_optimize",line));
    CHECK(number(line,"count",4)&&number(line,"baseline_added",4)&&number(line,"alternatives_added",4)&&number(line,"cumulative_graphs_added",9)&&number(line,"cumulative_source_nodes",102)&&number(line,"cumulative_source_edges",101)&&
      number(line,"cumulative_duplicate_nodes",80)&&number(line,"cumulative_duplicate_edges",73)&&number(line,"last_candidate_wave_generated",12)&&number(line,"last_candidate_wave_queries",12)&&number(line,"last_candidate_wave_completed",3)&&
      number(line,"last_selected_wave_generated",4)&&number(line,"last_selected_wave_completed",1)&&number(line,"last_selected_wave_preparation_succeeded",4)&&number(line,"last_selected_wave_count",4)&&
      number(line,"last_candidate_wave_working_owners",4)&&number(line,"last_candidate_wave_output_owners",4)&&number(line,"last_candidate_wave_working_current_bytes",0)&&number(line,"last_candidate_wave_output_current_bytes",0));
    constexpr uint64_t indices[]{27,27,16,27};for(unsigned row=0;row<4;++row){char key[128]{};const auto field=[&](const char* suffix,uint64_t n){snprintf(key,sizeof key,"last_selected_wave_lane%u_%s",row,suffix);return number(line,key,n);};
      CHECK(field("row",row)&&field("source_id",12+row)&&field("generation",0)&&field("rank",0)&&field("selected_count",1)&&field("candidate_index",indices[row])&&field("assigned_score",scores[row]-1)&&field("prepared",1)&&field("added",1));}
    CHECK(number(line,"last_candidate_wave_lane0_row",2)&&number(line,"last_candidate_wave_lane0_candidate_index",32)&&number(line,"last_candidate_wave_lane3_row",3)&&number(line,"last_candidate_wave_lane3_candidate_index",45));
    REQUIRE(find(out,"merger_optimize_stage",line));CHECK(number(line,"evaluated",12)&&number(line,"negative",12)&&number(line,"selected",4)&&number(line,"evaluation_batches",3)&&number(line,"import_batches",1));fclose(out);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,ragged(true),e);
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-weighted-preparation-XXXXXX";if(!mkdtemp(directory))return 1;char paths[4][512]{};
  for(unsigned i=0;i<4;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const auto value=i==0?star():i==1?context_tree(false):i==2?context_tree(true):ragged();if(!fc::emit(value,g,{.memory=&memory},e)||!save_native(g,paths[i],writer,e))return 1;}
  uint64_t serial_reservation{};whole(paths[0],directory,1,serial_reservation);whole(paths[0],directory,4,serial_reservation);proper(paths[1],paths[2],directory);counted_script(paths[3],directory);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("weighted selected packets preserve frozen evaluation, exact whole/proper costs and payloads while reusing one budget bank");return failures?1:0;}
