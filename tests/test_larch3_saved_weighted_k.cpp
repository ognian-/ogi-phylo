#include "weighted_refresh_fixture.hpp"
#include "uniform_minimum_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wr=weighted_radii_test;namespace wt=radius_walk_test;namespace wb=weighted_best_test;
namespace rf=weighted_refresh_test;namespace fc=final_context_test;namespace cp=checkpoint_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"saved weighted K science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
// Each mask identifies paired nonreference colors. Roots, grafts, genomes,
// canonical child partitions and minimum edge weights are literal roles.
fc::model literal(uint64_t k,bool continued=false){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  const unsigned masks[]{2,4,8,k==4?6u:10u,k==4?10u:12u};const unsigned roots=continued?(k==4?4:5):(k==4?2:3);
  unsigned selected[5]{},size{};for(unsigned i=0;i<3;++i)if(i<2||k==6)selected[size++]=masks[i];
  if(continued){selected[size++]=masks[3];selected[size++]=masks[4];}if(size!=roots)return {};
  uint64_t graft[4]{};const unsigned colors=continued||k==6?3:2;
  for(unsigned color=1;color<=colors;++color){graft[color]=m.nodes++;m.state[graft[color]][0]=uint8_t(color);
    fc::add(m,graft[color],2+2*color,0,1);fc::add(m,graft[color],3+2*color,1,1);}
  for(unsigned at=0;at<size;++at){const auto root=m.nodes++;fc::add(m,0,root,0,-0.0f);unsigned clade{};
    for(unsigned leaf=0;leaf<8;++leaf){const auto color=leaf/2;if(color&&(selected[at]&(1u<<color))){fc::add(m,root,graft[color],clade++,1);++leaf;}
      else fc::add(m,root,2+leaf,clade++,float(leaf+2));}}return m;}
rf::named_tree initial(){rf::named_tree out{};auto& m=out.tree;const auto source=literal(4);m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;
    out.names[n]=source.name[n];for(unsigned p=0;p<3;++p)m.nodes[n].bases[p]=source.state[n][p];}
  for(uint64_t e=0;e<9;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;
    m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return out;}
uint64_t partitions(const rf::named_tree& tree,wb::partition* output){const auto& m=tree.tree;uint64_t order[wt::capacity]{m.root},size=1,masks[wt::capacity]{},count{};
  for(uint64_t at=0;at<size;++at)for(uint64_t c=0;c<m.nodes[order[at]].degree;++c)order[size++]=m.nodes[order[at]].children[c];
  for(uint64_t at=size;at--;){const auto n=order[at];const auto& node=m.nodes[n];if(tree.names[n])masks[n]=uint64_t{1}<<(tree.names[n]-'a');
    else for(uint64_t c=0;c<node.degree;++c)masks[n]|=masks[node.children[c]];if(n==m.root||node.kind!=node_kind::inner)continue;
    auto& part=output[count++];part.degree=node.degree;for(uint64_t c=0;c<node.degree;++c)part.parts[c]=masks[node.children[c]];
    for(uint64_t a=1;a<part.degree;++a)for(uint64_t b=a;b&&part.parts[b]<part.parts[b-1];--b){const auto v=part.parts[b];part.parts[b]=part.parts[b-1];part.parts[b-1]=v;}}return count;}
struct membership{wb::partition parts[32]{};uint64_t count{};
  bool contains(const wb::partition& p)const{for(uint64_t i=0;i<count;++i)if(wb::equal(parts[i],p))return true;return false;}
  void add(const rf::named_tree& m){wb::partition p[16]{};const auto n=partitions(m,p);for(uint64_t i=0;i<n;++i)if(!contains(p[i]))parts[count++]=p[i];}
  uint64_t novelty(const rf::named_tree& m)const{wb::partition p[16]{};const auto n=partitions(m,p);uint64_t result{};for(uint64_t i=0;i<n;++i)result+=!contains(p[i]);return result;}};
struct expected{rf::named_tree source{};wb::recipe selected[6]{};uint64_t pairs{},valid{},eligible{},count{},baseline{},ua{},draws{},sample_color{};};
bool oracle(uint64_t k,unsigned iteration,expected& out){out={};out.source=initial();membership prefix{};prefix.add(out.source);
  constexpr uint64_t src[]{4,5,6,7,8,9},dst[]{5,4,7,6,9,8};
  if(iteration){for(uint64_t i=0;i<k;++i){auto alternative=initial();alternative.tree.apply(src[i],dst[i]);prefix.add(alternative);}
    // Prepared CURRENT orders roots by genome, then lexical partitions:
    // STAR < TT < GG < CC. Exclude STAR's larger cost; each child has one tree.
    uint64_t rng=1979^wt::mix(13+0x9e3779b97f4a7c15ULL);const auto ticket=uniform_minimum_test::draw(rng,k==4?2:3,out.draws);
    const unsigned colors[3]{3,2,1};out.sample_color=colors[(k==4?1:0)+ticket];
    auto raw=initial();raw.tree.apply(2+2*out.sample_color,3+2*out.sample_color);if(!rf::canonical_fitch(raw,out.source))return false;}
  int32_t assigned[wt::capacity][3]{};if(!out.source.tree.score(out.baseline,out.ua,assigned))return false;
  wt::pair pairs[wt::pair_capacity]{};size_t count{};if(!out.source.tree.enumerate(2,pairs,count))return false;out.pairs=count;
  for(uint64_t i=0;i<count;++i){const auto& p=pairs[i];if(!p.valid)continue;++out.valid;if(p.score>=out.baseline)continue;++out.eligible;
    auto changed=out.source;changed.tree.apply(p.src,p.dst);const auto novel=prefix.novelty(changed);const auto delta=int64_t(p.score)-int64_t(out.baseline),cost=3*delta+int64_t(novel);
    if(cost>=0)continue;if(out.count==6)return false;wb::recipe r{p,i,novel,delta,cost};uint64_t at=out.count++;
    while(at){const auto& a=out.selected[at-1];const bool less=r.cost<a.cost||(r.cost==a.cost&&(r.move.src<a.move.src||(r.move.src==a.move.src&&(r.move.dst<a.move.dst||(r.move.dst==a.move.dst&&r.index<a.index)))));
      if(!less)break;out.selected[at]=a;--at;}out.selected[at]=r;}
  if(out.count>k)out.count=k;return true;}
void literals(){constexpr uint64_t indices[]{16,23,32,39,48,55},limits[]{4,6};for(const uint64_t k:limits)for(unsigned i=0;i<2;++i){expected p{};REQUIRE(oracle(k,i,p));
    CHECK(p.baseline==(i?5u:6u)&&!p.ua&&p.pairs==(i?68u:56u)&&p.valid==(i?66u:56u)&&p.eligible==(i?4u:6u)&&p.count==(i?4u:k));
    if(!i)for(uint64_t n=0;n<p.count;++n)CHECK(p.selected[n].index==indices[n]&&p.selected[n].novelty==2&&p.selected[n].cost==-1&&p.selected[n].move.score==5);
    else{CHECK(p.draws==1&&p.sample_color==(k==4?1u:3u));for(uint64_t n=0;n<4;++n)CHECK(p.selected[n].move.score==4&&p.selected[n].cost==(k==4&&n>=2?-1:-2)&&p.selected[n].novelty==(k==4&&n>=2?2u:1u));}
    const auto m=literal(k,i);uint64_t mutations{};for(uint64_t e=0;e<m.edges;++e)for(unsigned p=0;p<3;++p)mutations+=m.state[m.arcs[e].parent][p]!=m.state[m.arcs[e].child][p];
    CHECK(m.nodes==(i?(k==4?17u:18u):(k==4?14u:16u))&&m.edges==(i?(k==4?45u:53u):(k==4?29u:39u))&&mutations==(i?(k==4?24u:29u):(k==4?16u:21u)));}}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,source,e)||!w.begin_merger("builder",source,h,r,e)||!w.drop_graph(source,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
larch3::automatic_run_options policy(uint64_t k){larch3::automatic_run_options p{};p.total_iterations=2;auto& r=p.rounds;r.sample_seed=1979;r.max_iterations=1;r.patience=4;
  r.source_bytes=r.initial_tree_bytes=32*mib;r.sampling_policy=minimum_sampling_policy::full_minimum_trees;r.selection.switch_after=__UINT64_MAX__;r.selection.selection_seed=1979;r.selection.radius=2;r.selection.pair_cap=64;
  r.radii.max_stages=1;r.radii.refresh_whole=true;r.radii.refresh_seed=1979;r.radii.refresh_source_bytes=32*mib;r.explicit_scan_lanes=r.explicit_scoring=true;
  auto& s=r.radii.scoring;s.parsimony_coefficient=3;s.novelty_coefficient=1;s.delta_ceiling=-1;s.max_moves=k;s.query_bytes=16*mib;s.scan_lanes=s.evaluation_lanes=4;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;return p;}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* at=strstr(line,needle);if(!at)return false;at+=strlen(needle);if(*at<'0'||*at>'9')return false;
  char* end{};const auto value=strtoull(at,&end,10);return value==expected&&end>at&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[65536]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* output,error& e,uint64_t commits=1){larch3::dispatch_result r{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,output,r,e)){fprintf(stderr,"saved K command %u/%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message);return false;}CHECK(r.committed_commands==commits);return true;}
void history(const merge_metrics& m,uint64_t k,unsigned iteration){const uint64_t graphs=2+k+(iteration?5:0),nodes=20+11*k+(iteration?59:0),edges=18+10*k+(iteration?54:0);
  const auto expected=literal(k,iteration);CHECK(m.graphs_added==graphs&&m.add_calls==graphs&&m.add_successes==graphs&&!m.add_failures&&m.source_nodes==nodes&&m.source_edges==edges&&
    m.duplicate_nodes==nodes-graphs-(expected.nodes-1)&&m.duplicate_edges==edges-expected.edges&&!m.fragment_calls);}
void progress(const larch3::automatic_run_progress& p,uint64_t k,unsigned iteration){CHECK(p.initialized&&!p.failed&&p.terminal==bool(iteration)&&p.objective_observed&&p.next_iteration==iteration+1&&
  p.attempted_iterations==iteration+1&&p.completed_iterations==iteration+1&&p.public_add_attempts==1+k+(iteration?5:0)&&p.best_observed_objective==(iteration?5u:6u)&&!p.idle_iterations&&!p.pending_resume&&!p.patience_triggered&&p.iteration_limit_reached==bool(iteration));}
void report(const larch3::resident_merger_auto_chunk_report& r,uint64_t k,unsigned iteration,const expected& p){const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& c=d.common;
  CHECK(r.admitted&&r.completed&&r.count==1&&r.start==12&&r.first_iteration==iteration&&r.run_completed==bool(iteration)&&r.chunk_limit_reached==!iteration&&r.operation.rounds.radii.scoring.max_moves==k&&
    n.completed_iterations==1&&n.initial.rows[0].id==12+iteration&&n.initial.rows[0].score==p.baseline&&n.initial.rows[0].sampling.selected_mutations==p.baseline&&n.initial.rows[0].sampling.rng_draws==p.draws&&
    n.initial.preparation.minimum_mutations==p.baseline&&n.initial.preparation.minimum_trees==(iteration?(k==4?2u:3u):1u)&&
    n.observed_pre_iteration_objective==p.baseline&&n.baseline_added==1&&n.alternatives_added==p.count&&n.public_add_attempts==p.count+1&&!n.refresh_completed&&c.rows[0].whole&&!c.rows[0].proper&&
    d.shortlist_applied&&d.shortlist_limit==3*k&&d.eligible_candidates[0]==p.eligible&&d.shortlisted_candidates[0]==p.eligible&&d.evaluation_complete&&d.evaluated[0]==p.eligible&&d.negative[0]==p.eligible&&d.selected_count[0]==p.count&&d.queries==p.eligible);
  for(uint64_t at=0;at<p.count;++at){const auto& actual=d.selected[0][at];const auto& want=p.selected[at];CHECK(actual.move.candidate_index==want.index&&actual.move.src==want.move.src&&actual.move.dst==want.move.dst&&actual.move.score==want.move.score&&!actual.move.ua_score&&
      actual.parsimony_delta==want.delta&&actual.novel_partitions==want.novelty&&actual.cost==want.cost);}
  CHECK(c.phase.jobs[0].search.pairs==p.pairs&&c.phase.jobs[0].search.scored_pairs==p.valid&&c.replay_batches_completed==(p.count+3)/4&&d.evaluation_waves.generated==p.eligible&&d.evaluation_waves.completed==(p.eligible+3)/4&&
    d.evaluation_waves.queries==p.eligible&&d.evaluation_waves.working.owners==4&&d.evaluation_waves.assigned.owners==4&&!d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes&&
    d.selected_waves.generated==p.count&&d.selected_waves.completed==(p.count+3)/4&&d.selected_waves.preparation_succeeded==p.count&&!d.selected_waves.working.owners&&!d.selected_waves.assigned.owners&&
    !n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes&&!n.last.refresh_source.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&!d.query[0].current_bytes);
  progress(r.after,k,iteration);history(n.merge,k,iteration);}
void response(FILE* out,bool beginning,uint64_t k,unsigned iteration,const expected& p){char line[65536]{};REQUIRE(find(out,beginning?"merger_optimize_begin":"merger_optimize_step",line));
  CHECK(number(line,"first_iteration",iteration)&&number(line,"baseline_added",1)&&number(line,"alternatives_added",p.count)&&number(line,"public_add_attempts",1+p.count)&&number(line,"run_completed",iteration)&&
    number(line,"last_shortlist_applied",1)&&number(line,"last_shortlist_limit",3*k)&&number(line,"last_row0_eligible_candidates",p.eligible)&&number(line,"last_candidate_wave_generated",p.eligible)&&
    number(line,"last_selected_wave_generated",p.count)&&number(line,"last_selected_wave_preparation_succeeded",p.count)&&number(line,"evaluation_lanes",4)&&number(line,"parsimony_coefficient",3)&&number(line,"novelty_coefficient",1));
  REQUIRE(find(out,"optimizer_iteration",line));CHECK(number(line,"iteration",iteration)&&number(line,"start",12+iteration)&&number(line,"pre_objective",p.baseline));
  REQUIRE(find(out,"optimizer_progress",line));CHECK(number(line,"next_iteration",iteration+1)&&number(line,"best_objective",p.baseline)&&number(line,"public_add_attempts",1+k+(iteration?5:0)));}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,uint64_t k,const larch3::resident_merger_optimize_status_report& copied,error& e){for(auto input:held.h)REQUIRE(w.drop_graph(input,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report r{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,r,e)&&w.retire_merger(h,retired,e));history(r.common.merge,k,1);CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};const auto expected=literal(k,true);
  const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(wr::science(*g,expected,scratch,e,'h'));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(wr::science(*g,expected,scratch,e,'h')&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));
  FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_optimize_status_response(out,"copied",copied));char line[65536]{};REQUIRE(find(out,"optimizer_progress",line));CHECK(number(line,"next_iteration",2)&&number(line,"terminal",1));fclose(out);}
void run(const char* path,const char* directory,uint64_t k,bool scripted){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend frontend{parse};larch3::resident_merger_optimize_status_report status{};
    for(unsigned i=0;i<2;++i){expected p{};REQUIRE(oracle(k,i,p));FILE* out=tmpfile();REQUIRE(out);
      if(scripted){char command[512]{};snprintf(command,sizeof command,"merger_optimize_begin(builder,1979,12,0,sampling(minimum_uniform,33554432,33554432),rounds(1+1,4,1,64,0,execution(4,4,4194304,16777216,scoring(3,1,16777216)),%s));",k==4?"2+2":"2*3");
        REQUIRE(submit(frontend,w,i?"merger_optimize_step(builder,1);":command,out,e));}
      else{larch3::resident_merger_auto_chunk_report r{};if(!i)REQUIRE(w.begin_merger_automatic(h,12,policy(k),r,e));else REQUIRE(w.step_merger_automatic(h,1,r,e));report(r,k,i,p);REQUIRE(larch3::write_merger_optimize_chunk_response(out,"copied",!i,r));}
      response(out,!i,k,i,p);fclose(out);REQUIRE(w.inspect_merger_automatic(h,status,e));const auto& s=status.state.operation.rounds.radii.scoring;
      CHECK(status.initialized&&status.ready&&status.usable&&!status.stale&&status.state.count==1&&status.state.start==12&&status.state.operation.total_iterations==2&&s.max_moves==k&&s.scan_lanes==4&&s.evaluation_lanes==4&&
        s.parsimony_coefficient==3&&s.novelty_coefficient==1&&s.query_bytes==16*mib&&status.state.operation.rounds.radii.refresh_whole);progress(status.state.progress,k,i);
      out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_status(builder);",out,e,0));char line[65536]{};REQUIRE(find(out,"merger_optimize_status",line));CHECK(number(line,"count",1)&&number(line,"ready",1)&&number(line,"usable",1));fclose(out);
      bool same=frozen.count==fitch_test::frozen::size(*input);if(same)frozen.transfer(*input,nullptr,same);CHECK(same&&frozen.live==input->memory->current()&&!memcmp(&frozen.metrics,&input->metrics,sizeof frozen.metrics)&&
        !memcmp(&frozen.genomes,&input->genome_storage.metrics(),sizeof frozen.genomes)&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16);}
    publish(w,h,held,directory,k,status,e);
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-saved-weighted-k-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};const auto source=literal(4);auto seed=source;seed.nodes=10;seed.edges=9;if(!fc::emit(seed,g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  run(path,directory,4,false);run(path,directory,4,true);run(path,directory,6,false);run(path,directory,6,true);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("authored saved K4 and K6 preserve pure weighted costs, distinct minimum-tree continuation, ordered history and source-free ownership");return failures?1:0;}
