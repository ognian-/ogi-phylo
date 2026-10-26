#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ac=all_collect_test;namespace wr=weighted_radii_test;namespace wt=radius_walk_test;namespace wb=weighted_best_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"packed evaluation science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
// Same eight named leaf genomes: a..e=C, f..h=G. Grouping FGH makes the
// exterior C optimum; grouping DE makes exterior G optimum. ABC is shared.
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
uint64_t scramble(uint64_t x){x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
void literals(){const auto fixed=wr::fixed();wr::membership prefix{};REQUIRE(prefix.add(fixed));larch3::weighted_collect_options p{.parsimony_coefficient=3,.novelty_coefficient=1,.delta_ceiling=-1};
  wb::prediction predicted{};REQUIRE(wr::predict(fixed,2,prefix,p,predicted));CHECK(predicted.pairs==20&&predicted.valid==12&&predicted.evaluated==2&&predicted.negative==2&&predicted.best[0].index==6&&
    predicted.best[0].move.score==3&&predicted.best[0].novelty==2&&predicted.best[0].cost==-1);
  const auto output=ac::prefix(1);CHECK(output.nodes==17&&output.count==26&&output.mutations==18);
  for(unsigned g=0;g<2;++g){const auto literal=context_tree(g);const auto t=tree(literal);uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(t.score(score,ua,assigned));
    CHECK(literal.nodes==13&&literal.edges==12&&score==2+g&&ua==1);for(uint64_t n=0;n<t.count;++n)for(unsigned s=0;s<3;++s)CHECK(assigned[n][s]==literal.state[n][s]);}
  constexpr uint64_t golden=0x9e3779b97f4a7c15ULL;const auto state=scramble(1979+golden*13);CHECK(scramble(state+golden)%3==0);
  for(unsigned final=0;final<2;++final){const auto m=contexts(final);uint64_t mutations{};for(uint64_t e=0;e<m.edges;++e)for(unsigned s=0;s<3;++s)mutations+=m.state[m.arcs[e].parent][s]!=m.state[m.arcs[e].child][s];
    CHECK(m.nodes==(final?17u:15u)&&m.edges==(final?26u:20u)&&mutations==(final?6u:5u));}
  for(unsigned g=0;g<2;++g){auto proper=wb::proper();proper.nodes[0].bases[0]=g?2:1;wb::prediction wanted{};REQUIRE(wb::predict(proper,2,1,-1,0,false,false,wanted));
    CHECK(wanted.baseline==g&&wanted.ua==g&&wanted.evaluated==4&&wanted.negative==4&&wanted.best[0].index==2&&wanted.best[0].novelty==2&&wanted.best[0].cost==-2);}}
struct inventory{larch3::object_handle h[16]{};size_t count{};void add(larch3::object_handle v){h[count++]=v;}};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool load(larch3::workspace& w,const char* name,const char* path,inventory& held,larch3::object_handle& h,error& e){if(!w.load(name,path,h,e))return false;held.add(h);return true;}
bool fill(larch3::workspace& w,const char* path,inventory& held,error& e){while(held.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(held.count));larch3::object_handle h{};if(!load(w,name,path,held,h,e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
void closed(const larch3::resident_merger_auto_best_report& d,uint64_t count){const auto& c=d.common;CHECK(!c.controller.current_bytes&&!d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes&&
  !d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes);for(uint64_t i=0;i<count;++i)CHECK(!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes&&!d.query[i].current_bytes);}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,bool proper,error& e){for(size_t i=0;i<held.count;++i)REQUIRE(w.drop_graph(held.h[i],e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};memory_budget scratch{16*mib},writer{8*mib};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);const auto check_graph=[&](const graph& g){return proper?wr::science(g,contexts(true),scratch,e,'h'):
    ac::science(g,ac::prefix(1))&&validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);};
  const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(check_graph(*g));char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,unsigned(proper));native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(check_graph(*g)&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&w.object_count()==1&&!unlink(path));}
bool find(FILE* f,const char* tag,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);if(!p)return false;p+=strlen(needle);
  if(*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
void four_rows(const char* path,const char* directory){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};larch3::object_handle source{};inventory held{};larch3::resident_merger_begin_report begin{};
    REQUIRE(load(w,"source",path,held,source,e)&&w.begin_merger("builder",source,h,begin,e)&&fill(w,path,held,e));const auto* input=w.graph_view(source,e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;
    p.sampling_policy=minimum_sampling_policy::full_minimum_trees;p.selection.switch_after=__UINT64_MAX__;p.selection.radius=2;p.selection.pair_cap=64;p.radii.max_stages=1;
    p.move_policy=larch3::automatic_move_policy::exhaustive_weighted;p.explicit_scan_lanes=p.explicit_scoring=true;auto& s=p.radii.scoring;s.parsimony_coefficient=3;s.novelty_coefficient=1;
    s.delta_ceiling=-1;s.max_moves=1;s.query_bytes=16*mib;s.scan_lanes=1;s.evaluation_lanes=4;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;
    larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,4,p,n,e));const auto& d=n.last.last;const auto& c=d.common;const auto& b=d.evaluation_waves;
    CHECK(n.completed&&n.baseline_added==4&&n.alternatives_added==4&&n.public_add_attempts==8&&n.observed_pre_iteration_objective==5&&n.initial.preparation.minimum_mutations==5&&
      n.status.nodes==17&&n.status.edges==26&&n.merge.graphs_added==9&&n.merge.source_nodes==91&&n.merge.source_edges==84&&n.merge.duplicate_nodes==66&&n.merge.duplicate_edges==58&&
      d.evaluation_complete&&d.queries==8&&d.evaluation_batches_completed==2&&c.replay_batches_completed==1&&b.attempted==2&&b.verified==2&&b.completed==2&&b.generated==8&&b.queries==8&&b.evaluated==8&&
      b.working.owners==4&&b.assigned.owners==4&&b.last_count==4&&b.last_row==3&&b.last_source_id==15&&!b.last_generation&&d.evaluation_last.rank==15&&d.evaluation_last.jobs[3].selected.candidate_index==15);
    for(uint64_t row=0;row<4;++row){const auto& r=d.selected[row][0];CHECK(n.initial.rows[row].id==12+row&&n.initial.rows[row].score==4&&d.evaluated[row]==2&&d.negative[row]==2&&d.selected_count[row]==1&&
      r.move.candidate_index==6&&r.move.src==4&&r.move.dst==7&&r.move.score==3&&!r.move.ua_score&&r.parsimony_delta==-1&&r.novel_partitions==2&&r.cost==-1&&!n.initial_trees[row].current_bytes);}
    FILE* output=tmpfile();REQUIRE(output&&larch3::write_merger_optimize_response(output,"copied",n));char line[16384]{};REQUIRE(find(output,"merger_optimize",line));
    constexpr uint64_t rows[]{2,2,3,3},ids[]{6,15,6,15};for(unsigned lane=0;lane<4;++lane){const auto& r=b.last[lane];CHECK(r.row==rows[lane]&&r.source_id==12+rows[lane]&&!r.generation&&r.rank==ids[lane]&&r.native_pairs==20&&
        r.replay.selected.candidate_index==ids[lane]&&r.replay.selected.score==3&&r.term.complete&&r.term.cost==-1);char key[128]{};
      const auto field=[&](const char* suffix,uint64_t value){snprintf(key,sizeof key,"last_candidate_wave_lane%u_%s",lane,suffix);return number(line,key,value);};
      CHECK(field("row",rows[lane])&&field("source_id",12+rows[lane])&&field("generation",0)&&field("rank",ids[lane])&&field("native_pairs",20));}fclose(output);
    closed(d,4);CHECK(!n.initial_source.current_bytes&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*input));publish(w,h,held,directory,false,e);
  }CHECK(!main.current());}
void mixed_ua(const char* const paths[3],const char* directory){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};larch3::object_handle source[2]{},assigned[2]{};
    for(unsigned i=0;i<2;++i){char name[24]{};snprintf(name,sizeof name,"source%u",i);REQUIRE(load(w,name,paths[1+i],held,source[i],e));}
    larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report add{};REQUIRE(w.begin_merger("builder",source[0],h,begin,e)&&w.add_merger(h,source[1],add,e));
    for(unsigned i=0;i<2;++i){char raw_name[24]{},name[24]{};snprintf(raw_name,sizeof raw_name,"raw%u",i);snprintf(name,sizeof name,"assigned%u",i);larch3::object_handle raw{},out[4]{};
      REQUIRE(w.sample(raw_name,source[i],1979,12+i,raw,e));held.add(raw);const larch3::resident_fitch_request request{raw,name};larch3::resident_fitch_report report{};
      REQUIRE(w.fitch_trees(&request,1,out,report,e));assigned[i]=out[0];held.add(assigned[i]);const auto* g=w.graph_view(assigned[i],e);REQUIRE(g);
      const auto* sampled=w.graph_view(raw,e);REQUIRE(sampled);uint64_t score{},ua{};
      CHECK(wr::science(*sampled,context_tree(i),scratch,e,'h')&&fitch_test::exact(*sampled,*g,score,ua,e)&&score==2+i&&ua==1&&fitch_test::base(*g,1,1)==int32_t(1+i));}
    REQUIRE(fill(w,paths[1],held,e));const auto* ctree=w.graph_view(assigned[0],e);const auto* gtree=w.graph_view(assigned[1],e);REQUIRE(ctree&&gtree);fitch_test::frozen frozen_c{*ctree},frozen_g{*gtree};
    const auto current=main.current(),reserved=w.reserved_bytes();const larch3::automatic_clade_options selection{.iteration=1,.switch_after=1,.min_leaves=3,.max_leaves=3,.selection_seed=1979,.radius=2,.pair_cap=32};
    larch3::weighted_collect_options scoring{.parsimony_coefficient=1,.novelty_coefficient=-1,.delta_ceiling=0,.max_moves=1,.query_bytes=16*mib};scoring.scan_lanes=1;
    scoring.evaluation_lanes=3;scoring.evaluation_work_bytes=4*mib;scoring.evaluation_output_bytes=16*mib;larch3::resident_merger_auto_best_report d{};
    REQUIRE(w.collect_merger_auto_best(h,assigned,2,12,selection,scoring,d,e));const auto& c=d.common;const auto& b=d.evaluation_waves;
    CHECK(d.evaluation_complete&&d.queries==8&&d.evaluation_batches_completed==3&&b.attempted==3&&b.verified==3&&b.completed==3&&b.generated==8&&b.queries==8&&b.evaluated==8&&
      b.working.owners==3&&b.assigned.owners==3&&b.last_count==2&&b.last_row==1&&b.last_source_id==13&&!b.last_generation&&
      c.baseline_added==2&&c.alternatives_added==2&&c.fragment_baselines_added==2&&c.fragment_alternatives_added==2&&c.replay_batches_completed==1&&c.status.nodes==17&&c.status.edges==26&&
      c.merge.graphs_added==2&&c.merge.source_nodes==26&&c.merge.source_edges==24&&c.merge.fragment_calls==4&&c.merge.fragment_context_attachments==8&&c.merge.duplicate_nodes==28&&c.merge.duplicate_edges==22);
    // Eight jobs in3+3+2 packets necessarily put the C row's last job beside
    // two G-row jobs. Verification and scores below require each fixed UA.
    for(uint64_t row=0;row<2;++row){const auto& selected=d.selected[row][0];CHECK(c.rows[row].proper&&!c.rows[row].whole&&c.rows[row].selection.selected_node==2&&c.rows[row].boundary_entries==1&&
      c.rows[row].selection.eligible==(row?1u:2u)&&c.rows[row].selection.total_weight==(row?2u:3u)&&c.rows[row].selection.rng_draws==uint64_t(!row)&&!c.rows[row].selection.ticket&&
      c.baseline_score[row].score==row&&c.baseline_score[row].ua_score==row&&c.phase.jobs[row].search.baseline_score==row&&c.phase.jobs[row].search.baseline_ua_score==row&&
      d.evaluated[row]==4&&d.negative[row]==4&&d.selected_count[row]==1&&selected.move.candidate_index==2&&selected.move.score==row&&selected.move.ua_score==row&&
      !selected.parsimony_delta&&selected.novel_partitions==2&&selected.cost==-2&&c.last.jobs[row].assignment.added);}
    for(uint64_t i=0;i<2;++i){const auto& lane=b.last[i];CHECK(lane.row==1&&lane.source_id==13&&!lane.generation&&lane.rank==6+i&&lane.native_pairs==8&&
      lane.replay.selected.candidate_index==6+i&&lane.replay.selected.score==1&&lane.replay.selected.ua_score==1&&lane.term.cost==-2);}
    closed(d,2);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen_c,*ctree)&&unchanged(frozen_g,*gtree));publish(w,h,held,directory,true,e);
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-packed-evaluation-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};const char* names[3]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i?fc::emit(context_tree(i==2),g,{.memory=&memory},e):ac::ct::emit(g,{.memory=&memory},e);if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  four_rows(paths[0],directory);mixed_ua(names,directory);for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("packed weighted rows preserve native indices, mixed fixed C/G boundaries, all-row cost barriers and exact source-free payloads");return failures?1:0;}
