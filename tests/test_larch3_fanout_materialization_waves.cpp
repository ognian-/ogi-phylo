#include "weighted_radii_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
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
void check(bool v,int line){if(!v){fprintf(stderr,"fanout materialization science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model source(bool clustered=false){fc::model m{};m.nodes=clustered?11:10;fc::add(m,0,1,0,-0.0f);
  if(!clustered){for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}}
  else{m.name[2]='a';m.name[3]='b';m.name[9]='c';m.name[10]='d';m.state[4][0]=m.state[9][0]=m.state[10][0]=1;
    for(unsigned i=5;i<9;++i){m.name[i]=uint8_t('e'+i-5);m.state[i][0]=i<7?2:3;}constexpr float weights[]{2,3,1,6,7,8,9};
    for(unsigned i=0;i<7;++i)fc::add(m,1,2+i,i,weights[i]);fc::add(m,4,9,0,1);fc::add(m,4,10,1,1);}return m;}
// Canonical descendant-partition clades are explicit, with each weight paired
// to its semantic child. The second endpoint needs the appended graft66.
fc::model literal(bool mapped){auto m=source();m.nodes=mapped?18:20;
  const auto root=[&](uint64_t id,const uint64_t* children,const float* weights,unsigned n){fc::add(m,0,id,0,-0.0f);for(unsigned i=0;i<n;++i)fc::add(m,id,children[i],i,weights[i]);};
  if(!mapped){m.state[12][0]=1;m.state[14][0]=2;m.state[18][0]=3;
    constexpr uint64_t ag[]{10,3,4,5,7,8,9},cc[]{10,3,12,7,8,9},gg[]{2,3,4,5,14,8,9},agg[]{16,3,4,5,8,9},tt[]{10,3,4,5,7,18};
    constexpr float agw[]{1,3,4,5,7,8,9},ccw[]{1,3,1,7,8,9},ggw[]{1,3,4,5,1,8,9},aggw[]{1,3,4,5,8,9},ttw[]{1,3,4,5,7,1};
    root(11,ag,agw,7);fc::add(m,10,2,0,1);fc::add(m,10,6,1,1);root(13,cc,ccw,6);fc::add(m,12,4,0,1);fc::add(m,12,5,1,1);
    root(15,gg,ggw,7);fc::add(m,14,6,0,1);fc::add(m,14,7,1,1);root(17,agg,aggw,6);fc::add(m,16,2,0,1);fc::add(m,16,14,1,1);
    root(19,tt,ttw,6);fc::add(m,18,8,0,1);fc::add(m,18,9,1,1);
  }else{constexpr unsigned interiors[]{10,12,13,15,16,17};for(auto n:interiors)m.state[n][0]=1;
    constexpr uint64_t endpoint[]{2,3,4,10,6,7,9},common[]{2,3,13,6,7,9};constexpr float ew[]{2,3,4,1,6,7,9},cw[]{2,3,1,6,7,9};
    root(11,endpoint,ew,7);fc::add(m,10,5,0,1);fc::add(m,10,8,1,1);root(14,common,cw,6);
    fc::add(m,13,12,0,1);fc::add(m,13,8,1,1);fc::add(m,12,4,0,1);fc::add(m,12,5,1,1);
    fc::add(m,14,16,2,1);fc::add(m,16,15,0,1);fc::add(m,16,5,1,1);fc::add(m,15,4,0,1);fc::add(m,15,8,1,1);
    fc::add(m,14,17,2,1);fc::add(m,17,4,0,1);fc::add(m,17,10,1,1);
  }return m;}
fc::model blocked_literal(){auto m=source(true);m.nodes=15;m.state[12][0]=2;m.state[14][0]=3;
  const uint64_t gg[]{2,3,4,12,7,8},tt[]{2,3,4,5,6,14};const float gw[]{2,3,1,1,8,9},tw[]{2,3,1,6,7,1};
  fc::add(m,0,11,0,-0.0f);fc::add(m,0,13,0,-0.0f);for(unsigned i=0;i<6;++i){fc::add(m,11,gg[i],i,gw[i]);fc::add(m,13,tt[i],i,tw[i]);}
  fc::add(m,12,5,0,1);fc::add(m,12,6,1,1);fc::add(m,14,7,0,1);fc::add(m,14,8,1,1);return m;}
wt::model initial(bool clustered=false){const auto s=source(clustered);wt::model m{};m.slots=m.count=m.source_nodes=s.nodes;m.edge_slots=s.edges;
  for(uint64_t n=0;n<s.nodes;++n){m.active[n]=n;auto& out=m.nodes[n];out.active=true;out.kind=!n?node_kind::ua:s.name[n]?node_kind::leaf:node_kind::inner;for(unsigned p=0;p<3;++p)out.bases[p]=s.state[n][p];}
  for(uint64_t e=0;e<s.edges;++e){const auto& a=s.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return m;}
struct truth{wt::model endpoint{};cp::step step{};radius_spr_rank ranks[50]{};uint64_t count{},id{},kept{},scored{},scan_edges{},range_valid[4]{},range_edges[4]{},nodes[6]{},edges[6]{};
  bool collect(){
    wt::pair pairs[wt::pair_capacity]{};size_t size{};if(!endpoint.enumerate(2,pairs,size)||size!=68)return false;
    for(uint64_t i=0;i<size;++i){const auto& p=pairs[i];if(!p.valid)continue;++scored;++range_valid[i/17];const uint64_t added=endpoint.nodes[endpoint.nodes[p.src].parent].degree==2?4:3;scan_edges+=added;range_edges[i/17]+=added;if(p.score>=step.score)continue;if(count==50)return false;
      radius_spr_rank r{.candidate_index=i,.src=p.src,.dst=p.dst,.lca=p.lca,.score=p.score,.ua_score=p.ua};uint64_t at=count++;
      while(at){const auto& a=ranks[at-1];if(a.score<r.score||(a.score==r.score&&(a.src<r.src||(a.src==r.src&&a.dst<r.dst))))break;ranks[at]=a;--at;}ranks[at]=r;}
    for(uint64_t k=0;k<kept;++k){auto m=endpoint;m.apply(ranks[k].src,ranks[k].dst);nodes[k]=m.count;edges[k]=m.count-1;}return true;}
  bool initialize(bool mapped,bool keep_history=true){endpoint=initial();id=mapped?24:16;kept=mapped?3:6;uint64_t rng=wt::keyed(1979,id),spent{};
    return cp::advance(endpoint,rng,spent,{2,128,1,1979,0,0},step,keep_history)&&step.scan.committed&&!spent&&collect();}
  bool blocked(bool keep_history=true){endpoint=initial(true);id=1;kept=4;uint64_t rng=wt::keyed(1979,id),spent{};
    return cp::advance(endpoint,rng,spent,{2,128,1,1979,1,0},step,keep_history)&&step.blocked&&!step.scan.committed&&!spent&&collect();}};
void literals(){constexpr uint64_t ids[]{16,24,35,45,50,58},src[]{4,5,6,7,8,9},dst[]{5,4,7,6,9,8};
  for(unsigned family=0;family<2;++family){truth t{};REQUIRE(t.initialize(family));const auto& w=t.step.scan;CHECK(w.count==56&&w.scored==56&&w.eligible==56&&w.draws==1&&w.chosen==(family?26u:28u)&&
      w.pairs[w.chosen].src==(family?5u:6u)&&w.pairs[w.chosen].dst==(family?8u:2u)&&t.step.score==6&&!t.step.ua&&t.endpoint.count==11&&t.endpoint.slots==67&&t.endpoint.edge_slots==180&&t.count==(family?12u:6u));
    for(uint64_t k=0;k<t.kept;++k){const auto& r=t.ranks[k];CHECK(r.candidate_index==(family?23-k:ids[k])&&r.src==(family?4u:src[k])&&r.dst==(family?(k==0?5u:k==1?8u:66u):dst[k])&&r.lca==1&&r.score==5&&!r.ua_score&&
        t.nodes[k]==(family||k!=2?12u:11u));}const auto m=literal(family);uint64_t mutations{};
    for(uint64_t e=0;e<m.edges;++e)for(unsigned p=0;p<3;++p)mutations+=m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p];
    CHECK(m.nodes==(family?18u:20u)&&m.edges==(family?38u:56u)&&mutations==(family?20u:30u));}
  truth z{};REQUIRE(z.blocked());const auto& s=z.step.scan;CHECK(s.count==68&&s.scored==66&&s.eligible==66&&s.ordinal==57&&s.chosen==58&&s.pairs[58].src==9&&s.pairs[58].dst==6&&s.pairs[58].score==6&&
    s.initial_rng==4311698675401920370ULL&&s.final_rng==15712413494725118855ULL&&z.step.score==5&&!z.step.ua&&z.count==4);constexpr uint64_t blocked_ids[]{27,35,45,53};
  for(unsigned k=0;k<4;++k)CHECK(z.ranks[k].candidate_index==blocked_ids[k]&&z.ranks[k].src==5+k&&z.ranks[k].dst==(k%2?4+k:6+k)&&z.ranks[k].score==4&&!z.ranks[k].ua_score);
  const auto m=blocked_literal();uint64_t mutations{};for(uint64_t e=0;e<m.edges;++e)for(unsigned p=0;p<3;++p)mutations+=m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p];CHECK(m.nodes==15&&m.edges==28&&mutations==13);}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(unsigned workers){auto o=larch3_test::options(storage_backend::cdra,workers);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,r,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& f,const graph& g){bool same=f.count==fitch_test::frozen::size(g);if(same)f.transfer(g,nullptr,same);
  return same&&f.live==g.memory->current()&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
void history(const merge_metrics& m,bool mapped,bool automatic,bool blocked=false){CHECK(m.graphs_added==(blocked?6u:mapped?6u:9u)+(automatic?2:0)&&m.source_nodes==(blocked?70u:mapped?67u:102u)+(automatic?20:0)&&
    m.source_edges==(blocked?64u:mapped?61u:93u)+(automatic?18:0)&&m.duplicate_nodes==(blocked?50u:mapped?44u:74u)+(automatic?18:0)&&m.duplicate_edges==(blocked?36u:mapped?23u:37u)+(automatic?18:0)&&!m.add_failures);}
bool number(const char* line,const char* key,uint64_t expected){char pattern[128]{};snprintf(pattern,sizeof pattern," %s=",key);const auto* p=strstr(line,pattern);if(!p)return false;p+=strlen(pattern);char* end{};
  const auto actual=strtoull(p,&end,10);return end>p&&actual==expected&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[32768]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;
    if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits=1){larch3::dispatch_result r{};
  return f.begin(text(command),e)&&f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,out,r,e)&&r.committed_commands==commits;}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,bool mapped,bool automatic,error& e,bool blocked=false){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};larch3::object_handle owned{},restored{};REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));history(p.common.merge,mapped,automatic,blocked);
  CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};const auto expected=blocked?blocked_literal():literal(mapped);const auto exact=[&](const graph& g){return wr::science(g,expected,scratch,e,'h');};
  const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(exact(*g));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);CHECK(exact(*g)&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));}
larch3::fanout_materialization_options bank(unsigned lanes=4){return lanes==1?larch3::fanout_materialization_options{}:larch3::fanout_materialization_options{lanes,4*mib,16*mib};}
void scanned(const larch3::resident_fanout_scan_report& p,const truth& t,bool active=true){if(!active){CHECK(!p.attempted&&!p.batch.started);return;}const auto& s=p.native.scan;
  CHECK(p.attempted&&p.source_id==t.id&&p.native.journal_complete&&p.native.active_lanes==4&&p.native.initialized_lanes==4&&s.complete&&s.baseline_score==t.step.score&&!s.baseline_ua_score&&
    s.pairs==68&&s.scored_pairs==66&&s.invalid_pairs==2&&s.profitable_pairs==t.count&&s.ranked_moves==t.kept&&s.query_count==67&&s.initial_nodes==11&&s.initial_edges==10&&
    s.initial_node_slots==t.endpoint.slots&&s.initial_edge_slots==t.endpoint.edge_slots&&!s.node_slots&&!s.edge_slots&&p.batch.started&&p.batch.submitted==4&&p.batch.succeeded==4&&p.batch.workers_used==4);
  for(unsigned i=0;i<4;++i){const auto& l=p.lanes[i];CHECK(l.initialized&&l.begin==17*i&&l.end==17*(i+1)&&l.status==sampling_job_status::succeeded&&l.scan.pairs==17&&l.scan.scored_pairs==t.range_valid[i]&&
      l.scan.query_count==t.range_valid[i]&&l.scan.initial_node_slots==11&&l.scan.initial_edge_slots==10&&l.scan.node_slots==11+t.range_valid[i]&&l.scan.edge_slots==10+t.range_edges[i]);}}
void waves(const larch3::resident_parallel_evaluation_report& w,const truth& t,unsigned workers,bool active=true){if(!active){CHECK(!w.lanes&&!w.attempted&&!w.generated&&!w.preparation_attempted&&!w.working.owners&&!w.assigned.owners);return;}
  const uint64_t last=t.kept>4?t.kept-4:t.kept,first=t.kept-last,calls=(t.kept+3)/4,used=workers<last?workers:last;
  CHECK(w.lanes==4&&w.lane_reserved_bytes==80*mib&&w.attempted==calls&&w.verified==calls&&w.completed==calls&&w.initialized_lanes==t.kept&&w.submitted==t.kept&&w.succeeded==t.kept&&w.generated==t.kept&&
    !w.failed&&!w.cancelled&&!w.queries&&!w.evaluated&&w.last_count==last&&!w.last_row&&w.last_source_id==t.id&&!w.last_stage&&!w.last_generation&&w.last_batch.started&&w.last_batch.submitted==last&&
    w.last_batch.succeeded==last&&w.last_batch.workers_used==used&&w.preparation_attempted==calls&&w.preparation_completed==calls&&w.preparation_submitted==t.kept&&w.preparation_succeeded==t.kept&&
    !w.preparation_failed&&!w.preparation_cancelled&&w.last_preparation_batch.started&&w.last_preparation_batch.submitted==last&&w.last_preparation_batch.succeeded==last&&w.last_preparation_batch.workers_used==used&&
    w.working.owners==4&&w.assigned.owners==4&&w.working.limit_bytes==16*mib&&w.assigned.limit_bytes==64*mib&&!w.working.current_bytes&&!w.assigned.current_bytes);
  for(uint64_t i=0;i<last;++i){const auto k=first+i;const auto& l=w.last[i];const auto& r=l.replay;const auto& p=l.preparation;CHECK(l.initialized&&!l.row&&l.source_id==t.id&&!l.generation&&l.rank==k&&l.native_pairs==68&&l.selected_count==t.kept&&
      r.eligible&&r.begun&&r.rolled_back&&r.selected.candidate_index==t.ranks[k].candidate_index&&r.selected.src==t.ranks[k].src&&r.selected.dst==t.ranks[k].dst&&r.selected.lca==t.ranks[k].lca&&r.assignment.verified&&r.assignment.added&&
      r.assignment.score==t.ranks[k].score&&!r.assignment.ua_score&&r.assignment.nodes==t.nodes[k]&&r.assignment.edges==t.edges[k]&&!l.term.attempted&&l.working.trial_started==1&&l.working.trial_rolled_back==1&&!l.working.trial_committed&&
      l.preparation_status==merge_preparation_status::succeeded&&p.attempted&&p.prepared&&p.scope==merge_preparation_scope::structural&&p.kind==merge_preparation_kind::complete&&p.source_nodes==t.nodes[k]&&p.source_edges==t.edges[k]&&
      p.structural_names==8&&p.structural_unique_names==8&&!p.boundary_entries&&l.prepared_add.attempted&&l.prepared_add.added&&l.prepared_add.structural&&!l.prepared_fragment.attempted);}
  for(uint64_t i=last;i<4;++i)CHECK(!w.last[i].initialized&&!w.last[i].replay.assignment.attempted&&!w.last[i].preparation.attempted);}
void wire(FILE* out,const char* tag,const truth& t,bool active=true){char line[32768]{};REQUIRE(find(out,tag,line));if(!active){CHECK(!strstr(line," fanout_materialization_")&&!strstr(line," fanout_parallel_scan_"));return;}
  const uint64_t last=t.kept>4?t.kept-4:t.kept,first=t.kept-last,calls=(t.kept+3)/4;
  CHECK(number(line,"fanout_materialization_lanes",4)&&number(line,"fanout_materialization_work_bytes",4*mib)&&number(line,"fanout_materialization_output_bytes",16*mib)&&number(line,"fanout_materialization_reserved_bytes",80*mib)&&
    number(line,"fanout_materialization_generated",t.kept)&&number(line,"fanout_materialization_attempted",calls)&&number(line,"fanout_materialization_completed",calls)&&number(line,"fanout_materialization_preparation_completed",calls)&&
    number(line,"fanout_materialization_preparation_succeeded",t.kept)&&number(line,"fanout_materialization_count",last)&&number(line,"fanout_materialization_source_id",t.id)&&
    number(line,"fanout_materialization_working_owners",4)&&number(line,"fanout_materialization_output_owners",4)&&number(line,"fanout_materialization_working_current_bytes",0)&&number(line,"fanout_materialization_output_current_bytes",0));
  CHECK(number(line,"fanout_parallel_scan_attempted",1)&&number(line,"fanout_parallel_scan_source_id",t.id)&&number(line,"fanout_parallel_scan_pairs",68)&&number(line,"fanout_parallel_scan_scored_pairs",66)&&
    number(line,"fanout_parallel_scan_query_count",67)&&number(line,"fanout_parallel_scan_ranked_moves",t.kept)&&number(line,"fanout_parallel_scan_initial_node_slots",t.endpoint.slots)&&number(line,"fanout_parallel_scan_node_slots",0)&&
    number(line,"fanout_parallel_scan_batch_submitted",4)&&number(line,"fanout_parallel_scan_batch_workers_used",4));
  for(unsigned i=0;i<4;++i){char key[128]{};snprintf(key,sizeof key,"fanout_parallel_scan_lane%u_begin",i);CHECK(number(line,key,17*i));
    snprintf(key,sizeof key,"fanout_parallel_scan_lane%u_scored_pairs",i);CHECK(number(line,key,t.range_valid[i]));}
  for(uint64_t i=0;i<last;++i){char key[128]{};snprintf(key,sizeof key,"fanout_materialization_lane%llu_dst",static_cast<unsigned long long>(i));CHECK(number(line,key,t.ranks[first+i].dst));
    snprintf(key,sizeof key,"fanout_materialization_lane%llu_candidate_index",static_cast<unsigned long long>(i));CHECK(number(line,key,t.ranks[first+i].candidate_index));}}
void direct(const char* path,const char* directory,bool mapped,unsigned lanes,unsigned workers,uint64_t& legacy_reservation,bool blocked=false){truth t{};REQUIRE(blocked?t.blocked(lanes==1):t.initialize(mapped,lanes==1));memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(workers)};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::resident_merger_walk_fanout_report r{};REQUIRE(w.walk_merger_fanout(h,1979,t.id,1,{2,128,1,1979,blocked?1u:0u,0},{2,128,t.kept},bank(lanes),r,e));
    const auto& c=r.common;const auto& f=r.fanout;const auto& walk=c.phase.jobs[0].search;CHECK(c.completed&&c.baseline_added==1&&c.endpoint_added==uint64_t(!blocked)&&f.completed&&f.ranked_moves==t.kept&&f.alternatives_added==t.kept&&
      f.jobs[0].search.pairs==68&&f.jobs[0].search.scored_pairs==66&&f.jobs[0].search.baseline_score==t.step.score&&!f.jobs[0].search.baseline_ua_score&&f.search.submitted==(lanes==1?1u:4u)&&f.search.workers_used==(lanes==1?1u:4u)&&
      walk.accepted_steps==uint64_t(!blocked)&&walk.neutral_commits==uint64_t(!blocked)&&walk.worsening_budget_exhausted==blocked&&walk.last.chosen_index==t.step.scan.chosen&&walk.initial_rng_state==t.step.scan.initial_rng&&walk.final_rng_state==t.step.scan.final_rng&&walk.rng_draws==1);
    const auto trials=uint64_t(!blocked)+(lanes==1?t.step.scan.scored+t.scored+t.kept:0);CHECK(c.phase.jobs[0].working.trial_started==trials&&c.phase.jobs[0].working.trial_committed==uint64_t(!blocked)&&
      c.phase.jobs[0].working.trial_rolled_back==trials-uint64_t(!blocked)&&c.phase.jobs[0].working.node_slots==(blocked?11u:10u)+trials&&!c.source_budget.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes);
    for(uint64_t k=0;k<t.kept;++k){const auto& a=f.rank[k].jobs[0];CHECK(f.rank[k].rank==k&&f.rank[k].eligible==1&&f.rank[k].added==1&&f.rank[k].batch.started==(lanes==1)&&
        a.selected.candidate_index==t.ranks[k].candidate_index&&a.selected.src==t.ranks[k].src&&a.selected.dst==t.ranks[k].dst&&a.selected.lca==t.ranks[k].lca&&a.assignment.verified&&a.assignment.added&&a.assignment.score==t.ranks[k].score&&!a.assignment.ua_score&&a.assignment.nodes==t.nodes[k]);}
    scanned(f.parallel_scan,t,lanes>1);waves(f.materialization_waves,t,workers,lanes>1);history(c.merge,mapped,false,blocked);if(lanes==1)legacy_reservation=c.reserved_bytes;else if(!mapped&&!blocked)CHECK(c.reserved_bytes==legacy_reservation+80*mib);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*input));publish(w,h,held,directory,mapped,false,e,blocked);
    FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_walk_fanout_response(out,"copied",r));wire(out,"merger_walk_fanout",t,lanes>1);fclose(out);
  }CHECK(!main.current());}
larch3::automatic_run_options policy(bool mapped){larch3::automatic_run_options p{};p.total_iterations=3;auto& r=p.rounds;r.sample_seed=1979;r.max_iterations=r.patience=1;r.source_bytes=r.initial_tree_bytes=32*mib;
  r.sampling_policy=minimum_sampling_policy::full_minimum_trees;r.selection.switch_after=__UINT64_MAX__;r.selection.radius=2;r.selection.pair_cap=128;r.radii.max_stages=1;r.explicit_scan_lanes=true;
  auto& s=r.radii.scoring;s.parsimony_coefficient=0;s.novelty_coefficient=1;s.delta_ceiling=-1;s.query_bytes=16*mib;
  auto& d=p.drift;d.enabled=true;d.sample_seed=1979;d.objective_source_bytes=32*mib;d.walk={2,128,1,1979,0,0};d.fanout={2,128,mapped?3u:6u};d.materialization=bank();return p;}
void automatic(const char* path,const char* directory,bool mapped,bool repl){truth t{};REQUIRE(t.initialize(mapped,false));memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options(4)};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes(),start=t.id-4;const auto p=policy(mapped);larch3::resident_merger_auto_chunk_report first{},last{};REQUIRE(w.begin_merger_automatic(h,start,p,first,e));CHECK(first.completed&&first.after.next_iteration==1&&!first.work.attempted_drifts);
    larch3::command_frontend front{parse};if(repl){FILE* out=tmpfile();REQUIRE(out&&submit(front,w,"merger_optimize_step(builder,1);",out,e));wire(out,"optimizer_drift_summary",t);fclose(out);}
    else{REQUIRE(w.step_merger_automatic(h,1,last,e));const auto& work=last.work;const auto& d=work.attempts[0][0];const auto& row=work.last[0];CHECK(last.completed&&last.after.next_iteration==2&&!last.after.terminal&&last.after.pending_resume&&
        work.rounds.initial.rows[0].id==start+1&&work.rounds.observed_pre_iteration_objective==6&&work.rounds.baseline_added==1&&!work.rounds.alternatives_added&&d.start==t.id&&d.entry_objective==6&&d.post_objective==5&&d.escaped&&!d.resumed&&
        d.baseline_added==1&&d.endpoint_added==1&&d.alternatives_added==t.kept&&row.id==t.id&&row.initial_score==6&&row.score==6&&!row.ua_score&&row.accepted_steps==1&&row.neutral_commits==1&&row.fanout_added==t.kept&&
        row.last.chosen_index==t.step.scan.chosen&&row.final_rng_state==t.step.scan.final_rng&&row.rng_draws==1&&!work.objective.source.current_bytes&&!work.objective.controller.current_bytes);scanned(work.fanout_parallel_scan,t);waves(work.fanout_materialization_waves,t,4);history(work.rounds.merge,mapped,true);}
    larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));const auto& a=status.state.progress;const auto& m=status.state.operation.drift.materialization;
    CHECK(status.ready&&status.usable&&!status.stale&&m.lanes==4&&m.work_bytes==4*mib&&m.output_bytes==16*mib&&a.next_iteration==2&&a.pending_resume&&!a.terminal&&!a.failed&&a.public_add_attempts==4+t.kept);
    FILE* out=tmpfile();REQUIRE(out&&submit(front,w,"merger_optimize_status(builder);",out,e,0));char line[32768]{};REQUIRE(find(out,"optimizer_drift_policy",line));CHECK(number(line,"fanout_materialization_lanes",4)&&number(line,"fanout_materialization_work_bytes",4*mib));fclose(out);
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*input));publish(w,h,held,directory,mapped,true,e);
    if(!repl){out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_chunk_response(out,"copied",false,last));wire(out,"optimizer_drift_summary",t);fclose(out);}
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-fanout-materialization-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(source(i),g,{.memory=&memory},e)||!save_native(g,paths[i],writer,e))return 1;}
  uint64_t legacy{};direct(paths[0],directory,false,1,1,legacy);direct(paths[0],directory,false,4,4,legacy);direct(paths[0],directory,true,4,4,legacy);automatic(paths[0],directory,false,false);automatic(paths[0],directory,true,true);direct(paths[1],directory,false,4,4,legacy,true);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("COUNT1 fanout selected generation/preparation uses real private packets, preserves evolved recipes and baseline SOURCE reuse, and publishes exact source-free payloads");return failures?1:0;}
