#include "automatic_repeated_drift_fixture.hpp"
#include "scored_spr_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace rt=repeated_drift_test;namespace rf=weighted_refresh_test;namespace ac=all_collect_test;namespace cp=checkpoint_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using run=larch3::random_run_options;using chunk=larch3::resident_merger_random_chunk_report;using status=larch3::resident_merger_random_status_report;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"random materialization guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies;};ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=512*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=0;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
run policy(){run p{};p.total_iterations=2;p.rounds.sample_seed=p.rounds.move_seed=1979;p.rounds.source_bytes=p.rounds.tree_bytes=16*mib;
  p.rounds.materialization={4,4*mib,16*mib};return p;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,input,e)&&w.begin_merger("builder",input,h,r,e)&&w.drop_graph(input,e);}
cp::union_model first(){auto out=rt::base();auto baseline=rf::initial(),alternative=baseline;
  if(!rt::random_apply(alternative.tree,6,9)||!rt::add_named(out,alternative)||!rt::add_named(out,baseline))return {};return out;}
void executor_preflight(){memory_budget memory{32*mib},controller{16*mib};graph source{},other{};error e{};
  REQUIRE(scored_spr_test::scored_fixture(source,{.memory=&memory},e)&&scored_spr_test::scored_fixture(other,{.memory=&memory},e));fitch_test::frozen frozen{source};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=256*mib},e));scored_spr_test::output_record records[2]{};constexpr scored_spr_pair pairs[]{{5,7},{5,5}};
    for(unsigned v=0;v<3;++v){scored_spr_job jobs[]{scored_spr_test::job(records[0],source,91,pairs,1),scored_spr_test::job(records[1],source,92,pairs+1,1)};
      if(v==0)jobs[1].output=jobs[0].output;if(v==1)jobs[1].proposals=jobs[0].proposals;if(v==2)jobs[1].incumbent=&other;
      const saved before{jobs};const saved logs0{records[0].proposals};const saved logs1{records[1].proposals};const auto ledger=observe(controller);scored_spr_batch_metrics batch{};
      CHECK(!executor.run_scored_spr(jobs,2,batch,e)&&e.code==errc::invalid_graph&&before.matches(jobs)&&logs0.matches(records[0].proposals)&&logs1.matches(records[1].proposals)&&
        same(ledger,observe(controller))&&!batch.submitted&&!batch.workers_used&&frozen.unchanged(source));
      for(auto& r:records)CHECK(!r.snapshot.memory&&!r.output.memory&&!r.work_memory.current()&&!r.output_memory.current()&&!r.work_memory.allocation_count()&&!r.output_memory.allocation_count());}
    scored_spr_job jobs[]{scored_spr_test::job(records[0],source,91,pairs,1),scored_spr_test::job(records[1],source,92,pairs+1,1)};scored_spr_batch_metrics batch{};
    REQUIRE(executor.run_scored_spr(jobs,2,batch,e));CHECK(batch.workers_used==2&&batch.submitted==2&&batch.succeeded==2&&batch.scored==1&&batch.exhausted==1&&!batch.failed&&!batch.cancelled&&
      jobs[0].status==scored_spr_status::scored&&jobs[1].status==scored_spr_status::exhausted&&scored_spr_test::exact_output(source,jobs[0],e)&&frozen.unchanged(source));
  }CHECK(!controller.current());}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,const run& p,errc code,error& e){status before{},after{};REQUIRE(w.inspect_merger_random(h,before,e));const saved state{before.state};const auto memory=observe(main);const auto held=w.reserved_bytes();chunk r{};
  CHECK(!w.begin_merger_random(h,12,p,r,e)&&!r.admitted&&e.code==code&&!r.work.last.initial.snapshot.attempted&&!r.work.public_add_attempts&&!r.work.last.materialization_waves.physical_pairs&&same(memory,observe(main))&&w.reserved_bytes()==held);
  REQUIRE(w.inspect_merger_random(h,after,e));CHECK(state.matches(after.state)&&before.current_revision==after.current_revision&&before.status.nodes==after.status.nodes&&before.status.edges==after.status.edges);}
void admission(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto serial=policy();serial.rounds.materialization={1,__UINT64_MAX__,__UINT64_MAX__};serial.rounds.max_alternatives=serial.rounds.total_attempts=1;chunk r{};
    REQUIRE(w.begin_merger_random(h,12,serial,r,e));CHECK(r.work.reserved_bytes==168*mib&&!r.work.last.materialization_waves.lanes&&!r.work.last.materialization_waves.physical_pairs);
    for(unsigned v=0;v<6;++v){auto p=policy();if(v==0)p.rounds.materialization.lanes=0;if(v==1)p.rounds.materialization.lanes=5;
      if(v==2)p.rounds.materialization.work_bytes=0;if(v==3)p.rounds.materialization.output_bytes=0;
      if(v==4)p.rounds.materialization.work_bytes=__UINT64_MAX__;if(v==5)p.rounds.materialization.work_bytes=__UINT64_MAX__/4+1;
      cheap(w,main,h,p,v<4?errc::resource_limit:errc::overflow,e);}}
  CHECK(!main.current());
  {auto o=options();o.aggregate_bytes=248*mib-1;larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=policy();cheap(w,main,h,p,errc::resource_limit,e);}
  CHECK(!main.current());
  {ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=policy();REQUIRE(stop.request_stop());
    const auto before=observe(main);chunk r{};CHECK(!w.begin_merger_random(h,12,p,r,e)&&!r.admitted&&r.cancelled&&!r.work.last.initial.snapshot.attempted&&same(before,observe(main)));}
  CHECK(!main.current());}
void retired(const chunk& r,uint64_t output=16*mib){const auto& x=r.work.last;const auto& m=x.materialization_waves;
  CHECK(!x.source.current_bytes&&!x.tree.current_bytes&&!x.working.current_bytes&&!x.assigned.current_bytes&&!x.controller.current_bytes&&!m.working.current_bytes&&!m.assigned.current_bytes&&
    m.lanes==4&&m.lane_reserved_bytes==4*(4*mib+output)&&m.working.owners==4&&m.assigned.owners==4&&m.working.limit_bytes==16*mib&&m.assigned.limit_bytes==4*output);}
bool read(FILE* f,char* bytes,size_t size){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(bytes,1,size-1,f);bytes[n]=0;return !ferror(f)&&n<size-1;}
void copied(const chunk& r){auto standalone=r.work;standalone.operation.patience=1;for(unsigned writer=0;writer<2;++writer){FILE* f=tmpfile();REQUIRE(f);char bytes[131072]{};
    CHECK((writer?larch3::write_merger_random_chunk_response(f,"copy",true,r):larch3::write_merger_optimize_random_response(f,"copy",standalone))&&read(f,bytes,sizeof bytes)&&
      strstr(bytes,"merger_optimize_random_materialization_policy copy lanes=4 work_limit_bytes=4194304 output_limit_bytes=16777216")&&strstr(bytes,"physical_pairs=4 physical_rng_draws=8")&&
      strstr(bytes,"observed=0 generated=1 id=18446744073709551615 ordinal=18446744073709551615 score=4"));fclose(f);}
  for(unsigned v=0;v<9;++v){auto bad=r;auto& m=bad.work.last.materialization_waves;if(v==0)m.last_count=5;if(v==1)m.lanes=5;if(v==2)m.physical_pairs=1;
    if(v==3)m.last[2].observed=true;if(v==4)m.last[2].id=14;if(v==5)m.last[1].added=false;if(v==6)m.last[1].preparation.prepared=false;if(v==7)m.working.current_bytes=1;if(v==8)m={};
    FILE* f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_random_chunk_response(f,"copy",true,bad)&&ftell(f)==0);fclose(f);}}
void binding_and_epipe(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,error& e){status before{},after{};REQUIRE(w.inspect_merger_random(h,before,e));const saved owned{before.state};
  const auto memory=observe(main);const auto held=w.reserved_bytes();for(unsigned i=0;i<3;++i){auto p=before.state.operation;if(i==0)p.rounds.materialization.lanes=3;if(i==1)++p.rounds.materialization.work_bytes;if(i==2)++p.rounds.materialization.output_bytes;
    auto cursor=before.state;const saved state{cursor};chunk rejected{};CHECK(!w.collect_merger_random_chunk(h,12,p,cursor,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&state.matches(cursor)&&same(memory,observe(main))&&w.reserved_bytes()==held);
    REQUIRE(w.inspect_merger_random(h,after,e));CHECK(owned.matches(after.state));}
  FILE* copy=tmpfile();REQUIRE(copy);CHECK(larch3::write_merger_random_status_response(copy,"status",before));fclose(copy);auto invalid=before;invalid.state.operation.rounds.materialization.output_bytes=0;
  copy=tmpfile();REQUIRE(copy);CHECK(!larch3::write_merger_random_status_response(copy,"status",invalid)&&ftell(copy)==0);fclose(copy);
  memory_budget parse{16*mib};larch3::command_frontend frontend{parse};larch3::dispatch_result d{};constexpr char source[]="merger_optimize_step(builder,1);drop(prior);";
  REQUIRE(frontend.begin({reinterpret_cast<const uint8_t*>(source),sizeof source-1},e)&&frontend.refine(4,e)==larch3::parse_status::ready);int descriptors[2]{};REQUIRE(!pipe(descriptors)&&!close(descriptors[0]));
  const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);FILE* sink=fdopen(descriptors[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));
  CHECK(!frontend.dispatch(w,sink,d,e)&&e.code==errc::io&&d.committed_commands==1);fclose(sink);signal(SIGPIPE,previous);REQUIRE(w.inspect_merger_random(h,after,e));const auto& p=after.state.progress;
  CHECK(after.initialized&&!after.stale&&after.ready&&after.usable&&p.next_iteration==2&&p.completed_iterations==2&&p.terminal&&p.iteration_limit_reached&&p.generated==2&&p.alternatives_added==2&&p.baseline_added==2&&p.public_add_attempts==4);
  const saved final{after.state};const auto allocations=main.allocation_count();CHECK(!frontend.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&main.allocation_count()==allocations);REQUIRE(w.inspect_merger_random(h,after,e));CHECK(final.matches(after.state));}
void pipeline(const char* path,unsigned kind){memory_budget main{64*mib};error e{};auto o=options();if(kind==2)o.max_nodes=24;
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report pub{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,pub,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};auto p=policy();
    if(!kind)p.rounds.max_alternatives=1;if(kind==1)p.rounds.materialization.output_bytes=1;chunk r{};const auto current=main.current(),held=w.reserved_bytes();
    CHECK(w.begin_merger_random(h,12,p,r,e)==(kind==0)&&r.admitted&&r.completed==(kind==0)&&r.after.initialized&&r.after.failed==(kind!=0)&&r.after.terminal==(kind!=0)&&
      r.after.attempted_iterations==1&&r.after.completed_iterations==uint64_t(!kind)&&r.after.next_iteration==uint64_t(!kind)&&r.work.objective_observed==!kind&&
      r.work.reserved_bytes==(kind==1?200*mib+4:264*mib)&&main.current()==current&&w.reserved_bytes()==held&&held==112*mib&&frozen.unchanged(*original));
    const auto& x=r.work.last;const auto& m=x.materialization_waves;const auto& batch=m.last_generation_batch;
    CHECK(m.lanes==4&&m.attempted==(kind==2?3u:1u)&&m.completed==(kind==1?0u:kind==2?3u:1u)&&m.physical_pairs==(kind==2?12u:4u)&&m.physical_rng_draws==(kind==2?24u:8u)&&
      m.initial_rng_state==15525607012204094028ULL&&m.last_count==4&&batch.workers_used==4&&batch.submitted==4&&!batch.cancelled&&
      m.generated==(kind==1?0u:kind==2?6u:2u)&&m.exhausted==(kind==2?6u:2u)&&m.failed==(kind==1?2u:0u)&&!m.cancelled&&
      batch.scored==(kind==1?0u:2u)&&batch.exhausted==2&&batch.failed==(kind==1?2u:0u)&&batch.succeeded==(kind==1?2u:4u));
    CHECK(m.preparation_attempted==(kind==1?0u:kind==2?3u:1u)&&m.preparation_submitted==m.generated&&m.preparation_succeeded==m.generated&&!m.preparation_failed&&!m.preparation_cancelled&&
      m.last_preparation_batch.started==(kind!=1)&&m.last_preparation_batch.submitted==(kind==1?0u:2u)&&m.last_preparation_batch.succeeded==(kind==1?0u:2u));
    const uint64_t logical=kind==2?11:2,generated=kind==2?6:kind==1?0:1,added=kind==2?5:kind==1?0:1,public_calls=kind==2?6:kind==1?0:2;
    CHECK(r.work.attempted_pairs==logical&&r.work.rejected_pairs==(kind==2?5u:1u)&&r.work.generated==generated&&r.work.alternatives_added==added&&r.work.baseline_added==uint64_t(!kind)&&r.work.public_add_attempts==public_calls&&
      r.work.rng_draws==2*logical&&r.after.rng_draws==2*logical&&r.after.generated==generated&&r.after.alternatives_added==added&&r.after.public_add_attempts==public_calls&&
      r.work.final_rng_state==(kind==2?10170139018515497426ULL:11425745910834879095ULL)&&m.final_rng_state==(kind==2?17084516132910932002ULL:8416619904619199860ULL)&&
      x.last_proposal.attempt==logical&&x.baseline.verified&&x.baseline.add_attempted==!kind&&x.baseline.added==!kind&&
      r.work.merge.graphs_added==(kind==2?6u:kind==1?1u:3u)&&r.work.merge.add_calls==(kind==2?7u:kind==1?1u:3u)&&r.work.merge.add_failures==uint64_t(kind==2));
    for(unsigned i=0;i<4;++i){const auto& l=m.last[i];CHECK(l.proposal.attempt==(kind==2?9u:1u)+i&&l.proposal.rng_draws==2&&l.observed==(i<(kind==2?3u:2u)));
      if(i>=uint64_t(kind==2?3:2))CHECK(l.id==spr_no_id&&l.ordinal==spr_no_id&&!l.add_attempted&&!l.added&&!l.prepared_add.attempted);}
    if(!kind){const auto& a=m.last[1];const auto& suffix=m.last[2];CHECK(x.alternative_limit_reached&&!x.attempt_limit_reached&&a.generated&&a.id==13&&!a.ordinal&&a.add_attempted&&a.added&&
        suffix.generated&&!suffix.observed&&suffix.proposal.src==6&&suffix.proposal.dst==8&&suffix.score==4&&suffix.preparation_status==merge_preparation_status::succeeded&&suffix.preparation.prepared&&!suffix.prepared_add.attempted&&
        r.work.merge.source_nodes==31&&r.work.merge.source_edges==30);copied(r);
      larch3::object_handle output{};REQUIRE(w.publish_merger_prepared("first",h,output,pub,e));const auto* graph=w.graph_view(output,e);REQUIRE(graph);const auto want=first();CHECK(want.nodes==16&&want.edges==24&&want.mutations()==17&&want.matches(*graph));
      binding_and_epipe(w,main,h,e);CHECK(w.graph_view(prior,e)==original&&frozen.unchanged(*original));}
    else {CHECK(!r.work.objective_observed&&r.problem==errc::resource_limit&&!x.baseline.add_attempted);
      if(kind==1)CHECK(x.alternatives[0].attempt==2&&!x.alternatives[0].generated&&x.alternatives[0].status==scored_spr_status::failed&&m.last[1].observed&&m.last[1].proposal.problem==errc::resource_limit&&
        !m.last[2].observed&&m.last[2].proposal.status==scored_spr_status::failed&&!m.preparation_attempted&&r.work.status.phase==larch3::merger_phase::ready);
      else CHECK(x.alternatives[5].attempt==11&&x.alternatives[5].add_attempted&&!x.alternatives[5].added&&
        m.last[1].id==17&&m.last[1].ordinal==4&&m.last[1].added&&m.last[2].id==18&&m.last[2].ordinal==5&&m.last[2].prepared_add.attempted&&!m.last[2].prepared_add.added&&
        r.work.status.phase==larch3::merger_phase::failed&&r.work.merge.source_nodes==61&&r.work.merge.source_edges==57);
      status before{},after{};REQUIRE(w.inspect_merger_random(h,before,e));CHECK(before.initialized&&!before.stale&&before.usable==(kind==1)&&before.state.progress.mutation_revision==before.current_revision);const saved state{before.state};const auto ledger=observe(main);chunk rejected{};
      CHECK(!w.step_merger_random(h,1,rejected,e)&&!rejected.admitted&&e.code==errc::invalid_graph&&same(ledger,observe(main)));REQUIRE(w.inspect_merger_random(h,after,e));CHECK(state.matches(after.state));
      larch3::object_handle output{};if(kind==1){REQUIRE(w.publish_merger_prepared("seed",h,output,pub,e));const auto* graph=w.graph_view(output,e);REQUIRE(graph);CHECK(rt::base().matches(*graph));}
      else{larch3::resident_merger_publish_report denied{};CHECK(!w.publish_merger("poison",h,output,denied,e)&&!output.owner);}}
    retired(r,kind==1?1:16*mib);auto standalone=r.work;standalone.operation.patience=1;for(unsigned writer=0;writer<2;++writer){FILE* f=tmpfile();REQUIRE(f);CHECK(writer?larch3::write_merger_random_chunk_response(f,"copy",true,r):larch3::write_merger_optimize_random_response(f,"copy",standalone));fclose(f);}
    larch3::resident_merger_retire_report released{};REQUIRE(w.retire_merger(h,released,e));CHECK(!released.released.current_bytes&&frozen.unchanged(*original)&&rt::base().matches(*original));
    if(!kind)copied(r);else{FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_random_chunk_response(f,"retired",true,r));fclose(f);}
  }CHECK(!main.current());}
} // namespace
int main(){executor_preflight();char directory[]="/tmp/ogi-random-materialization-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};if(!ac::ct::emit(source,{.memory=&memory},e)||!save_native(source,path,writer,e))return 1;}
  admission(path);pipeline(path,0);pipeline(path,1);pipeline(path,2);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("random materialization guards pass");return failures?1:0;}
