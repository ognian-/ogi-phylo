#include "automatic_repeated_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rt=repeated_drift_test;namespace rf=weighted_refresh_test;namespace wt=radius_walk_test;namespace cp=checkpoint_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"random sibling regraft science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model source(){fc::model m{};m.nodes=4;for(unsigned n=1;n<4;++n)m.state[n][0]=1;m.name[2]='a';m.name[3]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;}
rf::named_tree tree(bool unit=false){rf::named_tree out{};auto& m=out.tree;m.slots=m.count=m.source_nodes=4;m.edge_slots=3;const auto literal=source();
  for(uint64_t n=0;n<4;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;out.names[n]=literal.name[n];for(unsigned p=0;p<3;++p)m.nodes[n].bases[p]=literal.state[n][p];}
  for(uint64_t e=0;e<3;++e){const auto& a=literal.arcs[e];m.edges[e]={a.parent,a.child,unit&&e?1:a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return out;}
uint64_t draw(uint64_t& state,uint64_t bound){for(;;){if(!state)state=0x9e3779b97f4a7c15ULL;state^=state>>12;state^=state<<25;state^=state>>27;const auto raw=state*2685821657736338717ULL;if(raw>=(uint64_t{0}-bound)%bound)return raw%bound;}}
struct row{uint64_t attempts{},initial{},final{},attempt[10]{},src[10]{},dst[10]{};};
struct truth{row rows[10]{};uint64_t attempts{},initial{},final{};
  bool initialize(){initial=wt::keyed(1979,12);uint64_t rng=initial;const auto base=tree();
    for(unsigned i=0;i<10;++i){auto& r=rows[i];r.initial=rng;uint64_t accepted{};for(uint64_t a=1;a<=100&&accepted<10;++a){const auto src=1+draw(rng,3),dst=draw(rng,4);r.attempts=a;
        if(!rt::random_valid(base.tree,src,dst))continue;if(!rt::binary_sibling(base.tree,src,dst)||base.tree.valid(src,dst))return false;
        r.attempt[accepted]=a;r.src[accepted]=src;r.dst[accepted++]=dst;}if(accepted!=10)return false;r.final=rng;attempts+=r.attempts;}
    final=rng;return true;}};
cp::union_model expected(uint64_t iterations){cp::union_model out{};auto base=tree();if(!rt::add_named(out,base))return {};
  for(uint64_t i=0;i<iterations;++i){for(unsigned a=0;a<10;++a){auto alt=base;if(!rt::random_apply(alt.tree,2,3)||!rt::add_named(out,alt))return {};}
    if(!rt::add_named(out,base))return {};base=tree(true);}return out;}
void literals(){truth t{};REQUIRE(t.initialize());constexpr uint64_t attempts[]{5,12,29,38,40,44,52,55,58,64},per_iteration[]{64,39,65,36,70,48,53,53,46,37};
  for(unsigned i=0;i<10;++i)CHECK(t.rows[0].attempt[i]==attempts[i]&&t.rows[i].attempts==per_iteration[i]);CHECK(t.rows[0].final==5516841673101089582ULL&&t.rows[1].final==6894486072655769542ULL&&t.attempts==511&&t.final==13765646740078806686ULL);
  const auto one=expected(1),ten=expected(10);CHECK(one.nodes==4&&one.edges==3&&one.mutations()==1&&one.inputs==12&&one.source_nodes==48&&one.source_edges==36&&ten.inputs==111&&ten.source_nodes==444&&ten.source_edges==333);
  const auto base=tree();auto changed=base;REQUIRE(rt::random_apply(changed.tree,2,3));CHECK(changed.tree.slots==5&&changed.tree.edge_slots==6&&changed.tree.count==4&&!changed.tree.nodes[1].active&&changed.tree.nodes[4].active&&changed.tree.endpoint()==2);
  uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(changed.tree.score(score,ua,assigned));CHECK(score==1&&ua==1&&assigned[4][0]==1);
  for(uint64_t e=0;e<one.edges;++e)CHECK(fc::bits(one.arcs[e].weight)==fc::bits(one.roles[one.arcs[e].parent].kind==node_kind::ua?-0.0f:1.0f));}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,r,e)||!w.drop_graph(input,e))return false;for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits=1){larch3::dispatch_result r{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,out,r,e)){fprintf(stderr,"random regraft command %u/%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message);return false;}CHECK(r.committed_commands==commits);return true;}
bool number(const char* line,const char* key,uint64_t value){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* at=strstr(line,needle);if(!at)return false;at+=strlen(needle);char* end{};const auto got=strtoull(at,&end,10);return end>at&&got==value&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[32768]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
void history(const merge_metrics& m,uint64_t iterations){const auto want=expected(iterations);CHECK(m.graphs_added==want.inputs&&m.add_calls==want.inputs&&m.add_successes==want.inputs&&!m.add_failures&&m.source_nodes==want.source_nodes&&m.source_edges==want.source_edges&&m.duplicate_nodes==33*iterations&&m.duplicate_edges==33*iterations);}
void iteration(const larch3::resident_merger_random_rounds_report& r,const truth& want,unsigned i,bool excluded){const auto& a=r.last;const auto& t=want.rows[i];
  CHECK(r.completed&&r.completed_iterations==1&&r.attempted_pairs==t.attempts&&r.rejected_pairs==t.attempts-10&&r.generated==10&&r.alternatives_added==10&&r.baseline_added==1&&r.public_add_attempts==11&&r.rng_draws==2*t.attempts&&
    r.initial_rng_state==t.initial&&r.final_rng_state==t.final&&r.observed_pre_iteration_objective==uint64_t(!excluded)&&r.best_observed_objective==uint64_t(!excluded)&&a.sample_id==12+11*i&&a.generated==10&&a.ties==10&&!a.better&&!a.worse&&
    a.alternative_limit_reached&&!a.attempt_limit_reached&&a.initial.preparation.minimum_mutations==uint64_t(!excluded)&&a.initial.preparation.minimum_mutations_including_ua==1&&a.initial.rows[0].score==1&&a.initial.rows[0].ua_score==1&&
    a.baseline.verified&&a.baseline.add_attempted&&a.baseline.added&&!a.source.current_bytes&&!a.tree.current_bytes&&!a.working.current_bytes&&!a.assigned.current_bytes&&!a.controller.current_bytes);
  for(unsigned n=0;n<10;++n){const auto& b=a.alternatives[n];const auto& m=b.metrics;CHECK(b.id==13+11*i+n&&b.ordinal==n&&b.attempt==t.attempt[n]&&b.src==t.src[n]&&b.dst==t.dst[n]&&b.generated&&b.add_attempted&&b.added&&b.status==scored_spr_status::scored&&b.score==1&&b.ua_score==1&&
      m.accepted==1&&!m.rejected&&m.move.suppressed&&m.move.old_parent==1&&m.move.old_destination_parent==1&&m.move.new_parent==4&&m.move.removed_count==3&&m.move.new_count==3&&
      m.working.node_slots==5&&m.working.edge_slots==6&&m.working.live_nodes==4&&m.working.live_edges==3&&m.reassignment.source_score==2&&m.reassignment.score==1&&m.validation.ua_score==1);}
  history(r.merge,i+1);}
void response(FILE* out,const char* tag,const row& want,uint64_t first){char line[32768]{};REQUIRE(find(out,tag,line));CHECK(number(line,"attempted_pairs",want.attempts)&&number(line,"rejected_pairs",want.attempts-10)&&number(line,"generated",10)&&number(line,"alternatives_added",10)&&number(line,"baseline_added",1)&&number(line,"public_add_attempts",11)&&number(line,"rng_draws",2*want.attempts)&&number(line,"final_rng_state",want.final));
  if(first!=__UINT64_MAX__)CHECK(number(line,"first_iteration",first));}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,uint64_t iterations,error& e){for(auto input:held.h)REQUIRE(w.drop_graph(input,e));larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));history(p.common.merge,iterations);CHECK(!retired.released.current_bytes);memory_budget scratch{16*mib},writer{8*mib};const auto want=expected(iterations);const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(want.matches(*g));
  static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(want.matches(*g)&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e)&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));}
void run(const char* path,const char* directory,bool saved,bool scripted){truth want{};REQUIRE(want.initialize());memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};larch3::resident_merger_random_status_report copied{};
    for(unsigned i=0;i<(saved?2u:1u);++i){FILE* out=tmpfile();REQUIRE(out);if(scripted){const auto* command=!saved?"merger_optimize_random(builder,1979,1979,12,sampling(minimum_uniform,33554432,33554432),random(1,1,10,100));":i?"merger_optimize_step(builder,1);":
          "merger_optimize_random_begin(builder,1979,1979,12,sampling(minimum_ua_free_uniform,33554432,33554432),random(2,0,10,100));";REQUIRE(submit(f,w,command,out,e));}
      else{larch3::random_round_options p{};p.sample_seed=p.move_seed=1979;p.source_bytes=p.tree_bytes=32*mib;p.sampling_policy=minimum_sampling_policy::full_minimum_trees;
        if(saved){larch3::random_run_options run{};run.total_iterations=2;run.rounds=p;run.rounds.patience=0;run.rounds.root_policy=mutation_record_root_policy::exclude_ua;larch3::resident_merger_random_chunk_report r{};
          if(!i)REQUIRE(w.begin_merger_random(h,12,run,r,e));else REQUIRE(w.step_merger_random(h,1,r,e));iteration(r.work,want,i,true);CHECK(r.after.attempted_pairs==(i?103u:64u)&&r.after.rng_draws==(i?206u:128u)&&r.after.generated==10*(i+1)&&r.after.public_add_attempts==11*(i+1));REQUIRE(larch3::write_merger_random_chunk_response(out,"copied",!i,r));}
        else{larch3::resident_merger_random_rounds_report r{};REQUIRE(w.collect_merger_random_rounds(h,12,p,r,e));iteration(r,want,i,false);REQUIRE(larch3::write_merger_optimize_random_response(out,"copied",r));}}
      response(out,saved?(i?"merger_optimize_random_step":"merger_optimize_random_begin"):"merger_optimize_random",want.rows[i],saved?i:__UINT64_MAX__);fclose(out);
      if(saved){REQUIRE(w.inspect_merger_random(h,copied,e));const auto& p=copied.state.progress;CHECK(copied.ready&&copied.usable&&!copied.stale&&p.next_iteration==i+1&&p.terminal==bool(i)&&p.final_rng_state==want.rows[i].final&&p.observed_pre_iteration_objective==0&&p.best_observed_objective==0&&p.idle_iterations==i&&p.generated==10*(i+1)&&p.public_add_attempts==11*(i+1));
        out=tmpfile();REQUIRE(out&&submit(f,w,"merger_optimize_status(builder);",out,e,0));char line[32768]{};REQUIRE(find(out,"merger_optimize_random_status",line));CHECK(number(line,"ready",1)&&number(line,"usable",1));fclose(out);}
      bool same=frozen.count==fitch_test::frozen::size(*input);if(same)frozen.transfer(*input,nullptr,same);CHECK(same&&frozen.live==input->memory->current()&&!memcmp(&frozen.metrics,&input->metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&input->genome_storage.metrics(),sizeof frozen.genomes)&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16);}
    publish(w,h,held,directory,saved?2:1,e);if(saved){FILE* out=tmpfile();REQUIRE(out&&larch3::write_merger_random_status_response(out,"copied",copied));fclose(out);}
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-random-regraft-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{16*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(source(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  run(path,directory,false,false);run(path,directory,false,true);run(path,directory,true,false);run(path,directory,true,true);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("random binary siblings really regraft, re-Fitch and import unit-weight duplicate trees with exact continuous RNG and source-free payloads");return failures?1:0;}
