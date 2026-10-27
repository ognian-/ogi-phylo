#include "automatic_repeated_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rt=repeated_drift_test;namespace rf=weighted_refresh_test;namespace wt=radius_walk_test;namespace cp=checkpoint_test;
namespace ac=all_collect_test;namespace ct=collect_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"random materialization science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
uint64_t draw(uint64_t& state,uint64_t bound,uint64_t& draws){for(;;){if(!state)state=0x9e3779b97f4a7c15ULL;state^=state>>12;state^=state<<25;state^=state>>27;++draws;
  const auto raw=state*2685821657736338717ULL;if(raw>=(uint64_t{0}-bound)%bound)return raw%bound;}}
// Stored-genome DP and canonical partition order independently recover the
// unique ORIGINAL tree before its fresh Sankoff assignment. This also proves
// that the second CURRENT really follows the logical, not speculative, prefix.
bool minimum_tree(const cp::union_model& p,rf::named_tree& out,uint64_t& minimum,uint64_t& worlds){
  uint64_t costs[64]{},counts[64]{},root=none;bool ready[64]{};
  for(uint64_t n=0;n<p.nodes;++n)if(p.roles[n].kind==node_kind::ua)root=n;if(root==none)return false;
  for(uint64_t pass=0;pass<p.nodes;++pass)for(uint64_t n=0;n<p.nodes;++n)if(!ready[n]){const auto& role=p.roles[n];bool complete=true;uint64_t total{},product=1;
    for(uint64_t c=0;c<role.degree;++c){uint64_t best=none,ties{};for(uint64_t e=0;e<p.edges;++e){const auto& a=p.arcs[e];if(a.parent!=n||p.roles[a.child].leaves!=role.parts[c])continue;
        if(!ready[a.child]){complete=false;continue;}uint64_t cost=costs[a.child];for(unsigned s=0;s<3;++s)cost+=role.bases[s]!=p.roles[a.child].bases[s];
        if(cost<best){best=cost;ties=counts[a.child];}else if(cost==best)ties+=counts[a.child];}if(best==none)complete=false;else{total+=best;product*=ties;}}
    if(complete){ready[n]=true;costs[n]=total;counts[n]=product;}}
  if(!ready[root])return false;minimum=costs[root];worlds=counts[root];if(worlds!=1)return false;
  out={};auto& m=out.tree;uint64_t order[64]{root},size=1;
  for(uint64_t at=0;at<size;++at){const auto role=order[at];const auto& r=p.roles[role];auto& n=m.nodes[at];n.active=true;n.kind=r.kind;m.active[at]=at;out.names[at]=r.name;
    for(unsigned s=0;s<3;++s)n.bases[s]=r.bases[s];for(uint64_t c=0;c<r.degree;++c){uint64_t chosen=none,best=none;
      for(uint64_t e=0;e<p.edges;++e){const auto& a=p.arcs[e];if(a.parent!=role||p.roles[a.child].leaves!=r.parts[c])continue;uint64_t cost=costs[a.child];
        for(unsigned s=0;s<3;++s)cost+=r.bases[s]!=p.roles[a.child].bases[s];if(cost<best){best=cost;chosen=e;}}
      if(chosen==none||size==64)return false;const auto& a=p.arcs[chosen];const auto child=size++,edge=child-1;order[child]=a.child;n.children[n.degree++]=child;
      m.nodes[child].parent=at;m.nodes[child].incoming=edge;m.edges[edge]={at,child,a.weight,true};}}
  m.slots=m.count=m.source_nodes=size;m.edge_slots=size-1;return true;}
struct proposal{uint64_t before{},after{},draws{},src{},dst{},ordinal{},score{},ua{};bool valid{};};
struct iteration{proposal pairs[24]{};cp::union_model output{};uint64_t initial{},final{},physical_final{},attempts{},minimum{},score{},ua{},worlds{},occupancy[6]{};};
struct truth{iteration rows[2]{};
  bool initialize(){auto out=rt::base();uint64_t rng=wt::keyed(1979,12);
    for(unsigned i=0;i<2;++i){auto& r=rows[i];r.initial=rng;rf::named_tree raw{},base{};
      if(!minimum_tree(out,raw,r.minimum,r.worlds)||!rf::canonical_fitch(raw,base))return false;
      int32_t assigned[wt::capacity][3]{};if(!base.tree.score(r.score,r.ua,assigned))return false;
      uint64_t sources[wt::capacity]{},count{},accepted{},physical=rng;
      for(uint64_t n=0;n<base.tree.count;++n)if(base.tree.nodes[n].kind==node_kind::inner)sources[count++]=n;
      for(uint64_t n=0;n<base.tree.count;++n)if(base.tree.nodes[n].kind==node_kind::leaf)sources[count++]=n;
      for(unsigned a=0;a<24;++a){auto& q=r.pairs[a];q.before=physical;q.src=sources[draw(physical,count,q.draws)];q.dst=draw(physical,base.tree.count,q.draws);q.after=physical;
        q.valid=rt::random_valid(base.tree,q.src,q.dst);q.ordinal=accepted;
        if(q.valid){auto changed=base;if(!rt::random_apply(changed.tree,q.src,q.dst)||!changed.tree.score(q.score,q.ua,assigned))return false;++r.occupancy[a/4];
          if(accepted<10){if(!rt::add_named(out,changed))return false;++accepted;if(accepted==10){r.attempts=a+1;r.final=physical;}}}}
      if(accepted!=10||!rt::add_named(out,base))return false;r.physical_final=physical;r.output=out;rng=r.final;}
    return true;}};
void literals(){truth t{};REQUIRE(t.initialize());constexpr uint64_t attempts[2][10]{{2,3,7,8,10,11,15,16,18,21},{9,11,12,16,17,19,20,22,23,24}},
    src[2][10]{{6,6,9,7,6,7,8,7,8,9},{5,8,7,8,5,2,5,6,2,4}},dst[2][10]{{9,8,5,2,7,4,9,2,9,6},{9,2,6,1,6,7,2,1,5,1}},
    score[2][10]{{4,4,4,4,4,3,4,4,4,4},{4,3,3,3,4,4,3,4,3,3}},occupancy[2][6]{{2,2,2,2,1,1},{0,0,3,1,3,3}};
  CHECK(t.rows[0].initial==15525607012204094028ULL&&t.rows[0].attempts==21&&t.rows[0].final==11330314386948589888ULL&&t.rows[0].physical_final==4047980149282500430ULL&&
    t.rows[1].initial==t.rows[0].final&&t.rows[1].attempts==24&&t.rows[1].final==2940876657738626175ULL&&t.rows[1].physical_final==t.rows[1].final);
  for(unsigned i=0;i<2;++i){const auto& r=t.rows[i];CHECK(r.minimum==(i?3u:5u)&&r.score==(i?3u:4u)&&!r.ua&&r.worlds==1);unsigned n{};
    for(unsigned a=0;a<24;++a){const auto& q=r.pairs[a];CHECK(q.draws==2);if(!q.valid||a>=r.attempts)continue;CHECK(a+1==attempts[i][n]&&q.src==src[i][n]&&q.dst==dst[i][n]&&q.ordinal==n&&q.score==score[i][n]&&!q.ua);++n;}
    CHECK(n==10);for(unsigned b=0;b<6;++b)CHECK(r.occupancy[b]==occupancy[i][b]);}
  const auto& a=t.rows[0].output;const auto& b=t.rows[1].output;CHECK(a.nodes==25&&a.edges==45&&a.mutations()==27&&a.inputs==12&&a.source_nodes==121&&a.source_edges==111&&
    b.nodes==40&&b.edges==82&&b.mutations()==42&&b.inputs==23&&b.source_nodes==231&&b.source_edges==210);}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(unsigned workers){auto o=larch3_test::options(storage_backend::cdra,workers);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,h,r,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* at=strstr(line,needle);if(!at)return false;at+=strlen(needle);if(*at<'0'||*at>'9')return false;
  char* end{};const auto got=strtoull(at,&end,10);return got==expected&&end>at&&(!*end||*end==' '||*end=='\n');}
bool find(FILE* f,const char* tag,char (&line)[65536]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' ')return true;}return false;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* out,error& e,uint64_t commits){larch3::dispatch_result r{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,out,r,e)){fprintf(stderr,"random materialization command %u/%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message);return false;}CHECK(r.committed_commands==commits);return true;}
void history(const merge_metrics& m,const cp::union_model& want){CHECK(m.graphs_added==want.inputs&&m.add_calls==want.inputs&&m.add_successes==want.inputs&&!m.add_failures&&m.source_nodes==want.source_nodes&&m.source_edges==want.source_edges&&
  m.duplicate_nodes==want.source_nodes-want.inputs-(want.nodes-1)&&m.duplicate_edges==want.source_edges-want.edges&&!m.fragment_calls);}
larch3::random_round_options policy(bool parallel){larch3::random_round_options p{};p.sample_seed=p.move_seed=1979;p.source_bytes=p.tree_bytes=32*mib;
  p.sampling_policy=minimum_sampling_policy::full_minimum_trees;if(parallel)p.materialization={4,4*mib,16*mib};return p;}
void waves(const larch3::resident_random_iteration_report& r,const iteration& t,unsigned iteration,bool parallel){const auto& w=r.materialization_waves;
  if(!parallel){CHECK(!w.attempted&&!w.physical_pairs&&!w.generated&&!w.preparation_submitted&&!w.working.owners&&!w.assigned.owners);return;}
  CHECK(w.lanes==4&&w.lane_reserved_bytes==80*mib&&w.attempted==6&&w.completed==6&&w.physical_pairs==24&&w.physical_rng_draws==48&&w.initial_rng_state==t.initial&&w.final_rng_state==t.physical_final&&
    w.generated==10&&w.exhausted==14&&!w.failed&&!w.cancelled&&w.preparation_attempted==(iteration?4u:6u)&&w.preparation_submitted==10&&w.preparation_succeeded==10&&!w.preparation_failed&&!w.preparation_cancelled&&
    w.last_count==4&&w.last_generation_batch.submitted==4&&w.last_generation_batch.succeeded==4&&w.last_generation_batch.workers_requested==4&&w.last_generation_batch.workers_used==4&&
    w.last_generation_batch.scored==t.occupancy[5]&&w.last_generation_batch.exhausted==4-t.occupancy[5]&&w.last_preparation_batch.submitted==t.occupancy[5]&&w.last_preparation_batch.succeeded==t.occupancy[5]&&
    w.last_preparation_batch.workers_requested==4&&w.last_preparation_batch.workers_used==t.occupancy[5]&&w.working.owners==4&&w.assigned.owners==4&&w.working.limit_bytes==16*mib&&w.assigned.limit_bytes==64*mib&&
    !w.working.current_bytes&&!w.assigned.current_bytes&&w.working.peak_upper_bound_bytes&&w.assigned.peak_upper_bound_bytes);
  for(unsigned i=0;i<4;++i){const auto& a=w.last[i];const auto& q=t.pairs[20+i];const auto& p=a.proposal;const bool observed=21+i<=t.attempts;
    CHECK(p.attempt==21+i&&p.src==q.src&&p.dst==q.dst&&p.initial_rng_state==q.before&&p.final_rng_state==q.after&&p.rng_draws==2&&p.status==(q.valid?scored_spr_status::scored:scored_spr_status::exhausted)&&
      a.observed==observed&&a.generated==q.valid&&a.add_attempted==(observed&&q.valid)&&a.added==(observed&&q.valid));
    if(q.valid)CHECK(a.id==r.sample_id+1+q.ordinal&&a.ordinal==q.ordinal&&a.score==q.score&&a.ua_score==q.ua&&a.nodes==10&&a.edges==9&&a.mutations==q.score&&
      a.preparation_status==merge_preparation_status::succeeded&&a.preparation.prepared&&a.preparation.scope==merge_preparation_scope::structural&&a.preparation.kind==merge_preparation_kind::complete&&
      a.preparation.source_nodes==10&&a.preparation.source_edges==9&&a.preparation.structural_nodes==10&&a.prepared_add.attempted&&a.prepared_add.added&&a.prepared_add.structural);
    else CHECK(a.id==spr_no_id&&a.ordinal==spr_no_id&&!a.preparation.attempted&&!a.prepared_add.attempted);}}
void report(const larch3::resident_merger_random_rounds_report& r,const iteration& t,unsigned iteration,bool parallel){const auto& a=r.last;
  CHECK(r.admitted&&r.completed&&r.completed_iterations==1&&r.attempted_iterations==1&&r.attempted_pairs==t.attempts&&r.rejected_pairs==t.attempts-10&&r.rng_draws==2*t.attempts&&r.initial_rng_state==t.initial&&r.final_rng_state==t.final&&
    r.generated==10&&r.alternatives_added==10&&r.baseline_added==1&&r.public_add_attempts==11&&r.objective_observed&&r.observed_pre_iteration_objective==t.minimum&&r.best_observed_objective==t.minimum&&
    a.sample_id==12+11*iteration&&a.completed&&a.alternative_limit_reached&&!a.attempt_limit_reached&&a.last_proposal.attempt==t.attempts&&a.last_proposal.final_rng_state==t.final&&
    a.initial.preparation.minimum_mutations==t.minimum&&a.initial.preparation.minimum_trees==1&&a.initial.rows[0].id==a.sample_id&&a.initial.rows[0].score==t.score&&!a.initial.rows[0].ua_score&&
    a.baseline.verified&&a.baseline.add_attempted&&a.baseline.added&&a.baseline.score==t.score&&!a.source.current_bytes&&!a.tree.current_bytes&&!a.working.current_bytes&&!a.assigned.current_bytes&&!a.controller.current_bytes);
  unsigned count{};for(unsigned n=0;n<t.attempts;++n){const auto& q=t.pairs[n];if(!q.valid)continue;const auto& b=a.alternatives[count];
    CHECK(b.id==a.sample_id+1+count&&b.ordinal==count&&b.attempt==n+1&&b.src==q.src&&b.dst==q.dst&&b.score==q.score&&!b.ua_score&&b.generated&&b.add_attempted&&b.added&&b.status==scored_spr_status::scored&&
      b.metrics.initial_state==q.after&&b.metrics.final_state==q.after&&b.metrics.attempted==1&&b.metrics.accepted==1&&!b.metrics.rejected&&b.metrics.reassignment.score==q.score&&!b.metrics.validation.ua_score);++count;}
  CHECK(count==10&&a.better==(iteration?0u:1u)&&a.ties==(iteration?6u:9u)&&a.worse==(iteration?4u:0u));history(r.merge,t.output);waves(a,t,iteration,parallel);}
void state(const larch3::resident_merger_random_status_report& r,const iteration& t,unsigned iteration){const auto& p=r.state.operation.rounds;const auto& a=r.state.progress;
  CHECK(r.initialized&&!r.stale&&r.ready&&r.usable&&r.state.start==12&&r.state.operation.total_iterations==2&&p.materialization.lanes==4&&p.materialization.work_bytes==4*mib&&p.materialization.output_bytes==16*mib&&
    a.initialized&&!a.failed&&a.terminal==bool(iteration)&&a.next_iteration==iteration+1&&a.completed_iterations==iteration+1&&a.attempted_pairs==(iteration?45u:21u)&&a.rng_draws==(iteration?90u:42u)&&
    a.generated==10*(iteration+1)&&a.alternatives_added==10*(iteration+1)&&a.baseline_added==iteration+1&&a.public_add_attempts==11*(iteration+1)&&a.final_rng_state==t.final&&
    a.observed_pre_iteration_objective==t.minimum&&a.best_observed_objective==t.minimum&&!a.idle_iterations);}
void response(FILE* out,const char* tag,const iteration& t,bool parallel,unsigned iteration){char line[65536]{};REQUIRE(find(out,tag,line));CHECK(number(line,"attempted_pairs",t.attempts)&&number(line,"rejected_pairs",t.attempts-10)&&number(line,"generated",10)&&
    number(line,"alternatives_added",10)&&number(line,"baseline_added",1)&&number(line,"public_add_attempts",11)&&number(line,"rng_draws",2*t.attempts)&&number(line,"final_rng_state",t.final));
  REQUIRE(find(out,"merger_optimize_random_proposal",line));CHECK(number(line,"attempt",t.attempts)&&number(line,"final_rng_state",t.final));
  if(!parallel){CHECK(!find(out,"merger_optimize_random_materialization_policy",line)&&!find(out,"merger_optimize_random_materialization",line));return;}
  REQUIRE(find(out,"merger_optimize_random_materialization_policy",line));CHECK(number(line,"lanes",4)&&number(line,"work_limit_bytes",4*mib)&&number(line,"output_limit_bytes",16*mib));
  REQUIRE(find(out,"merger_optimize_random_materialization",line));CHECK(number(line,"attempted",6)&&number(line,"completed",6)&&number(line,"physical_pairs",24)&&number(line,"physical_rng_draws",48)&&
    number(line,"physical_initial_rng_state",t.initial)&&number(line,"physical_final_rng_state",t.physical_final)&&number(line,"generated",10)&&number(line,"exhausted",14)&&number(line,"preparation_attempted",iteration?4:6)&&
    number(line,"preparation_submitted",10)&&number(line,"preparation_succeeded",10)&&number(line,"generation_workers_requested",4)&&number(line,"generation_workers_used",4)&&number(line,"generation_submitted",4)&&
    number(line,"preparation_workers_requested",4)&&number(line,"preparation_workers_used",t.occupancy[5])&&number(line,"working_owners",4)&&number(line,"assigned_owners",4)&&
    number(line,"working_limit_bytes",16*mib)&&number(line,"assigned_limit_bytes",64*mib)&&number(line,"working_current_bytes",0)&&number(line,"assigned_current_bytes",0));
  REQUIRE(!fflush(out)&&!fseek(out,0,SEEK_SET));unsigned slot{};constexpr char prefix[]="merger_optimize_random_materialization_lane ";while(fgets(line,sizeof line,out)){if(strncmp(line,prefix,sizeof prefix-1))continue;
    REQUIRE(slot<4);const auto& q=t.pairs[20+slot];const bool observed=21+slot<=t.attempts;CHECK(number(line,"slot",slot)&&number(line,"native_id",21+slot)&&number(line,"attempt",21+slot)&&
      number(line,"src",q.src)&&number(line,"dst",q.dst)&&number(line,"initial_rng_state",q.before)&&number(line,"final_rng_state",q.after)&&number(line,"observed",observed)&&number(line,"generated",q.valid)&&
      number(line,"id",q.valid?13+11*iteration+q.ordinal:spr_no_id)&&number(line,"ordinal",q.valid?q.ordinal:spr_no_id)&&number(line,"prepared",q.valid)&&number(line,"added",q.valid&&observed));++slot;}CHECK(slot==4);}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,const cp::union_model& want,error& e){for(auto g:held.h)REQUIRE(w.drop_graph(g,e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e));history(p.common.merge,want);CHECK(!retired.released.current_bytes);
  memory_budget scratch{16*mib},writer{8*mib};const auto* g=w.graph_view(owned,e);REQUIRE(g);CHECK(want.matches(*g));static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK(want.matches(*g)&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e)&&w.object_count()==1&&!scratch.current()&&!writer.current()&&encoded.bytes_written==encoded.encoded_bytes&&!unlink(path));}
void run(const char* path,const char* directory,bool parallel,bool saved){truth want{};REQUIRE(want.initialize());memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options(parallel?4:1)};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* input=w.graph_view(held.h[0],e);REQUIRE(input);fitch_test::frozen frozen{*input};
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::command_frontend frontend{parse};larch3::resident_merger_random_status_report copied{};larch3::resident_merger_random_chunk_report first{};
    FILE* out=tmpfile();REQUIRE(out);if(saved){larch3::random_run_options p{};p.total_iterations=2;p.rounds=policy(true);p.rounds.patience=0;
      REQUIRE(w.begin_merger_random(h,12,p,first,e));report(first.work,want.rows[0],0,true);REQUIRE(larch3::write_merger_random_chunk_response(out,"copied",true,first));}
    else{larch3::resident_merger_random_rounds_report r{};REQUIRE(w.collect_merger_random_rounds(h,12,policy(parallel),r,e));report(r,want.rows[0],0,parallel);REQUIRE(larch3::write_merger_optimize_random_response(out,"copied",r));}
    response(out,saved?"merger_optimize_random_begin":"merger_optimize_random",want.rows[0],parallel,0);fclose(out);
    if(saved){REQUIRE(w.inspect_merger_random(h,copied,e));state(copied,want.rows[0],0);out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_step(builder,1);",out,e,1));
      response(out,"merger_optimize_random_step",want.rows[1],true,1);fclose(out);REQUIRE(w.inspect_merger_random(h,copied,e));state(copied,want.rows[1],1);
      out=tmpfile();REQUIRE(out&&submit(frontend,w,"merger_optimize_status(builder);",out,e,0));char line[65536]{};REQUIRE(find(out,"merger_optimize_random_status",line));CHECK(number(line,"ready",1)&&number(line,"usable",1));
      REQUIRE(find(out,"merger_optimize_random_materialization_policy",line));CHECK(number(line,"lanes",4)&&number(line,"work_limit_bytes",4*mib)&&number(line,"output_limit_bytes",16*mib));fclose(out);}
    bool same=frozen.count==fitch_test::frozen::size(*input);if(same)frozen.transfer(*input,nullptr,same);CHECK(same&&frozen.live==input->memory->current()&&!memcmp(&frozen.metrics,&input->metrics,sizeof frozen.metrics)&&
      !memcmp(&frozen.genomes,&input->genome_storage.metrics(),sizeof frozen.genomes)&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16);
    publish(w,h,held,directory,want.rows[saved?1:0].output,e);if(saved){out=tmpfile();REQUIRE(out&&larch3::write_merger_random_status_response(out,"copied",copied)&&larch3::write_merger_random_chunk_response(out,"copied",true,first));
      response(out,"merger_optimize_random_begin",want.rows[0],true,0);fclose(out);}
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-random-materialization-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!ct::emit(g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  run(path,directory,false,false);run(path,directory,true,false);run(path,directory,true,true);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("parallel random packets retain exact logical RNG/ALT order and CURRENT continuation while generation/preparation speculate in one bounded bank");return failures?1:0;}
