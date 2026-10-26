#include "optimizer_all_fixture.hpp"
#include "minimum_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace oa=optimizer_all_test;namespace ac=all_collect_test;namespace wr=weighted_radii_test;
namespace rf=weighted_refresh_test;namespace wt=radius_walk_test;namespace fc=final_context_test;namespace mt=minimum_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"ALL batch wave science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
// Original STAR and C-pair sources. ALL from a C-pair source also retains
// that pair when introducing G/T pairs: these are distinct root partitions.
fc::model ragged(bool final=false){fc::model m{};m.nodes=final?18:12;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  m.state[11][0]=1;if(final){m.state[13][0]=2;m.state[15][0]=3;}
  const auto family=[&](uint64_t root,unsigned colors){fc::add(m,0,root,0,-0.0f);unsigned clade{};
    for(unsigned i=0;i<8;++i){const auto color=i/2;if(color&&(colors&(1u<<color))){fc::add(m,root,9+2*color,clade++,1);++i;}
      else fc::add(m,root,2+i,clade++,float(i+2));}};
  family(10,2);fc::add(m,11,4,0,1);fc::add(m,11,5,1,1);
  if(final){family(12,6);family(14,10);family(16,4);family(17,8);
    fc::add(m,13,6,0,1);fc::add(m,13,7,1,1);fc::add(m,15,8,0,1);fc::add(m,15,9,1,1);}return m;}
rf::named_tree star(){rf::named_tree out{};auto& t=out.tree;t.slots=t.count=t.source_nodes=10;t.edge_slots=9;
  for(uint64_t n=0;n<10;++n){t.active[n]=n;t.nodes[n].active=true;t.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;
    if(n>1){out.names[n]=uint8_t('a'+n-2);t.nodes[n].bases[0]=int32_t((n-2)/2);}}
  for(uint64_t e=0;e<9;++e){const uint64_t p=e?1:0,c=e+1;t.edges[e]={p,c,e?float(c):-0.0f,true};t.nodes[c].parent=p;t.nodes[c].incoming=e;t.nodes[p].children[t.nodes[p].degree++]=c;}return out;}
rf::named_tree paired(){auto raw=star();raw.tree.apply(4,5);rf::named_tree out{};if(!rf::canonical_fitch(raw,out))return {};return out;}
void strict(bool pair){const auto source=pair?paired():star();uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(source.tree.score(score,ua,assigned));
  wt::pair moves[wt::pair_capacity]{};size_t count{};REQUIRE(source.tree.enumerate(2,moves,count));CHECK(score==(pair?5u:6u)&&!ua&&count==(pair?68u:56u));
  constexpr uint64_t star_ids[]{16,23,32,39,48,55},pair_ids[]{27,35,45,53};uint64_t valid{},profitable{};
  for(uint64_t i=0;i<count;++i)if(moves[i].valid){++valid;if(moves[i].score>=score)continue;REQUIRE(profitable<(pair?4u:6u));
    const auto src=(pair?5u:4u)+profitable,dst=pair?(src%2?src+1:src-1):(src%2?src-1:src+1);
    CHECK(i==(pair?pair_ids[profitable]:star_ids[profitable])&&moves[i].src==src&&moves[i].dst==dst&&moves[i].score==score-1&&!moves[i].ua);++profitable;}
  CHECK(valid==(pair?66u:56u)&&profitable==(pair?4u:6u));}
void literals(){oa::trajectory expected{};REQUIRE(oa::ladder(false,1,expected));const auto& s=expected.stages[0];CHECK(expected.baselines==1&&expected.alternatives==2&&s.pairs==20&&s.valid==12&&
    s.baseline==4&&!s.ua&&s.moves[0].index==6&&s.moves[0].src==4&&s.moves[0].dst==7&&s.moves[1].index==15&&s.moves[1].src==7&&s.moves[1].dst==4&&
    expected.output.nodes==17&&expected.output.count==26&&expected.output.mutations==18);
  bool reverse{};for(uint64_t e=0;e<expected.output.count;++e)if(expected.output.edges[e].parent==14&&expected.output.edges[e].child==7)reverse=fc::bits(expected.output.edges[e].weight)==fc::bits(1);
  CHECK(reverse);strict(false);strict(true);for(unsigned final=0;final<2;++final){const auto m=ragged(final);uint64_t mutations{};
    for(uint64_t e=0;e<m.edges;++e)for(unsigned p=0;p<3;++p)mutations+=m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p];
    CHECK(m.nodes==(final?18u:12u)&&m.edges==(final?53u:19u)&&mutations==(final?29u:11u));}}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_prepared_publish_report prepared{};
  if(!w.load("source",path,source,e)||!w.begin_merger("builder",source,h,begin,e)||!w.drop_graph(source,e)||!w.publish_merger_prepared("oracle",h,held.h[0],prepared,e))return false;
  for(unsigned i=1;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
larch3::automatic_round_options policy(unsigned lanes){larch3::automatic_round_options p{};p.move_policy=larch3::automatic_move_policy::all_profitable;p.explicit_scan_lanes=true;
  p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;p.sampling_policy=minimum_sampling_policy::full_minimum_trees;
  p.selection.switch_after=__UINT64_MAX__;p.selection.radius=2;p.selection.pair_cap=128;p.radii.max_stages=1;
  auto& s=p.radii.scoring;s.delta_ceiling=-1;s.max_moves=0;s.query_bytes=0;s.scan_lanes=1;s.evaluation_lanes=lanes;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;return p;}
void weighted_zero(const larch3::resident_merger_auto_best_report& d){CHECK(!d.shortlist_applied&&!d.shortlist_limit&&!d.evaluation_complete&&!d.captured&&!d.partition_prefix&&!d.queries&&
  !d.evaluation_batches_attempted&&!d.evaluation_batches_verified&&!d.evaluation_batches_completed&&!d.evaluation_last.eligible&&!d.evaluation_last.batch.started);
  for(unsigned i=0;i<4;++i)CHECK(!d.evaluated[i]&&!d.negative[i]&&!d.selected_count[i]&&!d.cost_last[i].attempted&&!d.query[i].limit_bytes&&!d.query[i].current_bytes);}
void closed(const larch3::resident_merger_auto_rounds_report& n){const auto& d=n.last.last;const auto& c=d.common;weighted_zero(d);CHECK(!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes&&
  !c.controller.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&!d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes);
  for(uint64_t i=0;i<n.count;++i)CHECK(!n.initial_trees[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes);}
void history(const merge_metrics& m,uint64_t graphs,uint64_t nodes,uint64_t edges,uint64_t dn,uint64_t de){CHECK(m.graphs_added==graphs&&m.add_calls==graphs&&m.add_successes==graphs&&!m.add_failures&&m.source_nodes==nodes&&m.source_edges==edges&&m.duplicate_nodes==dn&&m.duplicate_edges==de);}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,bool mixed,error& e){for(auto source:held.h)REQUIRE(w.drop_graph(source,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report prepared{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,prepared,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};
  oa::trajectory fixed{};REQUIRE(oa::ladder(false,1,fixed));const auto exact=[&](const graph& g){return mixed?wr::science(g,ragged(true),scratch,e,'h'):
    ac::science(g,fixed.output)&&validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);};
  const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(exact(*g));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(exact(*g)&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.encoded_bytes==encoded.bytes_written&&!unlink(path));}
void two_rows(const char* path,const char* directory,unsigned lanes,uint64_t& serial_reservation){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,2,policy(lanes),n,e));const auto& d=n.last.last;const auto& c=d.common;
    const uint64_t calls=lanes==1?2u:1u;CHECK(n.completed&&n.completed_iterations==1&&n.observed_pre_iteration_objective==5&&n.baseline_added==2&&n.alternatives_added==4&&n.public_add_attempts==6&&
      n.status.nodes==17&&n.status.edges==26&&!n.refresh_completed&&n.last.stages[0].import_batches==calls&&!n.last.stages[0].evaluation_batches&&
      c.replay_batches_attempted==calls&&c.replay_batches_verified==calls&&c.replay_batches_completed==calls&&c.last.rank==1&&c.last.eligible==2);
    for(unsigned i=0;i<2;++i){const auto& scan=c.phase.jobs[i].search;CHECK(n.initial.rows[i].id==12+i&&n.initial.rows[i].score==4&&!n.initial.rows[i].ua_score&&
      scan.pairs==20&&scan.scored_pairs==12&&scan.profitable_pairs==2&&scan.ranked_moves==2&&c.last.jobs[i].selected.candidate_index==15&&
      c.last.jobs[i].selected.src==7&&c.last.jobs[i].selected.dst==4&&c.last.jobs[i].assignment.verified&&c.last.jobs[i].assignment.added);}
    const auto& b=d.evaluation_waves;if(lanes==1){serial_reservation=n.reserved_bytes;CHECK(!b.lanes&&!b.generated&&!b.working.owners&&!b.assigned.owners&&c.last.batch.started);}
    else{CHECK(n.reserved_bytes==serial_reservation+80*mib&&b.lanes==4&&b.lane_reserved_bytes==80*mib&&b.attempted==1&&b.verified==1&&b.completed==1&&
      b.initialized_lanes==4&&b.submitted==4&&b.succeeded==4&&!b.failed&&!b.cancelled&&b.generated==4&&!b.queries&&!b.evaluated&&b.last_count==4&&
      b.last_row==1&&b.last_source_id==13&&!b.last_generation&&b.working.owners==4&&b.assigned.owners==4&&!c.last.batch.started);
      constexpr uint64_t rows[]{0,1,0,1},ranks[]{0,0,1,1},ids[]{6,6,15,15};for(unsigned i=0;i<4;++i){const auto& lane=b.last[i];CHECK(lane.initialized&&lane.row==rows[i]&&lane.source_id==12+rows[i]&&
        !lane.generation&&lane.rank==ranks[i]&&lane.native_pairs==20&&lane.replay.selected.candidate_index==ids[i]&&lane.replay.selected.score==3&&!lane.replay.selected.ua_score&&
        lane.replay.begun&&lane.replay.rolled_back&&lane.replay.assignment.verified&&lane.replay.assignment.add_attempted&&lane.replay.assignment.added&&!lane.term.attempted&&
        lane.working.trial_started==1&&lane.working.trial_rolled_back==1&&!lane.working.trial_committed);}}
    history(n.merge,7,71,66,48,40);closed(n);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,false,e);
  }CHECK(!main.current());}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* output,error& e){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){fprintf(stderr,"ALL batch command error %u/%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message);return false;}
  CHECK(d.committed_commands==1);return true;}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);if(!p)return false;p+=strlen(needle);
  if(*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[16384],uint64_t index=__UINT64_MAX__){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' '&&(index==__UINT64_MAX__||number(line,"index",index)))return true;}return false;}
void mixed_script(const char* path,const char* directory){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    CHECK(wr::science(*source,ragged(),scratch,e,'h'));mt::worlds worlds{};REQUIRE(worlds.enumerate(*source));CHECK(worlds.count==2&&worlds.minimum()==5);
    constexpr uint64_t scores[]{5,5,6,5};mt::tree sampled[4]{};
    for(uint64_t i=0;i<4;++i){REQUIRE(mt::oracle(*source,worlds,1979,12+i,sampled[i],false));CHECK(sampled[i].cost==scores[i]&&sampled[i].draws==1);}
    fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend frontend{parse};FILE* output=tmpfile();REQUIRE(output&&submit(frontend,w,
      "merger_optimize(builder,1979,12,4,sampling(all_local,33554432,33554432),rounds(all_profitable,1,4,1,128,0,execution(1,4,4194304,16777216)));",output,e));
    char line[16384]{};REQUIRE(find(output,"merger_optimize",line));CHECK(number(line,"move_policy",1)&&number(line,"count",4)&&number(line,"baseline_added",4)&&number(line,"alternatives_added",18)&&
      number(line,"cumulative_graphs_added",23)&&number(line,"cumulative_source_nodes",265)&&number(line,"cumulative_source_edges",250)&&number(line,"cumulative_duplicate_nodes",225)&&number(line,"cumulative_duplicate_edges",197)&&
      number(line,"last_all_profitable_pairs",18)&&number(line,"last_all_selected_records",18)&&number(line,"last_all_replay_batches_completed",5)&&number(line,"last_all_replay_ordinal",5)&&
      number(line,"last_candidate_wave_completed",5)&&number(line,"last_candidate_wave_generated",18)&&number(line,"last_candidate_wave_queries",0)&&number(line,"last_candidate_wave_evaluated",0)&&
      number(line,"last_candidate_wave_row",2)&&number(line,"last_candidate_wave_source_id",14)&&number(line,"last_candidate_wave_count",2)&&
      number(line,"last_candidate_wave_working_owners",4)&&number(line,"last_candidate_wave_output_owners",4)&&
      number(line,"last_candidate_wave_working_current_bytes",0)&&number(line,"last_candidate_wave_output_current_bytes",0));
    for(unsigned lane=0;lane<2;++lane){char key[128]{};const auto field=[&](const char* suffix,uint64_t value){snprintf(key,sizeof key,"last_candidate_wave_lane%u_%s",lane,suffix);return number(line,key,value);};
      CHECK(field("row",2)&&field("source_id",14)&&field("generation",0)&&field("rank",4+lane)&&field("native_pairs",56)&&field("candidate_index",48+7*lane)&&
        field("score",5)&&field("assigned_score",5)&&field("added",1)&&field("term_attempted",0));}
    REQUIRE(find(output,"merger_optimize_stage",line));CHECK(number(line,"evaluated",0)&&number(line,"negative",0)&&number(line,"selected",0)&&number(line,"import_batches",5)&&
      number(line,"pairs",260)&&number(line,"scored_pairs",254)&&number(line,"alternatives_added",18));
    for(uint64_t i=0;i<4;++i){REQUIRE(find(output,"merger_optimize_initial",line,i));CHECK(number(line,"id",12+i)&&number(line,"fitch_score",scores[i])&&number(line,"fitch_ua_score",0)&&
      number(line,"sampled_mutations",scores[i])&&number(line,"sample_rng_draws",1)&&number(line,"tree_current_bytes",0));}
    fclose(output);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,true,e);
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-all-batch-waves-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i?fc::emit(ragged(),g,{.memory=&memory},e):ac::ct::emit(g,{.memory=&memory},e);if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  uint64_t serial_reservation{};two_rows(paths[0],directory,1,serial_reservation);two_rows(paths[0],directory,4,serial_reservation);mixed_script(paths[1],directory);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("ALL COUNT2/4 packets preserve ordinal-row imports, reverse weight minima, ragged sources and source-free literal payloads");return failures?1:0;}
