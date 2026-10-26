#include "optimizer_all_fixture.hpp"
#include "minimum_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace oa=optimizer_all_test;namespace ac=all_collect_test;namespace rf=weighted_refresh_test;
namespace wr=weighted_radii_test;namespace wt=radius_walk_test;namespace fc=final_context_test;namespace mt=minimum_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"baseline-LAST science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct truth{oa::stage iteration[2]{};ac::projection alternatives[2]{},output{};uint64_t pre[2]{};};
bool oracle(truth& expected){expected={};expected.output=oa::base();
  for(unsigned iteration=0;iteration<2;++iteration){auto& stage=expected.iteration[iteration];stage.radius=2;expected.pre[iteration]=oa::minimum(expected.output);
    rf::named_tree raw{},current{};if(!oa::minimum_tree(expected.output,raw)||!rf::canonical_fitch(raw,current))return false;
    int32_t assigned[wt::capacity][3]{};if(!current.tree.score(stage.baseline,stage.ua,assigned))return false;
    wt::pair pairs[wt::pair_capacity]{};size_t count{};if(!current.tree.enumerate(2,pairs,count))return false;stage.pairs=count;
    // Each alternative is from the same frozen source. Import the baseline
    // only after BOTH directed strict alternatives, matching larch2.
    for(uint64_t i=0;i<count;++i)if(pairs[i].valid){++stage.valid;if(pairs[i].score>=stage.baseline)continue;
      if(stage.profitable==6)return false;auto changed=current;changed.tree.apply(pairs[i].src,pairs[i].dst);if(!oa::add_tree(changed,expected.output))return false;
      stage.moves[stage.profitable++]={i,pairs[i].src,pairs[i].dst,pairs[i].score};stage.last_index=i;}
    expected.alternatives[iteration]=expected.output;if(!oa::add_tree(current,expected.output))return false;stage.after=expected.output;
  }return true;}
// Retained refresh controls use the same completed union: literal edge union
// takes a minimum, independently of import order. Each refreshed optimum is
// UNIQUE, and canonical_fitch reconstructs its lexical-clade BFS source IDs.
bool refresh_equivalence(){oa::trajectory old{};if(!oa::ladder(true,3,old))return false;auto output=oa::base();
  for(unsigned stage=0;stage<3;++stage){rf::named_tree raw{},current{};if(!oa::minimum_tree(output,raw)||!rf::canonical_fitch(raw,current))return false;
    uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};if(!current.tree.score(score,ua,assigned))return false;
    wt::pair pairs[wt::pair_capacity]{};size_t count{};if(!current.tree.enumerate(uint64_t{2}<<stage,pairs,count))return false;uint64_t profitable{};
    for(uint64_t i=0;i<count;++i)if(pairs[i].valid&&pairs[i].score<score){auto changed=current;changed.tree.apply(pairs[i].src,pairs[i].dst);if(!oa::add_tree(changed,output))return false;++profitable;}
    if(score!=old.stages[stage].baseline||ua!=old.stages[stage].ua||profitable!=old.stages[stage].profitable||!oa::add_tree(current,output)||!oa::same(output,old.stages[stage].after))return false;
  }return oa::same(output,oa::refresh_expected());}
fc::model star(unsigned families=0){fc::model m{};m.nodes=10+2*families;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=8+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,0,root,0,-0.0f);unsigned clade{};
    for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,2+i,clade++,float(i+2));}
    fc::add(m,graft,2+2*color,0,1);fc::add(m,graft,3+2*color,1,1);}return m;}
wt::model tree(const fc::model& source){wt::model t{};t.slots=t.count=t.source_nodes=source.nodes;t.edge_slots=source.edges;
  for(uint64_t n=0;n<source.nodes;++n){t.active[n]=n;t.nodes[n].active=true;t.nodes[n].kind=!n?node_kind::ua:source.name[n]?node_kind::leaf:node_kind::inner;
    for(unsigned p=0;p<3;++p)t.nodes[n].bases[p]=source.state[n][p];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];t.edges[e]={a.parent,a.child,a.weight,true};t.nodes[a.child].parent=a.parent;t.nodes[a.child].incoming=e;
    t.nodes[a.parent].children[t.nodes[a.parent].degree++]=a.child;}return t;}
void literals(){truth expected{};REQUIRE(oracle(expected));CHECK(refresh_equivalence());CHECK(expected.pre[0]==5&&expected.pre[1]==3&&expected.iteration[0].baseline==4&&expected.iteration[1].baseline==3&&
    expected.iteration[0].profitable==2&&expected.iteration[1].profitable==2&&expected.iteration[0].moves[0].index==6&&expected.iteration[0].moves[1].index==15);
  const auto& alt=expected.alternatives[0];const auto& complete=expected.iteration[0].after;CHECK(alt.nodes==14&&alt.count==19&&alt.mutations==14&&complete.nodes==17&&complete.count==26&&complete.mutations==18&&
    expected.output.nodes==19&&expected.output.count==31&&expected.output.mutations==20&&oa::same(expected.output,oa::refresh_expected()));
  bool reverse{};for(uint64_t e=0;e<alt.count;++e)if(alt.edges[e].parent==14&&alt.edges[e].child==7)reverse=fc::bits(alt.edges[e].weight)==fc::bits(1);CHECK(reverse);
  const auto fragment=fc::fragment(star(1),11);const auto proper=tree(fragment);uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(proper.score(score,ua,assigned));
  wt::pair pairs[wt::pair_capacity]{};size_t count{};REQUIRE(proper.enumerate(2,pairs,count));CHECK(fragment.nodes==4&&fragment.edges==3&&score==1&&ua==1&&count==2);
  for(uint64_t i=0;i<count;++i)CHECK(!pairs[i].valid);const auto s=tree(star());REQUIRE(s.score(score,ua,assigned)&&s.enumerate(2,pairs,count));uint64_t profitable{};
  for(uint64_t i=0;i<count;++i)profitable+=pairs[i].valid&&pairs[i].score<score;CHECK(score==6&&!ua&&count==56&&profitable==6);}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_prepared_publish_report prepared{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e)||!w.publish_merger_prepared("oracle",h,held.h[0],prepared,e))return false;
  for(unsigned i=1;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
larch3::automatic_round_options policy(unsigned lanes){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=2;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;
  p.sampling_policy=minimum_sampling_policy::full_minimum_trees;p.selection.switch_after=__UINT64_MAX__;p.selection.radius=2;p.selection.pair_cap=64;p.radii.max_stages=1;
  p.move_policy=larch3::automatic_move_policy::all_profitable;p.explicit_scan_lanes=true;auto& s=p.radii.scoring;s.delta_ceiling=-1;s.max_moves=0;s.query_bytes=0;s.scan_lanes=1;
  s.evaluation_lanes=lanes;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;return p;}
void weighted_zero(const larch3::resident_merger_auto_best_report& d){CHECK(!d.shortlist_applied&&!d.evaluation_complete&&!d.captured&&!d.partition_prefix&&!d.queries&&!d.evaluation_batches_attempted&&!d.evaluation_last.eligible);
  for(unsigned i=0;i<4;++i)CHECK(!d.evaluated[i]&&!d.negative[i]&&!d.selected_count[i]&&!d.cost_last[i].attempted&&!d.query[i].current_bytes);}
void closed(const larch3::resident_merger_auto_rounds_report& n){const auto& d=n.last.last;const auto& c=d.common;weighted_zero(d);CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&
  !c.controller.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&!d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes);
  for(uint64_t i=0;i<n.count;++i)CHECK(!n.initial_trees[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes);}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,bool mixed,error& e){for(auto source:held.h)REQUIRE(w.drop_graph(source,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report prepared{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,prepared,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};truth expected{};REQUIRE(oracle(expected));
  const auto exact=[&](const graph& g){return mixed?wr::science(g,star(3),scratch,e,'h'):ac::science(g,expected.output)&&validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);};
  const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(exact(*g));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(exact(*g)&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.encoded_bytes==encoded.bytes_written&&!unlink(path));}
bool number(const char* line,const char* key,uint64_t expected){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;p+=strlen(pattern);
  if(*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[16384],uint64_t ordinal=0){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' '&&!ordinal--)return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,out,d,e)){fprintf(stderr,"baseline-LAST command error %u/%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message);return false;}
  CHECK(d.committed_commands==commits);return true;}
void whole(const char* path,const char* directory,unsigned profile){memory_budget main{64*mib},parse{16*mib};error e{};truth expected{};REQUIRE(oracle(expected));
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend frontend{parse};
    if(!profile){larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,1,policy(1),n,e));const auto& c=n.last.last.common;const auto& stage=expected.iteration[1];
      CHECK(n.completed&&n.completed_iterations==2&&n.baseline_added==2&&n.alternatives_added==4&&n.public_add_attempts==6&&n.observed_pre_iteration_objective==3&&n.best_observed_objective==3&&!n.idle_iterations&&
        n.status.nodes==19&&n.status.edges==31&&n.merge.graphs_added==7&&n.merge.source_nodes==71&&n.merge.source_edges==66&&n.merge.duplicate_nodes==46&&n.merge.duplicate_edges==35&&
        c.baseline[0].verified&&c.baseline[0].added&&c.baseline[0].score==3&&!c.baseline[0].ua_score&&c.last.rank==1&&c.last.jobs[0].assignment.added&&
        c.last.jobs[0].selected.candidate_index==stage.moves[1].index&&c.phase.jobs[0].search.baseline_score==3&&c.phase.jobs[0].search.profitable_pairs==2&&c.replay_batches_completed==2);
      for(unsigned i=0;i<2;++i)CHECK(n.iterations[i].start==12+i&&n.iterations[i].observed_pre_iteration_objective==expected.pre[i]&&n.iterations[i].initial_score[0]==expected.iteration[i].baseline&&
        n.iterations[i].alternatives_added==2&&n.iterations[i].baseline_added==1&&n.iterations[i].public_add_attempts==3);
      closed(n);
    }else if(profile==1){FILE* out=tmpfile();REQUIRE(out&&submit(frontend,w,
      "merger_optimize(builder,1979,12,1,sampling(minimum_uniform,33554432,33554432),rounds(all_profitable,2,4,1,64,0,execution(1,4,4194304,16777216)));",out,e));char line[16384]{};
      REQUIRE(find(out,"merger_optimize",line));CHECK(number(line,"completed_iterations",2)&&number(line,"baseline_added",2)&&number(line,"alternatives_added",4)&&number(line,"public_add_attempts",6)&&
        number(line,"observed_pre_iteration_objective",3)&&number(line,"cumulative_graphs_added",7)&&number(line,"cumulative_source_nodes",71)&&number(line,"cumulative_source_edges",66)&&
        number(line,"last_all_replay_batches_completed",1)&&number(line,"last_candidate_wave_generated",2)&&number(line,"last_candidate_wave_queries",0)&&number(line,"last_candidate_wave_evaluated",0)&&
        number(line,"last_candidate_wave_working_owners",4)&&number(line,"last_candidate_wave_output_owners",4)&&number(line,"last_candidate_wave_working_current_bytes",0)&&number(line,"last_candidate_wave_output_current_bytes",0));
      for(unsigned i=0;i<2;++i){REQUIRE(find(out,"merger_optimize_iteration",line,i));CHECK(number(line,"start",12+i)&&number(line,"observed_pre_iteration_objective",expected.pre[i])&&number(line,"fitch_score_0",expected.iteration[i].baseline));}fclose(out);
    }else{for(uint64_t i=0;i<2;++i){FILE* out=tmpfile();const auto* command=i?"merger_optimize_step(builder,1);":
        "merger_optimize_begin(builder,1979,12,0,sampling(minimum_uniform,33554432,33554432),rounds(all_profitable,2,4,1,64,0,execution(1,4,4194304,16777216)));";
        REQUIRE(out&&submit(frontend,w,command,out,e));char line[16384]{};REQUIRE(find(out,i?"merger_optimize_step":"merger_optimize_begin",line));
        CHECK(number(line,"first_iteration",i)&&number(line,"run_completed",i)&&number(line,"baseline_added",1)&&number(line,"alternatives_added",2)&&number(line,"public_add_attempts",3));
        REQUIRE(find(out,"optimizer_iteration",line));CHECK(number(line,"start",12+i)&&number(line,"pre_objective",expected.pre[i]));fclose(out);
        larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));const auto& p=status.state.progress;
        CHECK(status.initialized&&!status.stale&&status.ready&&status.usable&&status.state.count==1&&status.state.operation.total_iterations==2&&p.next_iteration==i+1&&p.terminal==bool(i)&&
          p.best_observed_objective==expected.pre[i]&&!p.idle_iterations&&p.public_add_attempts==3*(i+1)&&p.completed_iterations==i+1&&!p.failed&&p.mutation_revision==status.current_revision);
        const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_status(builder);",out,e,0));
        REQUIRE(find(out,"optimizer_progress",line));CHECK(number(line,"next_iteration",i+1)&&number(line,"public_add_attempts",3*(i+1)));fclose(out);CHECK(main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);
      }}
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,false,e);
  }CHECK(!main.current()&&!parse.current());}
void mixed(const char* path,const char* directory){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    CHECK(wr::science(*source,star(1),scratch,e,'h'));mt::worlds worlds{};REQUIRE(worlds.enumerate(*source));CHECK(worlds.count==2);constexpr uint64_t scores[]{5,5,6,5};
    for(uint64_t row=0;row<4;++row){mt::tree sampled{};REQUIRE(mt::oracle(*source,worlds,1979,12+row,sampled,false));CHECK(sampled.cost==scores[row]);}
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();auto p=policy(4);p.max_iterations=1;p.sampling_policy=minimum_sampling_policy::local_edges;p.sampling_domain=tree_sampling_domain::all_local;
    p.selection.iteration=p.selection.switch_after=1;p.selection.min_leaves=p.selection.max_leaves=2;larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,4,p,n,e));const auto& d=n.last.last;const auto& c=d.common;
    CHECK(n.completed&&n.observed_pre_iteration_objective==5&&n.baseline_added==4&&n.alternatives_added==6&&n.public_add_attempts==10&&n.status.nodes==16&&n.status.edges==39&&
      c.fragment_baselines_added==3&&c.whole_baselines_added==1&&!c.fragment_alternatives_added&&c.whole_alternatives_added==6&&c.replay_batches_completed==2&&
      n.merge.graphs_added==8&&n.merge.source_nodes==88&&n.merge.source_edges==88&&n.merge.fragment_calls==3&&n.merge.fragment_context_attachments==3&&n.merge.duplicate_nodes==74&&n.merge.duplicate_edges==58);
    for(unsigned row=0;row<4;++row){const bool whole=row==2;const auto& r=c.rows[row];CHECK(n.initial.rows[row].id==12+row&&n.initial.rows[row].score==scores[row]&&r.whole==whole&&r.proper==!whole&&r.no_eligible==whole&&
      c.baseline[row].verified&&c.baseline[row].added&&c.baseline[row].score==(whole?6u:1u)&&c.baseline[row].ua_score==uint64_t(!whole)&&
      c.phase.jobs[row].search.profitable_pairs==(whole?6u:0u));if(!whole)CHECK(r.selection.selected_node==4&&r.selection.selected_leaves==2&&!r.boundary_entries&&!r.selection.rng_draws);}
    const auto& b=d.evaluation_waves;CHECK(b.generated==6&&b.completed==2&&b.working.owners==4&&b.assigned.owners==4&&b.last_count==2&&b.last_row==2&&b.last_source_id==14&&!b.queries&&!b.evaluated&&c.last.rank==5&&c.last.jobs[2].assignment.added);
    for(unsigned lane=0;lane<2;++lane)CHECK(b.last[lane].row==2&&b.last[lane].rank==4+lane&&b.last[lane].replay.selected.candidate_index==48+7*lane&&b.last[lane].replay.assignment.added);
    closed(n);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,true,e);
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-baseline-last-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i?fc::emit(star(1),g,{.memory=&memory},e):ac::ct::emit(g,{.memory=&memory},e);if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  for(unsigned profile=0;profile<3;++profile)whole(paths[0],directory,profile);mixed(paths[1],directory);for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("automatic baseline-LAST preserves independent ALT-only/final literals, ordinary/saved equivalence and mixed whole/proper attachments");return failures?1:0;}
