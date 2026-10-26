#include "weighted_refresh_fixture.hpp"
#include "minimum_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace wt=radius_walk_test;namespace rf=weighted_refresh_test;
namespace wb=weighted_best_test;namespace wr=weighted_radii_test;namespace mt=minimum_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"weighted batch waves science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
// Source has the original star and a C/C-paired tree. Final adds only a new
// A root partition and G/G graft; the existing C graft is shared literally.
fc::model literal(bool final=false){fc::model m{};m.nodes=final?14:12;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  m.state[11][0]=1;fc::add(m,0,10,0,-0.0f);fc::add(m,10,2,0,2);fc::add(m,10,3,1,3);fc::add(m,10,11,2,1);
  for(unsigned i=4;i<8;++i)fc::add(m,10,2+i,i-1,float(i+2));fc::add(m,11,4,0,1);fc::add(m,11,5,1,1);
  if(final){m.state[13][0]=2;fc::add(m,0,12,0,-0.0f);fc::add(m,12,2,0,2);fc::add(m,12,3,1,3);fc::add(m,12,11,2,1);fc::add(m,12,13,3,1);
    fc::add(m,12,8,4,8);fc::add(m,12,9,5,9);fc::add(m,13,6,0,1);fc::add(m,13,7,1,1);}return m;}
rf::named_tree star(){rf::named_tree out{};auto& t=out.tree;t.slots=t.count=t.source_nodes=10;t.edge_slots=9;
  for(uint64_t n=0;n<10;++n){t.active[n]=n;t.nodes[n].active=true;t.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;
    if(n>1){out.names[n]=uint8_t('a'+n-2);t.nodes[n].bases[0]=int32_t((n-2)/2);}}
  for(uint64_t e=0;e<9;++e){const uint64_t p=e?1:0,c=e+1;t.edges[e]={p,c,e?float(c):-0.0f,true};t.nodes[c].parent=p;t.nodes[c].incoming=e;t.nodes[p].children[t.nodes[p].degree++]=c;}return out;}
rf::named_tree paired(){auto raw=star();raw.tree.apply(4,5);rf::named_tree out{};if(!rf::canonical_fitch(raw,out))return {};return out;}
uint64_t partitions(const rf::named_tree& in,wb::partition* out){const auto& t=in.tree;uint64_t order[wt::capacity]{t.root},size=1,masks[wt::capacity]{},count{};
  for(uint64_t i=0;i<size;++i)for(uint64_t c=0;c<t.nodes[order[i]].degree;++c)order[size++]=t.nodes[order[i]].children[c];
  for(uint64_t i=size;i--;){const auto n=order[i];const auto& node=t.nodes[n];if(in.names[n])masks[n]=uint64_t{1}<<(in.names[n]-'a');else for(uint64_t c=0;c<node.degree;++c)masks[n]|=masks[node.children[c]];
    if(n==t.root||node.kind!=node_kind::inner)continue;auto& p=out[count++];p.degree=node.degree;for(uint64_t c=0;c<node.degree;++c)p.parts[c]=masks[node.children[c]];
    for(uint64_t a=1;a<p.degree;++a)for(uint64_t b=a;b&&p.parts[b]<p.parts[b-1];--b){const auto x=p.parts[b];p.parts[b]=p.parts[b-1];p.parts[b-1]=x;}}
  return count;}
uint64_t novelty(const rf::named_tree& moved){wb::partition a[16]{},b[16]{},p[16]{};const auto na=partitions(star(),a),nb=partitions(paired(),b),np=partitions(moved,p);uint64_t novel{};
  for(uint64_t i=0;i<np;++i){bool seen{};for(uint64_t j=0;j<na;++j)seen|=wb::equal(p[i],a[j]);for(uint64_t j=0;j<nb;++j)seen|=wb::equal(p[i],b[j]);novel+=!seen;}return novel;}
struct prediction{uint64_t pairs{},valid{},eligible{},baseline{},best_index{},best_src{},best_dst{};int64_t best_cost{};};
bool predict(bool pair,prediction& out){out={};const auto in=pair?paired():star();uint64_t ua{};int32_t assigned[wt::capacity][3]{};if(!in.tree.score(out.baseline,ua,assigned)||ua)return false;
  wt::pair pairs[wt::pair_capacity]{};size_t count{};if(!in.tree.enumerate(2,pairs,count))return false;out.pairs=count;
  constexpr uint64_t star_ids[]{16,23,32,39,48,55},pair_ids[]{27,35,45,53};
  for(uint64_t i=0;i<count;++i)if(pairs[i].valid){++out.valid;if(pairs[i].score>=out.baseline)continue;auto changed=in;changed.tree.apply(pairs[i].src,pairs[i].dst);const auto n=novelty(changed);
    const auto cost=3*(int64_t(pairs[i].score)-int64_t(out.baseline))+int64_t(n);if(out.eligible>=(pair?4u:6u)||i!=(pair?pair_ids[out.eligible]:star_ids[out.eligible]))return false;
    const uint64_t src=(pair?5u:4u)+out.eligible,dst=pair?(src%2?src+1:src-1):(src%2?src-1:src+1);
    if(pairs[i].src!=src||pairs[i].dst!=dst||pairs[i].score+1!=out.baseline)return false;
    if(n!=(pair||out.eligible>=2?2u:0u)||cost!=(pair||out.eligible>=2?-1:-3))return false;
    if(!out.eligible||cost<out.best_cost||(cost==out.best_cost&&(pairs[i].src<out.best_src||(pairs[i].src==out.best_src&&pairs[i].dst<out.best_dst)))){
      out.best_index=i;out.best_src=pairs[i].src;out.best_dst=pairs[i].dst;out.best_cost=cost;}++out.eligible;}
  return out.eligible==(pair?4u:6u);}
void literals(){prediction a{},b{};REQUIRE(predict(false,a)&&predict(true,b));CHECK(a.pairs==56&&a.valid==56&&a.baseline==6&&a.best_index==16&&a.best_cost==-3&&
    b.pairs==68&&b.valid==66&&b.baseline==5&&b.best_index==27&&b.best_cost==-1);
  const bool finals[]{false,true};for(bool final:finals){const auto m=literal(final);uint64_t mutations{};for(uint64_t e=0;e<m.edges;++e)for(unsigned s=0;s<3;++s)mutations+=m.state[m.arcs[e].parent][s]!=m.state[m.arcs[e].child][s];
    CHECK(m.nodes==(final?14u:12u)&&m.edges==(final?28u:19u)&&mutations==(final?15u:11u));}
  wb::prediction proper{};REQUIRE(wb::predict(wb::proper(),2,1,-1,0,false,false,proper));CHECK(proper.pairs==8&&proper.valid==4&&proper.evaluated==4&&proper.negative==4&&proper.best[0].index==2&&proper.best[0].cost==-2);}
struct inventory{larch3::object_handle h[16]{};size_t count{};void add(larch3::object_handle x){h[count++]=x;}};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool load(larch3::workspace& w,const char* name,const char* path,inventory& held,larch3::object_handle& out,error& e){if(!w.load(name,path,out,e))return false;held.add(out);return true;}
bool fill(larch3::workspace& w,const char* path,inventory& held,error& e){while(held.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(held.count));larch3::object_handle out{};if(!load(w,name,path,held,out,e))return false;}return w.object_count()==16;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_prepared_publish_report snapshot{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,begin,e)||!w.drop_graph(input,e)||!w.publish_merger_prepared("oracle",h,input,snapshot,e))return false;held.add(input);return fill(w,path,held,e);}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
larch3::automatic_round_options policy(unsigned lanes){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;
  p.sampling_domain=tree_sampling_domain::all_local;p.selection.switch_after=__UINT64_MAX__;p.selection.radius=2;p.selection.pair_cap=128;p.radii.max_stages=1;
  p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
  auto& s=p.radii.scoring;s.parsimony_coefficient=3;s.novelty_coefficient=1;s.delta_ceiling=-1;s.max_moves=1;s.query_bytes=16*mib;s.scan_lanes=1;s.evaluation_lanes=lanes;
  s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;p.explicit_scan_lanes=p.explicit_scoring=true;p.move_policy=larch3::automatic_move_policy::exhaustive_weighted;return p;}
void closed(const larch3::resident_merger_auto_best_report& d,uint64_t count){const auto& c=d.common;CHECK(!c.controller.current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&
  !d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes);for(uint64_t i=0;i<count;++i)CHECK(!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!c.extracted[i].current_bytes&&!d.query[i].current_bytes);}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const fc::model& expected,error& e){for(size_t i=0;i<held.count;++i)REQUIRE(w.drop_graph(held.h[i],e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,published,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);const auto* g=w.graph_view(owned,e);REQUIRE(g);
  memory_budget scratch{16*mib},writer{8*mib};CHECK(wr::science(*g,expected,scratch,e,'h'));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(wr::science(*g,expected,scratch,e,'h')&&!scratch.current()&&!writer.current()&&encoded.encoded_bytes==encoded.bytes_written&&w.object_count()==1&&!unlink(path));}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* output,error& e){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"weighted batch command error %u/%llu %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message);return false;}CHECK(d.committed_commands==1);return true;}
bool find(FILE* f,const char* tag,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);if(!p)return false;p+=strlen(needle);
  if(*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
void ragged(const char* path,const char* directory,unsigned profile,uint64_t& serial_reservation){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    CHECK(wr::science(*source,literal(),scratch,e,'h'));fitch_test::frozen frozen{*source};mt::worlds worlds{};REQUIRE(worlds.enumerate(*source));CHECK(worlds.count==2&&worlds.minimum()==5);
    constexpr uint64_t scores[]{5,5,6,5},eligible[]{4,4,6,4},selected[]{27,27,16,27};mt::tree sampled[4]{};
    for(uint64_t i=0;i<4;++i){REQUIRE(mt::oracle(*source,worlds,1979,12+i,sampled[i],false));CHECK(sampled[i].cost==scores[i]&&sampled[i].draws==1);}
    const auto current=main.current(),reserved=w.reserved_bytes();const unsigned lanes=profile?4:1;
    if(profile<2){larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,4,policy(lanes),n,e));const auto& d=n.last.last;const auto& c=d.common;
      CHECK(n.completed&&n.completed_iterations==1&&n.observed_pre_iteration_objective==5&&n.best_observed_objective==5&&!n.idle_iterations&&n.baseline_added==4&&n.alternatives_added==4&&n.public_add_attempts==8&&
        n.status.nodes==14&&n.status.edges==28&&!n.refresh_completed&&!d.shortlist_applied&&!d.shortlist_limit&&d.queries==18&&d.evaluation_complete&&
        d.evaluation_batches_attempted==(lanes==1?10u:5u)&&d.evaluation_batches_completed==d.evaluation_batches_attempted&&c.replay_batches_completed==1&&
        n.merge.graphs_added==9&&n.merge.source_nodes==102&&n.merge.source_edges==101&&n.merge.duplicate_nodes==80&&n.merge.duplicate_edges==73&&
        !n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes);
      for(uint64_t i=0;i<4;++i){const auto& r=d.selected[i][0];CHECK(n.initial.rows[i].id==12+i&&n.initial.rows[i].score==scores[i]&&!n.initial.rows[i].ua_score&&
          mt::observations(n.initial.rows[i].sampling,sampled[i])&&n.iterations[0].initial_score[i]==scores[i]&&n.iterations[0].initial_sampled_mutations[i]==scores[i]&&
          d.evaluated[i]==eligible[i]&&d.negative[i]==eligible[i]&&d.selected_count[i]==1&&r.move.candidate_index==selected[i]&&r.move.score==scores[i]-1&&!r.move.ua_score&&
          r.novel_partitions==(i==2?0u:2u)&&r.cost==(i==2?-3:-1)&&c.last.jobs[i].assignment.added&&!n.initial_trees[i].current_bytes);}
      if(lanes==1){serial_reservation=n.reserved_bytes;CHECK(!d.evaluation_waves.lanes&&d.evaluation_last.rank==55&&d.evaluation_last.jobs[2].selected.candidate_index==55);}
      else{const auto& b=d.evaluation_waves;CHECK(n.reserved_bytes==serial_reservation+80*mib&&b.lanes==4&&b.lane_reserved_bytes==80*mib&&b.attempted==5&&b.verified==5&&b.completed==5&&
          b.initialized_lanes==18&&b.submitted==18&&b.generated==18&&b.queries==18&&b.evaluated==18&&b.working.owners==4&&b.assigned.owners==4&&
          b.last_row==3&&b.last_source_id==15&&!b.last_generation&&!b.last_stage&&b.last_count==2&&d.evaluation_last.rank==53&&d.evaluation_last.jobs[3].selected.candidate_index==53);
        constexpr uint64_t ids[]{45,53};for(unsigned i=0;i<2;++i)CHECK(b.last[i].row==3&&b.last[i].source_id==15&&!b.last[i].generation&&b.last[i].rank==ids[i]&&b.last[i].native_pairs==68&&
          b.last[i].replay.selected.candidate_index==ids[i]&&b.last[i].replay.selected.score==4&&b.last[i].term.cost==-1);
        for(unsigned i=0;i<3;++i)CHECK(!d.cost_last[i].attempted);CHECK(d.cost_last[3].complete&&d.cost_last[3].cost==-1);}
      closed(d,4);
    }else{larch3::command_frontend f{parse};FILE* output=tmpfile();REQUIRE(output&&submit(f,w,
        "merger_optimize(builder,1979,12,4,sampling(all_local,33554432,33554432),rounds(1,4,1,128,1,execution(1,4,4194304,16777216,scoring(3,1,16777216))));",output,e));
      // Equal raw scores and ascending source IDs retain first3 per row:
      // paired27/35/45, star16/23/32. The same four final winners survive.
      char line[16384]{};REQUIRE(find(output,"merger_optimize",line));CHECK(!strstr(line," move_policy=")&&number(line,"count",4)&&number(line,"baseline_added",4)&&number(line,"alternatives_added",4)&&
        number(line,"cumulative_graphs_added",9)&&number(line,"cumulative_source_nodes",102)&&number(line,"cumulative_source_edges",101)&&number(line,"last_candidate_wave_row",3)&&
        number(line,"last_shortlist_applied",1)&&number(line,"last_shortlist_limit",3)&&number(line,"last_row3_eligible_candidates",4)&&number(line,"last_row3_shortlisted_candidates",3)&&
        number(line,"last_candidate_wave_source_id",15)&&number(line,"last_candidate_wave_generated",12)&&number(line,"last_candidate_wave_queries",12)&&number(line,"last_candidate_wave_evaluated",12)&&
        number(line,"last_candidate_wave_completed",3)&&number(line,"last_candidate_wave_count",4)&&number(line,"last_candidate_wave_lane3_candidate_index",45)&&number(line,"last_candidate_wave_working_owners",4)&&number(line,"last_candidate_wave_output_owners",4)&&
        number(line,"last_candidate_wave_working_current_bytes",0)&&number(line,"last_candidate_wave_output_current_bytes",0));
      constexpr uint64_t rows[]{2,3,3,3},ids[]{32,27,35,45},ranks[]{2,0,1,2};for(unsigned i=0;i<4;++i){char key[128]{};
        const auto field=[&](const char* suffix,uint64_t value){snprintf(key,sizeof key,"last_candidate_wave_lane%u_%s",i,suffix);return number(line,key,value);};
        CHECK(field("row",rows[i])&&field("source_id",12+rows[i])&&field("generation",0)&&field("rank",ranks[i])&&field("native_pairs",i?68:56)&&
          field("candidate_index",ids[i])&&field("score",i?4:5));}fclose(output);}
    CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,literal(true),e);
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
void proper(const char* const paths[4],const char* directory){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::object_handle c{},g{},donor{},raw{},assigned[4]{};inventory held{};larch3::merger_handle h{};
    larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report added{};larch3::resident_fitch_report fitch{};
    REQUIRE(load(w,"C",paths[1],held,c,e)&&load(w,"G",paths[2],held,g,e)&&w.begin_merger("builder",c,h,begin,e)&&w.add_merger(h,g,added,e)&&load(w,"donor",paths[3],held,donor,e));
    REQUIRE(w.sample("raw",donor,1979,12,raw,e));held.add(raw);const larch3::resident_fitch_request request{raw,"assigned"};REQUIRE(w.fitch_trees(&request,1,assigned,fitch,e));held.add(assigned[0]);
    REQUIRE(fill(w,paths[1],held,e));const auto* source=w.graph_view(assigned[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();
    const larch3::automatic_clade_options selection{.iteration=1,.switch_after=1,.min_leaves=3,.max_leaves=3,.selection_seed=1979,.radius=2,.pair_cap=32};
    larch3::weighted_collect_options scoring{.parsimony_coefficient=1,.novelty_coefficient=-1,.delta_ceiling=0,.max_moves=1,.query_bytes=16*mib};
    scoring.scan_lanes=1;scoring.evaluation_lanes=4;scoring.evaluation_work_bytes=4*mib;scoring.evaluation_output_bytes=16*mib;
    const larch3::object_handle inputs[]{assigned[0],assigned[0]};larch3::resident_merger_auto_best_report d{};REQUIRE(w.collect_merger_auto_best(h,inputs,2,12,selection,scoring,d,e));const auto& cxt=d.common;
    CHECK(d.evaluation_complete&&d.queries==8&&d.evaluation_batches_completed==2&&!d.shortlist_applied&&cxt.baseline_added==2&&cxt.alternatives_added==2&&
      cxt.fragment_baselines_added==2&&cxt.fragment_alternatives_added==2&&!cxt.whole_baselines_added&&!cxt.whole_alternatives_added&&cxt.replay_batches_completed==1&&
      cxt.status.nodes==13&&cxt.status.edges==22&&cxt.merge.graphs_added==2&&cxt.merge.source_nodes==16&&cxt.merge.source_edges==14&&cxt.merge.fragment_calls==4&&
      cxt.merge.fragment_context_attachments==8&&cxt.merge.duplicate_nodes==22&&cxt.merge.duplicate_edges==16);
    for(uint64_t i=0;i<2;++i){const auto& row=cxt.rows[i];const auto& selected=d.selected[i][0];CHECK(row.proper&&!row.whole&&row.boundary_entries==1&&row.selection.selected_leaves==3&&
      !cxt.baseline_score[i].score&&!cxt.baseline_score[i].ua_score&&!cxt.phase.jobs[i].search.baseline_score&&!cxt.phase.jobs[i].search.baseline_ua_score&&
      d.evaluated[i]==4&&d.negative[i]==4&&d.selected_count[i]==1&&selected.move.candidate_index==2&&selected.move.src==3&&selected.move.dst==5&&!selected.move.score&&!selected.move.ua_score&&
      !selected.parsimony_delta&&selected.novel_partitions==2&&selected.cost==-2&&cxt.last.jobs[i].assignment.added);}
    const auto& side=d.evaluation_waves;CHECK(side.lanes==4&&side.attempted==2&&side.verified==2&&side.completed==2&&side.generated==8&&side.queries==8&&side.evaluated==8&&side.initialized_lanes==8&&
      side.working.owners==4&&side.assigned.owners==4&&side.last_row==1&&side.last_source_id==13&&!side.last_generation&&side.last_count==4);
    closed(d,2);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,wb::proper_expected(),e);
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-weighted-batch-waves-XXXXXX";if(!mkdtemp(directory))return 1;char paths[4][512]{};const char* names[4]{};
  for(unsigned i=0;i<4;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const auto model=i==0?literal():i==1?wb::proper_base(1):i==2?wb::proper_base(2):wb::proper_source();if(!fc::emit(model,g,{.memory=&memory},e)||!save_native(g,paths[i],writer,e))return 1;}
  uint64_t serial_reservation{};ragged(paths[0],directory,0,serial_reservation);ragged(paths[0],directory,1,serial_reservation);ragged(paths[0],directory,2,serial_reservation);proper(names,directory);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("weighted COUNT4 waves preserve ragged sources, frozen costs, ordered imports and one bank; COUNT2 proper C boundaries remain exact");return failures?1:0;}
