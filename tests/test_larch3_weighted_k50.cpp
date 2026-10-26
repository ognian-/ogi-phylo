#include "weighted_radii_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wr=weighted_radii_test;namespace wt=radius_walk_test;namespace wb=weighted_best_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"weighted K50 science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
// Each imported directed color-pair move has score5. Its reverse has the
// same payload but remains a separate physical occurrence and recipe.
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
constexpr uint64_t indices[]{16,23,32,39,48,55},sources[]{4,5,6,7,8,9},destinations[]{5,4,7,6,9,8};
void literals(){CHECK(larch3::weighted_move_capacity==50&&sizeof(larch3::resident_weighted_recipe)==72);
  const auto m=initial();uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(m.score(score,ua,assigned));CHECK(score==6&&!ua);
  wt::pair pairs[wt::pair_capacity]{};size_t count{};REQUIRE(m.enumerate(2,pairs,count));CHECK(count==56);uint64_t selected{};
  for(uint64_t i=0;i<count;++i){CHECK(pairs[i].valid);if(pairs[i].score>=score)continue;REQUIRE(selected<6);auto changed=m;changed.apply(pairs[i].src,pairs[i].dst);
    const auto novel=novelty(m,changed);CHECK(i==indices[selected]&&pairs[i].src==sources[selected]&&pairs[i].dst==destinations[selected]&&pairs[i].score==5&&!pairs[i].ua&&
      novel==2&&3*(int64_t(pairs[i].score)-int64_t(score))+int64_t(novel)==-1);++selected;}
  CHECK(selected==6);for(unsigned families=2;families<=3;++families){const auto out=star(families);uint64_t mutations{};
    for(uint64_t e=0;e<out.edges;++e)for(unsigned s=0;s<3;++s)mutations+=out.state[out.arcs[e].parent][s]!=out.state[out.arcs[e].child][s];
    CHECK(out.nodes==(families==2?14u:16u)&&out.edges==(families==2?29u:39u)&&mutations==(families==2?16u:21u));}
  // Every minimum5 tree has one equal-state pair under an A boundary.
  // That proper donor has UA A, root/leaf color C/G/T: one incoming change.
  for(unsigned color=1;color<=3;++color){wt::model pair{};pair.slots=pair.count=pair.source_nodes=4;pair.edge_slots=3;
    for(uint64_t n=0;n<4;++n){pair.active[n]=n;pair.nodes[n].active=true;pair.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;if(n)pair.nodes[n].bases[0]=int32_t(color);}
    constexpr uint64_t p[]{0,1,1};for(uint64_t e=0;e<3;++e){pair.edges[e]={p[e],e+1,1,true};pair.nodes[e+1].parent=p[e];pair.nodes[e+1].incoming=e;pair.nodes[p[e]].children[pair.nodes[p[e]].degree++]=e+1;}
    REQUIRE(pair.score(score,ua,assigned));CHECK(score==1&&ua==1);for(uint64_t s=1;s<4;++s)for(uint64_t d=0;d<4;++d)CHECK(!pair.valid(s,d));}}
struct inventory{larch3::object_handle held[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,source,e)||!w.begin_merger("builder",source,h,begin,e)||!w.drop_graph(source,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return w.object_count()==16;}
larch3::automatic_round_options policy(uint64_t k,unsigned lanes){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=1;p.patience=4;
  p.source_bytes=p.initial_tree_bytes=32*mib;p.sampling_policy=minimum_sampling_policy::full_minimum_trees;p.selection.switch_after=__UINT64_MAX__;p.selection.selection_seed=1979;
  p.selection.radius=2;p.selection.pair_cap=64;p.radii.max_stages=1;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
  auto& s=p.radii.scoring;s.parsimony_coefficient=3;s.novelty_coefficient=1;s.delta_ceiling=-1;s.max_moves=k;s.query_bytes=16*mib;s.scan_lanes=4;
  s.evaluation_lanes=lanes;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;p.explicit_scan_lanes=p.explicit_scoring=true;return p;}
void history(const merge_metrics& m,uint64_t rows,uint64_t selected){const uint64_t graphs=1+rows*(1+selected),nodes=10+rows*(10+11*selected),edges=9+rows*(9+10*selected);
  const uint64_t unique_nodes=selected==4?14:16,unique_edges=selected==4?29:39;
  CHECK(m.graphs_added==graphs&&m.add_calls==graphs&&m.add_successes==graphs&&!m.add_failures&&m.source_nodes==nodes&&m.source_edges==edges&&
    m.duplicate_nodes==nodes-graphs-(unique_nodes-1)&&m.duplicate_edges==edges-unique_edges&&!m.fragment_calls);}
void closed(const larch3::resident_merger_auto_rounds_report& n,uint64_t count){const auto& d=n.last.last;const auto& c=d.common;
  CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&!c.controller.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&
    !d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes&&!n.refresh_completed);
  for(uint64_t i=0;i<count;++i)CHECK(!n.initial_trees[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes&&!d.query[i].current_bytes);}
void first(const larch3::resident_merger_auto_rounds_report& n,uint64_t k,unsigned lanes,uint64_t count){const uint64_t selected=k<6?k:6,calls=lanes==1?selected:(selected*count+lanes-1)/lanes;const auto& d=n.last.last;const auto& c=d.common;
  CHECK(n.completed&&n.completed_iterations==1&&n.observed_pre_iteration_objective==6&&n.best_observed_objective==6&&!n.idle_iterations&&n.baseline_added==count&&
    n.alternatives_added==selected*count&&n.public_add_attempts==(1+selected)*count&&n.status.nodes==(selected==4?14u:16u)&&n.status.edges==(selected==4?29u:39u)&&
    d.operation.max_moves==k&&d.evaluation_complete&&d.queries==6*count&&d.evaluation_batches_attempted==(lanes==1?6u:2u)&&
    d.evaluation_batches_verified==d.evaluation_batches_attempted&&d.evaluation_batches_completed==d.evaluation_batches_attempted&&
    c.replay_batches_attempted==calls&&c.replay_batches_verified==calls&&c.replay_batches_completed==calls&&c.last.rank==selected-1);
  for(uint64_t row=0;row<count;++row){CHECK(n.initial.rows[row].id==12+row&&n.initial.rows[row].score==6&&d.evaluated[row]==6&&d.negative[row]==6&&d.selected_count[row]==selected);
    for(uint64_t i=0;i<selected;++i){const auto& r=d.selected[row][i];CHECK(r.move.candidate_index==indices[i]&&r.move.src==sources[i]&&r.move.dst==destinations[i]&&
        r.move.score==5&&!r.move.ua_score&&r.parsimony_delta==-1&&r.novel_partitions==2&&r.cost==-1);}
    const auto& last=c.last.jobs[row];CHECK(last.eligible&&last.begun&&last.rolled_back&&last.selected.candidate_index==indices[selected-1]&&last.assignment.add_attempted&&last.assignment.added);}
  const auto& side=d.evaluation_waves;if(lanes==4)CHECK(side.lanes==4&&side.attempted==2&&side.verified==2&&side.completed==2&&side.submitted==6&&side.generated==6&&
    side.queries==6&&side.evaluated==6&&side.last_count==2&&side.working.owners==4&&side.assigned.owners==4&&side.working.limit_bytes==16*mib&&side.assigned.limit_bytes==64*mib);
  else CHECK(!side.lanes&&!side.working.owners&&!side.assigned.owners);
  history(n.merge,count,selected);closed(n,count);}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&saved.live==g.memory->current()&&!memcmp(&saved.metrics,&g.metrics,sizeof saved.metrics)&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof saved.genomes);}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,unsigned families,error& e){for(auto input:held.held)REQUIRE(w.drop_graph(input,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,published,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);const auto* g=w.graph_view(owned,e);REQUIRE(g);
  memory_budget scratch{16*mib},writer{8*mib};CHECK(wr::science(*g,star(families),scratch,e,'h'));
  static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(wr::science(*g,star(families),scratch,e,'h')&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&w.object_count()==1&&!unlink(path));}
uint64_t ordinary(const char* path,const char* directory,uint64_t k,unsigned lanes,uint64_t count){memory_budget main{64*mib};error e{};uint64_t reservation{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};if(!open(w,path,h,held,e)){CHECK(false);return 0;}const auto* source=w.graph_view(held.held[0],e);if(!source){CHECK(false);return 0;}
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_auto_rounds_report n{};
    if(!w.collect_merger_auto_rounds(h,12,count,policy(k,lanes),n,e)){fprintf(stderr,"K%llu error %u %s\n",static_cast<unsigned long long>(k),unsigned(e.code),e.message);CHECK(false);return 0;}
    first(n,k,lanes,count);reservation=n.reserved_bytes;CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));
    source_free(w,h,held,directory,k<6?2:3,e);
  }CHECK(!main.current());return reservation;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* output,error& e){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"K50 command error %u/%llu %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message);return false;}CHECK(d.committed_commands==1);return true;}
bool find(FILE* f,const char* tag,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);if(!p)return false;p+=strlen(needle);
  if(*p<'0'||*p>'9')return false;char* end{};const auto value=strtoull(p,&end,10);return value==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
void script(const char* path,const char* directory){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.held[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};FILE* output=tmpfile();REQUIRE(output);
    REQUIRE(submit(f,w,"merger_optimize(builder,1979,12,1,sampling(minimum_uniform,33554432,33554432),rounds(1,4,1,64,5*10,execution(4,4,4194304,16777216,scoring(3,1,16777216))));",output,e));
    char line[16384]{};REQUIRE(find(output,"merger_optimize",line));CHECK(number(line,"max_moves",50)&&number(line,"baseline_added",1)&&number(line,"alternatives_added",6)&&number(line,"public_add_attempts",7)&&
      number(line,"cumulative_graphs_added",8)&&number(line,"cumulative_source_nodes",86)&&number(line,"cumulative_source_edges",78)&&number(line,"parsimony_coefficient",3)&&number(line,"novelty_coefficient",1)&&
      number(line,"last_candidate_wave_initialized_lanes",6)&&number(line,"last_candidate_wave_generated",6)&&number(line,"last_candidate_wave_working_owners",4)&&number(line,"last_candidate_wave_output_owners",4));
    REQUIRE(find(output,"merger_optimize_stage",line));CHECK(number(line,"evaluated",6)&&number(line,"negative",6)&&number(line,"selected",6)&&number(line,"evaluation_batches",2)&&number(line,"import_batches",2));fclose(output);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));source_free(w,h,held,directory,3,e);
  }CHECK(!main.current()&&!parse.current());}
void saved(const char* path,const char* directory,uint64_t same_lane_reservation){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.held[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();larch3::automatic_run_options p{};p.total_iterations=2;p.rounds=policy(50,4);
    p.rounds.selection.switch_after=1;p.rounds.selection.min_leaves=p.rounds.selection.max_leaves=2;
    larch3::resident_merger_auto_chunk_report first_chunk{};REQUIRE(w.begin_merger_automatic(h,12,p,first_chunk,e));first(first_chunk.work.rounds,50,4,1);
    CHECK(first_chunk.completed&&first_chunk.chunk_limit_reached&&!first_chunk.run_completed&&first_chunk.after.next_iteration==1&&first_chunk.after.best_observed_objective==6&&
      first_chunk.work.rounds.reserved_bytes==same_lane_reservation);
    larch3::resident_merger_auto_chunk_report second{};REQUIRE(w.step_merger_automatic(h,1,second,e));const auto& n=second.work.rounds;const auto& d=n.last.last;const auto& c=d.common;
    CHECK(second.completed&&second.first_iteration==1&&second.run_completed&&!second.chunk_limit_reached&&second.after.next_iteration==2&&second.after.terminal&&!second.after.failed&&
      second.after.best_observed_objective==5&&!second.after.idle_iterations&&second.after.public_add_attempts==8&&second.after.iteration_limit_reached&&!second.after.patience_triggered&&
      n.completed_iterations==1&&n.baseline_added==1&&!n.alternatives_added&&n.public_add_attempts==1&&n.observed_pre_iteration_objective==5&&n.initial.preparation.minimum_mutations==5&&
      n.initial.rows[0].id==13&&n.initial.rows[0].score==5&&n.iterations[0].iteration==1&&n.iterations[0].start==13&&n.iterations[0].initial_score[0]==5&&
      c.rows[0].proper&&!c.rows[0].whole&&c.rows[0].selection.selected_leaves==2&&c.rows[0].boundary_entries==0&&c.fragment_baselines_added==1&&!c.whole_baselines_added&&
      c.baseline_score[0].score==1&&c.baseline_score[0].ua_score==1&&c.phase.jobs[0].search.baseline_score==1&&c.phase.jobs[0].search.baseline_ua_score==1&&
      !d.evaluated[0]&&!d.selected_count[0]&&!d.queries&&!c.replay_batches_completed&&!d.evaluation_waves.generated&&
      n.status.nodes==16&&n.status.edges==39&&n.merge.graphs_added==8&&n.merge.source_nodes==86&&n.merge.source_edges==78&&
      n.merge.fragment_calls==1&&n.merge.fragment_context_attachments==1);closed(n,1);
    const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));
    CHECK(status.initialized&&!status.stale&&status.ready&&status.usable&&status.state.operation.rounds.radii.scoring.max_moves==50&&status.state.operation.total_iterations==2&&
      status.state.operation.rounds.selection.switch_after==1&&status.state.operation.rounds.selection.min_leaves==2&&status.state.operation.rounds.selection.max_leaves==2&&
      status.state.progress.next_iteration==2&&status.state.progress.terminal&&status.state.progress.public_add_attempts==8&&status.state.progress.best_observed_objective==5&&
      main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));
    source_free(w,h,held,directory,3,e);
  }CHECK(!main.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-weighted-k50-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  ordinary(path,directory,4,1,1);const auto reservation=ordinary(path,directory,6,4,1);ordinary(path,directory,50,1,4);script(path,directory);saved(path,directory,reservation);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("weighted K4 versus K6/K50 preserves six directed costs, ordered duplicates, native/script payloads and saved whole-to-proper ownership");return failures?1:0;}
