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
void check(bool v,int line){if(!v){fprintf(stderr,"fanout K50 science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
// Independent roles: the original star; an AG endpoint; CC; GG with the old
// AG graft suppressed; GG nested inside AGG; and (only K>=6) TT. Every root
// partition is explicit. Reversed CC/TT occurrences retain minimum weights1.
fc::model literal(unsigned moves=0){fc::model m{};m.nodes=moves?(moves==4?18:20):10;
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);}fc::add(m,0,1,0,-0.0f);
  for(unsigned i=2;i<10;++i)fc::add(m,1,i,i-2,float(i));if(!moves)return m;
  m.state[12][0]=1;m.state[14][0]=2;
  const auto root=[&](uint64_t id,const uint64_t* children,const float* weights,unsigned count){fc::add(m,0,id,0,-0.0f);for(unsigned i=0;i<count;++i)fc::add(m,id,children[i],i,weights[i]);};
  constexpr uint64_t ag[]{3,4,5,7,8,9,10},cc[]{3,7,8,9,10,12},gg[]{2,3,4,5,8,9,14},agg[]{3,4,5,8,9,16},tt[]{3,4,5,7,10,18};
  constexpr float agw[]{3,4,5,7,8,9,1},ccw[]{3,7,8,9,1,1},ggw[]{1,3,4,5,8,9,1},aggw[]{3,4,5,8,9,1},ttw[]{3,4,5,7,1,1};
  root(11,ag,agw,7);fc::add(m,10,2,0,1);fc::add(m,10,6,1,1);root(13,cc,ccw,6);fc::add(m,12,4,0,1);fc::add(m,12,5,1,1);
  root(15,gg,ggw,7);fc::add(m,14,6,0,1);fc::add(m,14,7,1,1);root(17,agg,aggw,6);fc::add(m,16,2,0,1);fc::add(m,16,14,1,1);
  if(moves!=4){m.state[18][0]=3;root(19,tt,ttw,6);fc::add(m,18,8,0,1);fc::add(m,18,9,1,1);}return m;}
wt::model initial(){const auto source=literal();wt::model m{};m.slots=m.count=m.source_nodes=source.nodes;m.edge_slots=source.edges;
  for(uint64_t n=0;n<source.nodes;++n){m.active[n]=n;auto& v=m.nodes[n];v.active=true;v.kind=!n?node_kind::ua:source.name[n]?node_kind::leaf:node_kind::inner;
    for(unsigned s=0;s<3;++s)v.bases[s]=source.state[n][s];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return m;}
constexpr uint64_t ids[]{16,24,35,45,50,58},src[]{4,5,6,7,8,9},dst[]{5,4,7,6,9,8};
struct truth{wt::model endpoint{};cp::step walk{};uint64_t nodes[6]{},edges[6]{};
  bool initialize(){endpoint=initial();uint64_t rng=wt::keyed(1979,16),spent{};if(!cp::advance(endpoint,rng,spent,{2,128,1,1979,0,0},walk)||spent||!walk.scan.committed)return false;
    wt::pair pairs[wt::pair_capacity]{};size_t count{};if(!endpoint.enumerate(2,pairs,count)||count!=68)return false;uint64_t n{},valid{};
    for(uint64_t i=0;i<count;++i){const auto& p=pairs[i];if(!p.valid)continue;++valid;if(p.score<walk.score){if(n==6||i!=ids[n]||p.src!=src[n]||p.dst!=dst[n]||p.score!=5||p.ua)return false;
        auto candidate=endpoint;candidate.apply(p.src,p.dst);nodes[n]=candidate.count;edges[n]=candidate.count-1;++n;}}
    return valid==66&&n==6;}};
uint64_t minimum(const fc::model& m,uint64_t node){uint64_t total{};bool seen[fc::node_cap]{};
  for(uint64_t e=0;e<m.edges;++e)if(m.arcs[e].parent==node&&!seen[m.arcs[e].clade]){const auto clade=m.arcs[e].clade;seen[clade]=true;uint64_t best=__UINT64_MAX__;
    for(uint64_t k=0;k<m.edges;++k)if(m.arcs[k].parent==node&&m.arcs[k].clade==clade){const auto child=m.arcs[k].child;auto cost=minimum(m,child);
      for(unsigned s=0;s<3;++s)cost+=m.state[node][s]!=m.state[child][s];if(cost<best)best=cost;}total+=best;}return total;}
void literals(){truth t{};REQUIRE(t.initialize());const auto& s=t.walk.scan;CHECK(s.count==56&&s.scored==56&&s.eligible==56&&s.improving==6&&s.ties==50&&!s.worse&&s.ordinal==28&&s.chosen==28&&
    s.pairs[28].src==6&&s.pairs[28].dst==2&&s.initial_rng==8210429923199636609ULL&&s.final_rng==1164400668813283478ULL&&s.draws==1&&t.walk.score==6&&!t.walk.ua&&
    t.endpoint.count==11&&t.endpoint.slots==67&&t.endpoint.edge_slots==180);for(unsigned i=0;i<6;++i)CHECK(t.nodes[i]==(i==2?11u:12u)&&t.edges[i]+1==t.nodes[i]);
  constexpr unsigned limits[]{4,6};for(auto k:limits){const auto m=literal(k);uint64_t mutations{};for(uint64_t e=0;e<m.edges;++e)for(unsigned s=0;s<3;++s)mutations+=m.state[m.arcs[e].parent][s]!=m.state[m.arcs[e].child][s];
    CHECK(m.nodes==(k==4?18u:20u)&&m.edges==(k==4?47u:56u)&&mutations==(k==4?26u:30u)&&minimum(m,0)==5);}}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(unsigned workers){auto o=larch3_test::options(storage_backend::cdra,workers);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,r,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& f,const graph& g){bool same=f.count==fitch_test::frozen::size(g);if(same)f.transfer(g,nullptr,same);
  return same&&f.live==g.memory->current()&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
void history(const merge_metrics& m,uint64_t moves,bool automatic){const bool four=moves==4;CHECK(m.graphs_added==(four?7u:9u)+(automatic?2:0)&&m.source_nodes==(four?78u:102u)+(automatic?20:0)&&
    m.source_edges==(four?71u:93u)+(automatic?18:0)&&m.duplicate_nodes==(four?54u:74u)+(automatic?18:0)&&m.duplicate_edges==(four?24u:37u)+(automatic?18:0)&&!m.add_failures);}
bool number(const char* line,const char* key,uint64_t value){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;p+=strlen(pattern);char* end{};
  const auto actual=strtoull(p,&end,10);return end>p&&actual==value&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;
    if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits=1){larch3::dispatch_result d{};
  return f.begin(text(command),e)&&f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,out,d,e)&&d.committed_commands==commits;}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,uint64_t moves,bool automatic,error& e){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};larch3::object_handle owned{},restored{};REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));history(p.common.merge,moves,automatic);
  CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};const auto expected=literal(moves);const auto exact=[&](const graph& g){return wr::science(g,expected,scratch,e,'h');};
  const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(exact(*g));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(exact(*g)&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));}
larch3::automatic_run_options policy(uint64_t moves){larch3::automatic_run_options p{};p.total_iterations=3;auto& r=p.rounds;r.sample_seed=1979;r.max_iterations=r.patience=1;r.source_bytes=r.initial_tree_bytes=32*mib;
  r.sampling_policy=minimum_sampling_policy::full_minimum_trees;r.selection.switch_after=__UINT64_MAX__;r.selection.radius=2;r.selection.pair_cap=128;r.radii.max_stages=1;r.explicit_scan_lanes=true;
  auto& s=r.radii.scoring;s.parsimony_coefficient=0;s.novelty_coefficient=1;s.delta_ceiling=-1;s.max_moves=1;s.query_bytes=16*mib;
  auto& d=p.drift;d.enabled=true;d.sample_seed=1979;d.objective_source_bytes=32*mib;d.walk={2,128,1,1979,0,0};d.fanout={2,128,moves};return p;}
void automatic(const char* path,const char* directory,uint64_t moves,unsigned workers){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options(workers)};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes();auto p=policy(moves);larch3::resident_merger_auto_chunk_report first{},last{};REQUIRE(w.begin_merger_automatic(h,12,p,first,e)&&w.step_merger_automatic(h,1,last,e));
    CHECK(first.completed&&first.after.next_iteration==1&&first.after.public_add_attempts==1&&!first.work.attempted_drifts&&last.completed&&last.first_iteration==1&&last.after.next_iteration==2&&!last.after.terminal&&last.after.pending_resume&&
      last.after.best_observed_objective==6&&!last.after.idle_iterations&&last.after.public_add_attempts==(moves==4?8u:10u));const auto& work=last.work;const auto& n=work.rounds;const auto& t=work.attempts[0][0];const auto& row=work.last[0];
    CHECK(n.completed_iterations==1&&n.iterations[0].start==13&&n.observed_pre_iteration_objective==6&&n.baseline_added==1&&!n.alternatives_added&&work.attempted_drifts==1&&work.completed_drifts==1&&work.escapes==1&&
      t.iteration==1&&t.start==16&&t.entry_objective==6&&t.post_objective==5&&t.escaped&&!t.resumed&&t.baseline_added==1&&t.endpoint_added==1&&!t.checkpoint_added&&t.alternatives_added==(moves==4?4u:6u)&&
      row.id==16&&row.initial_score==6&&row.score==6&&!row.ua_score&&row.accepted_steps==1&&row.neutral_commits==1&&!row.profitable_commits&&!row.worsening_spent&&row.last.chosen_index==28&&row.last.src==6&&row.last.dst==2&&
      row.initial_rng_state==8210429923199636609ULL&&row.final_rng_state==1164400668813283478ULL&&row.rng_draws==1&&row.fanout_ranked==(moves==4?4u:6u)&&row.fanout_added==row.fanout_ranked&&
      work.objective.completed&&work.objective.preparation.minimum_mutations==5&&!work.objective.source.current_bytes&&!work.objective.controller.current_bytes);history(n.merge,moves,true);
    larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));CHECK(status.ready&&status.usable&&!status.stale&&status.state.operation.drift.fanout.max_moves==moves&&status.state.progress.pending_resume);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*input));publish(w,h,held,directory,moves,true,e);
    FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_chunk_response(out,"copied",false,last));char line[16384]{};REQUIRE(find(out,"optimizer_drift_policy",line));CHECK(number(line,"fanout_max_moves",moves));
    REQUIRE(find(out,"optimizer_drift_attempt",line));CHECK(number(line,"start",16)&&number(line,"entry_objective",6)&&number(line,"post_objective",5)&&number(line,"alternatives_added",moves==4?4:6));fclose(out);
  }CHECK(!main.current()&&!parse.current());}
void tail(FILE* out,bool checkpoints,uint64_t moves){char line[16384]{},tag[96]{};snprintf(tag,sizeof tag,"merger_walk%s_fanout",checkpoints?"_checkpoints":"");REQUIRE(find(out,tag,line));
  CHECK(number(line,"max_moves",moves)&&number(line,"baseline_added",1)&&number(line,"fanout_ranked_moves",6)&&number(line,"alternatives_added",6)&&number(line,"after_nodes",20)&&number(line,"after_edges",56)&&
    number(line,"cumulative_graphs_added",9)&&number(line,"cumulative_source_nodes",102)&&number(line,"cumulative_source_edges",93)&&number(line,"source_current_bytes",0)&&number(line,"controller_current_bytes",0));
  snprintf(tag,sizeof tag,"merger_walk%s_fanout_scan",checkpoints?"_checkpoints":"");REQUIRE(find(out,tag,line));CHECK(number(line,"id",16)&&number(line,"pairs",68)&&number(line,"scored_pairs",66)&&number(line,"profitable_pairs",6)&&number(line,"ranked_moves",6));
  REQUIRE(!fseek(out,0,SEEK_SET));bool seen[50]{};uint64_t ranks{},records{};char rank_tag[96]{},move_tag[96]{};snprintf(rank_tag,sizeof rank_tag,"merger_walk%s_fanout_rank ",checkpoints?"_checkpoints":"");snprintf(move_tag,sizeof move_tag,"merger_walk%s_fanout_move ",checkpoints?"_checkpoints":"");
  while(fgets(line,sizeof line,out)){if(!strncmp(line,rank_tag,strlen(rank_tag)))++ranks;else if(!strncmp(line,move_tag,strlen(move_tag))){unsigned rank{};const auto* p=strstr(line," rank=");REQUIRE(p&&sscanf(p," rank=%u",&rank)==1&&rank<moves&&!seen[rank]);seen[rank]=true;++records;
      CHECK(number(line,"id",16)&&number(line,"eligible",rank<6)&&number(line,"assignment_attempted",rank<6)&&number(line,"assignment_verified",rank<6)&&number(line,"added",rank<6));
      if(rank<6)CHECK(number(line,"candidate_index",ids[rank])&&number(line,"src",src[rank])&&number(line,"dst",dst[rank])&&number(line,"selected_score",5)&&number(line,"assignment_score",5)&&number(line,"assigned_nodes",rank==2?11:12));}}
  CHECK(ranks==moves&&records==moves);}
void direct(const char* path,const char* directory,bool scripted,bool checkpoints,unsigned workers){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options(workers)};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_walk_fanout_report native{};FILE* out=tmpfile();REQUIRE(out);
    if(!scripted){REQUIRE(w.walk_merger_fanout(h,1979,16,1,{2,128,1,1979,0,0},{2,128,6},native,e));const auto& c=native.common;const auto& f=native.fanout;CHECK(c.completed&&c.baseline_added==1&&c.endpoint_added==1&&f.completed&&f.ranked_moves==6&&f.alternatives_added==6&&
        c.phase.jobs[0].search.accepted_steps==1&&c.phase.jobs[0].search.neutral_commits==1&&c.phase.jobs[0].search.last.src==6&&c.phase.jobs[0].search.last.dst==2&&f.jobs[0].search.pairs==68&&f.jobs[0].search.scored_pairs==66&&
        !c.source_budget.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes);history(c.merge,6,false);
      for(unsigned k=0;k<6;++k){const auto& a=f.rank[k].jobs[0];CHECK(f.rank[k].rank==k&&f.rank[k].eligible==1&&a.selected.candidate_index==ids[k]&&a.assignment.verified&&a.assignment.added&&a.assignment.score==5&&a.assignment.nodes==(k==2?11u:12u));}}
    else{larch3::command_frontend frontend{parse};const auto* command=checkpoints?"merger_walk_checkpoints_fanout(builder,1979,1979,16,1,2,128,search(1,0,0,25+25));":"merger_walk_fanout(builder,1979,1979,16,1,2,128,search(1,0,0,25+25));";
      REQUIRE(submit(frontend,w,command,out,e));tail(out,checkpoints,50);}fclose(out);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*input));publish(w,h,held,directory,6,false,e);
    if(!scripted){out=tmpfile();REQUIRE(out&&larch3::write_merger_walk_fanout_response(out,"copied",native));tail(out,false,6);fclose(out);}
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-fanout-k50-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(literal(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  automatic(path,directory,4,1);automatic(path,directory,50,4);direct(path,directory,false,false,1);direct(path,directory,true,false,4);direct(path,directory,true,true,1);
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("reachable neutral drift endpoint retains six strict alternatives through native K6/K50, automatic continuation and authored fanout/checkpoints with exact source-free payloads");return failures?1:0;}
