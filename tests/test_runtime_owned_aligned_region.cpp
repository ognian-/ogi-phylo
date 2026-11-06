// Independent C321 original, authored from frozen public laws and closed C320
// fixtures. The five production engines, not a replacement executor, are used.
#include "fitch_fixture.hpp"
#include "sampling_fixture.hpp"
#include "scored_spr_fixture.hpp"
#include "rs_chart_optimize_fixture.hpp"
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/validation_batch.hpp>
#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/rs_chart_session.hpp>
#include <ogi_phylo/rs_spr_descent_session.hpp>
#include <ogi/owned_aligned_region.hpp>
#include <ogi/atomic.hpp>
#include <ogi/new.hpp>
#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The reviewed no-TLS filter publishes one immutable controller identity.
// Workers return before reading any plain injection counter or arm flag.
static bool injection_ready{},injection_armed{};
static pthread_t injection_owner{};
static uint64_t injection_calls{},injection_ordinal{},injection_hits{};
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t n){
 if(!ogi::atomic_load(&injection_ready,ogi::memory_order::acquire)||!pthread_equal(pthread_self(),injection_owner))return __real_malloc(n);
 if(injection_armed&&++injection_calls==injection_ordinal){++injection_hits;errno=ENOMEM;return nullptr;}
 return __real_malloc(n);
}

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
constexpr uint32_t workers_set[]{1,4};
constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
constexpr genome_mode genome_modes[]{genome_mode::copied,genome_mode::shared};
const char* stage="setup";uint64_t calls{},science_checks{},root2[5]{},root3[5]{},later_failures{},injected_successes{},parallel_chart{},parallel_spr{};
[[noreturn]]void fail(const char* x,int line){fprintf(stderr,"runtime aligned region:%d %s stage=%s calls=%llu\n",line,x,stage,(unsigned long long)calls);abort();}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
load_options output(memory_budget& m,storage_backend s=storage_backend::chain,genome_mode g=genome_mode::shared){return {.memory=&m,.storage=s,.genomes=g,.force_hash_collisions=true};}
void arm(uint64_t ordinal){injection_calls=injection_hits=0;injection_ordinal=ordinal;injection_armed=ordinal!=0;}
void disarm(){injection_armed=false;}
enum class trial {normal,partial,prestop,short_cap,concurrent_stop};
struct stop_context{ogi::stop_source* source{};bool go{};};
void* stop_thread(void* argument){auto& c=*static_cast<stop_context*>(argument);while(!ogi::atomic_load(&c.go,ogi::memory_order::acquire))sched_yield();timespec delay{0,100000};nanosleep(&delay,nullptr);c.source->request_stop();return nullptr;}
void launch_stop(trial t,stop_context& context,pthread_t& thread){if(t==trial::concurrent_stop){CHECK(pthread_create(&thread,nullptr,stop_thread,&context)==0);ogi::atomic_store(&context.go,true,ogi::memory_order::release);}}
void join_stop(trial t,pthread_t thread){if(t==trial::concurrent_stop)CHECK(pthread_join(thread,nullptr)==0);}
template<class M>void drained(const M& m,const memory_budget& c){CHECK(!c.current()&&!c.scratch_current());CHECK(m.succeeded+m.failed+m.cancelled<=4);}
template<class M>void runtime(unsigned engine,const M& m,const memory_budget& c,unsigned workers){
 CHECK(m.workers_used==workers&&m.queue_bytes&&m.queue_capacity==m.queue_bytes&&m.frame_bytes&&m.scope_bytes&&m.control_bytes);
 CHECK(m.stack_bytes>=uint64_t(workers)*(uint64_t{256}<<10)&&m.stack_bytes<=m.control_bytes);
 CHECK(m.peak_active_job_lifetimes<=workers);
 // A zero legacy scored/anchored observation claims neither no activity nor CPU overlap.
 if(engine==0||engine==1)CHECK(m.peak_active_job_lifetimes>0);
 CHECK(c.allocation_count()==3&&!c.tracked_copy_bytes());
}
void fault(unsigned engine,uint64_t ordinal,bool okay,uint64_t submitted,uint64_t acquired,errc problem){
 if(!ordinal)return;
 // Exactly three positive roots, with no extra budgeted root allocation, are
 // the frozen public migration law. Persistent acquisition has one prior owner.
 const uint64_t prior=engine==4?1:0;
 if(injection_hits&&!okay&&!submitted&&problem==errc::resource_limit){
  if(acquired==prior+1)++root2[engine];else if(acquired==prior+2)++root3[engine];else ++later_failures;
 }else if(injection_hits&&okay)++injected_successes;else if(injection_hits)++later_failures;
}
template<class M>void outcome(unsigned engine,trial t,bool okay,const M& m,const memory_budget& c,uint64_t ordinal){
 drained(m,c);
 if(ordinal)return;
 if(t==trial::normal)CHECK(okay&&m.succeeded==4&&!m.failed&&!m.cancelled);
 if(t==trial::partial)CHECK(!okay&&m.succeeded==3&&m.failed==1&&!m.cancelled);
 if(t==trial::prestop){
  CHECK(!okay&&m.cancelled==4&&!m.succeeded&&!m.failed);
  if(engine==1)CHECK(!c.allocation_count()&&!m.submitted&&!m.peak_active_job_lifetimes&&!m.workers_used);
  else{CHECK(c.allocation_count()<=3);if(engine==0)CHECK(!m.peak_active_job_lifetimes);}
 }
 if(t==trial::short_cap)CHECK(!okay&&!m.submitted&&!m.succeeded&&!c.allocation_count());
 if(t==trial::concurrent_stop){CHECK(m.succeeded+m.cancelled==4&&!m.failed);if(m.cancelled)CHECK(!okay);else CHECK(okay);}
}

struct fitch_record{memory_budget memory{16*mib};graph value{};};
uint64_t fitch_case(unsigned workers,storage_backend backend,genome_mode genomes,trial t=trial::normal,uint64_t aggregate=128*mib,uint64_t ordinal=0){
 stage="Fitch all three roots, exact Sankoff witness, admission/rollback/join";
 memory_budget source_memory{32*mib},control{16*mib},tiny{128};error e{};graph source{};tree_fitch owner{};
 CHECK(fitch_test::fixture(source,output(source_memory),e)&&owner.initialize(source,output(source_memory),e));fitch_test::frozen frozen{source};
 fitch_record records[4]{};fitch_job jobs[4]{};for(unsigned i=0;i<4;++i)jobs[i]={.id=3-i,.owner=&owner,.output=&records[i].value,.options=output(records[i].memory,backend,genomes)};
 if(t==trial::partial)jobs[1].options.memory=&tiny;
 ogi::stop_source stop{};if(t==trial::prestop)CHECK(stop.request_stop());
 fitch_batch_options options{.memory=&control,.workers=workers,.aggregate_owned_bytes=aggregate,.cancellation=stop.get_token()};fitch_batch_metrics m{};
 stop_context context{&stop};pthread_t thread{};launch_stop(t,context,thread);
 arm(ordinal);++calls;const bool okay=fitch_batch(jobs,4,options,m,e);disarm();join_stop(t,thread);
 outcome(0,t,okay,m,control,ordinal);fault(0,ordinal,okay,m.submitted,control.allocation_count(),e.code);CHECK(frozen.unchanged(source));
 if(okay)runtime(0,m,control,workers);
 uint64_t live=source_memory.current(),peaks=source_memory.peak()+control.peak();
 for(unsigned i=0;i<4;++i){CHECK(jobs[i].status!=fitch_job_status::running);if(jobs[i].status==fitch_job_status::succeeded){uint64_t total{},ua{};CHECK(fitch_test::exact(source,records[i].value,total,ua,e)&&total==6&&jobs[i].reassignment.score==6&&jobs[i].validation.score==6&&jobs[i].validation.ua_score==ua);++science_checks;}
  if(t==trial::prestop)CHECK(jobs[i].status==fitch_job_status::cancelled&&!records[i].memory.scratch_current()&&!records[i].value.memory);
  if(!m.submitted||t==trial::prestop)CHECK(!records[i].memory.current()&&!records[i].value.finalized);live+=records[i].memory.current();peaks+=records[i].memory.peak();}
 if(okay)CHECK(m.owned_live_bytes==live&&m.owned_peak_upper_bound_bytes==peaks);
 return m.aggregate_reserved_bytes;
}
struct scratch_record{memory_budget memory{4*mib};};
uint64_t validation_case(unsigned workers,storage_backend backend,genome_mode genomes,trial t=trial::normal,uint64_t aggregate=64*mib,uint64_t ordinal=0){
 stage="validation all three roots, whole DAG semantics and released private scratch";
 memory_budget source_memory{64*mib},control{16*mib},tiny{1};graph source{};error e{};CHECK(sampling_test::fixture(source,output(source_memory,backend,genomes),e));sampling_test::frozen_tables frozen{source};
 scratch_record scratch[4]{};validation_job jobs[4]{};for(unsigned i=0;i<4;++i)jobs[i]={.source=&source,.options=output(scratch[i].memory)};
 if(t==trial::partial)jobs[1].options.memory=&tiny;ogi::stop_source stop{};if(t==trial::prestop)CHECK(stop.request_stop());
 validation_batch_options options{.memory=&control,.workers=workers,.aggregate_owned_bytes=aggregate,.cancellation=stop.get_token()};validation_batch_metrics m{};
 stop_context context{&stop};pthread_t thread{};launch_stop(t,context,thread);
 arm(ordinal);++calls;const bool okay=validation_batch(jobs,4,options,m,e);disarm();join_stop(t,thread);outcome(1,t,okay,m,control,ordinal);fault(1,ordinal,okay,m.submitted,control.allocation_count(),e.code);
 CHECK(frozen.unchanged(source));if(okay)runtime(1,m,control,workers);
 for(auto& j:jobs){CHECK(j.status!=validation_job_status::running);CHECK(!j.options.memory->current()&&!j.options.memory->scratch_current());
  if(t==trial::prestop)CHECK(j.status==validation_job_status::cancelled&&!j.validation.nodes_checked&&!j.validation.edges_checked&&!j.options.memory->allocation_count());
  if(j.status==validation_job_status::succeeded){CHECK(!j.validation.tree_fast_path&&j.validation.nodes_checked==9&&j.validation.edges_checked==13&&j.problem.code==errc::none);++science_checks;}}
 if(okay)CHECK(m.owned_live_bytes==source_memory.current()&&m.aggregate_reserved_bytes==source_memory.current()+16*mib+m.control_bytes);
 return m.aggregate_reserved_bytes;
}
constexpr scored_spr_pair scored_pair{5,7};
uint64_t scored_case(unsigned workers,storage_backend backend,genome_mode genomes,trial t=trial::normal,uint64_t aggregate=256*mib,uint64_t ordinal=0){
 stage="scored SPR all three roots, actual accepted move and whole independent replay";
 memory_budget source_memory{32*mib},control{16*mib},tiny{1};graph source{};error e{};CHECK(scored_spr_test::scored_fixture(source,output(source_memory),e));fitch_test::frozen frozen{source};
 scored_spr_test::output_record records[4]{};scored_spr_job jobs[4]{};for(unsigned i=0;i<4;++i)jobs[i]=scored_spr_test::job(records[i],source,3-i,&scored_pair,1,backend,genomes,true);
 if(t==trial::partial)jobs[1].options.output.memory=&tiny;ogi::stop_source stop{};if(t==trial::prestop)CHECK(stop.request_stop());
 scored_spr_batch_options options{.memory=&control,.workers=workers,.aggregate_owned_bytes=aggregate,.cancellation=stop.get_token()};scored_spr_batch_metrics m{};
 stop_context context{&stop};pthread_t thread{};launch_stop(t,context,thread);
 arm(ordinal);++calls;const bool okay=scored_spr_batch(jobs,4,options,m,e);disarm();join_stop(t,thread);outcome(2,t,okay,m,control,ordinal);fault(2,ordinal,okay,m.submitted,control.allocation_count(),e.code);
 CHECK(frozen.unchanged(source));if(okay)runtime(2,m,control,workers);
 for(unsigned i=0;i<4;++i){CHECK(jobs[i].status!=scored_spr_status::running);if(jobs[i].status==scored_spr_status::scored){CHECK(scored_spr_test::exact_output(source,jobs[i],e)&&jobs[i].metrics.validation.score==1);++science_checks;}
  if(t==trial::prestop)CHECK(jobs[i].status==scored_spr_status::cancelled&&!records[i].work_memory.scratch_current()&&!records[i].output_memory.scratch_current()&&!records[i].snapshot.memory&&!records[i].snapshot.finalized&&!records[i].output.memory&&!records[i].output.finalized);
  if(!m.submitted||t==trial::prestop)CHECK(!records[i].work_memory.current()&&!records[i].output_memory.current());}
 if(okay){scored_spr_selection selected{};CHECK(select_scored_spr(jobs,4,2,selected,e)&&selected.improved&&selected.id==0&&selected.score==1);}
 return m.aggregate_reserved_bytes;
}

// Closed anchored fixture, including non-reference GCT boundary. This remains
// a literal graph, not an atlas-generated expectation.
constexpr uint64_t anchor_parents[]{none,0,1,2,2,3,3,4,4,1};
constexpr int32_t anchor_states[10][3]{{0,0,0},{2,1,3},{2,1,3},{2,1,3},{2,1,3},{0,1,0},{1,1,0},{0,1,0},{1,1,0},{0,0,0}};
bool anchor_fixture(graph& g,const load_options& o,error& e){
 uint64_t changes{};for(uint64_t n=1;n<10;++n)for(unsigned p=0;p<3;++p)changes+=anchor_states[n][p]!=anchor_states[anchor_parents[n]][p];
 if(!g.initialize({.nodes=10,.edges=9,.mutations=changes,.alleles=changes,.strings=64,.samples=5,.annotations=1},o,e))return false;
 for(unsigned i=0;i<64;++i)g.strings[i]=uint8_t(i+32);g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};g.reference_id={3,4};g.newick={7,4};g.annotations[0]={40,8};
 uint64_t children[10]{},clades[10]{},sample{},m{};for(uint64_t n=1;n<10;++n)++children[anchor_parents[n]];
 for(uint64_t n=0;n<10;++n){auto& v=g.nodes[n];v.source_id=n%2?-17:991;v.label={32,7};v.annotation_count=1;
  if(!children[n]){g.strings[16+sample*2]='l';g.strings[17+sample*2]=uint8_t('0'+sample);g.samples[sample]={16+sample*2,2};v.samples_begin=sample;v.sample_count=1;v.compat_sample_present=true;v.compat_sample=g.samples[sample++];}
  if(!n)continue;auto& x=g.edges[n-1];x={.source_id=n%2?-99:711,.parent=anchor_parents[n],.child=n,.clade=clades[anchor_parents[n]]++,.mutation_begin=m,.weight=n==2?-0.0f:float(n+1)};
  for(unsigned p=0;p<3;++p)if(anchor_states[n][p]!=anchor_states[anchor_parents[n]][p]){g.mutations[m]={.position=int32_t(p+1),.parent=anchor_states[anchor_parents[n]][p],.reference=0,.has_reference=true,.alleles_begin=m,.allele_count=1};g.alleles[m++]=anchor_states[n][p];++x.mutation_count;}}
 return finalize_graph(g,o,e);
}
bool anchored_optimum(const graph& in,const graph& out,uint64_t total){
 if(in.nodes.size()>32||in.nodes.size()!=out.nodes.size()||in.edges.size()!=out.edges.size())return false;
 uint64_t score{};
 for(int32_t site=1;site<=3;++site){uint64_t cost[32][4]{};uint8_t mask[32]{};int32_t chosen[32]{};
  for(uint64_t j=in.nodes.size();j-- >0;){const auto n=in.topological[j];uint64_t minimum=none;
   for(int32_t state=0;state<4;++state){uint64_t c{};if(in.nodes[n].kind==node_kind::leaf)c=fitch_test::base(in,n,site)==state?0:1000000;
    else for(uint64_t k=0;k<in.nodes[n].outgoing_count;++k){const auto child=in.edges[in.outgoing[in.nodes[n].outgoing_begin+k]].child;uint64_t best=none;for(int32_t b=0;b<4;++b){const auto value=cost[child][b]+uint64_t(state!=b);if(value<best)best=value;}c+=best;}
    cost[n][state]=c;if(c<minimum){minimum=c;mask[n]=uint8_t(1u<<state);}else if(c==minimum)mask[n]|=uint8_t(1u<<state);}}
  score+=cost[in.root][fitch_test::base(in,in.root,site)];
  for(uint64_t j=0;j<in.nodes.size();++j){const auto n=in.topological[j];auto state=fitch_test::base(in,in.root,site);if(n!=in.root){state=chosen[in.edges[in.incoming[in.nodes[n].incoming_begin]].parent];if(!(mask[n]&(1u<<state))){state=0;while(!(mask[n]&(1u<<state)))++state;}}chosen[n]=state;if(fitch_test::base(out,n,site)!=state)return false;}}
 return score==total;
}
struct anchor_record{memory_budget fm{16*mib},nm{16*mib},sm{16*mib},om{16*mib};graph fragment{},normalized{},snapshot{},value{};scored_spr_proposal proposals[8]{};};
constexpr scored_spr_pair anchor_pair{4,7};
anchored_job anchor_job(anchor_record& r,const anchor_handle& h,unsigned id,storage_backend backend,genome_mode genomes){
 return {.id=id,.anchor=&h,.fragment=&r.fragment,.normalized=&r.normalized,.snapshot=&r.snapshot,.output=&r.value,
  .fragment_options=output(r.fm,backend,genomes),.normalization_options=output(r.nm,backend,genomes),
  .candidate_options={.snapshot=output(r.sm,backend,genomes),.output=output(r.om,backend,genomes),.seed=scored_spr_seed(1979,id),.max_attempts=8,.prescribed=&anchor_pair,.prescribed_count=1},.proposals=r.proposals,.proposal_capacity=8};
}
uint64_t anchored_case(unsigned workers,storage_backend backend,genome_mode genomes,trial t=trial::normal,uint64_t aggregate=512*mib,uint64_t ordinal=0){
 stage="anchored all three roots, boundary-aware normalization and chosen accepted move";
 memory_budget source_memory{32*mib},atlas_memory{32*mib},control{16*mib},tiny{1};graph source{};error e{};CHECK(anchor_fixture(source,output(source_memory),e));anchored_source atlas{};CHECK(atlas.initialize(source,17,output(atlas_memory),e));anchor_handle h{};CHECK(atlas.prepare_anchor(2,h,e));fitch_test::frozen frozen{source};
 anchor_record records[4]{};anchored_job jobs[4]{};for(unsigned i=0;i<4;++i)jobs[i]=anchor_job(records[i],h,3-i,backend,genomes);
 if(t==trial::partial)jobs[1].fragment_options.memory=&tiny;ogi::stop_source stop{};if(t==trial::prestop)CHECK(stop.request_stop());
 anchored_batch_options options{.memory=&control,.workers=workers,.aggregate_owned_bytes=aggregate,.cancellation=stop.get_token()};anchored_batch_metrics m{};
 stop_context context{&stop};pthread_t thread{};launch_stop(t,context,thread);
 arm(ordinal);++calls;const bool okay=anchored_batch(atlas,jobs,4,options,m,e);disarm();join_stop(t,thread);outcome(3,t,okay,m,control,ordinal);fault(3,ordinal,okay,m.submitted,control.allocation_count(),e.code);
 CHECK(frozen.unchanged(source));if(okay)runtime(3,m,control,workers);
 for(unsigned i=0;i<4;++i){auto& j=jobs[i];CHECK(j.status!=anchored_job_status::running);if(j.status==anchored_job_status::succeeded){CHECK(j.original_score==8&&j.normalized_score==4&&j.selected_score==3&&j.improved&&j.selected_candidate&&j.selected==&records[i].value);CHECK(anchored_optimum(records[i].fragment,records[i].normalized,4)&&anchored_optimum(records[i].snapshot,records[i].value,3));CHECK(fitch_test::base(records[i].value,0,2)==1);++science_checks;}
  if(t==trial::prestop)CHECK(j.status==anchored_job_status::cancelled&&!records[i].fm.scratch_current()&&!records[i].nm.scratch_current()&&!records[i].sm.scratch_current()&&!records[i].om.scratch_current()&&!records[i].fragment.memory&&!records[i].fragment.finalized&&!records[i].normalized.memory&&!records[i].normalized.finalized&&!records[i].snapshot.memory&&!records[i].snapshot.finalized&&!records[i].value.memory&&!records[i].value.finalized);
  if(!m.submitted||t==trial::prestop)CHECK(!records[i].fm.current()&&!records[i].nm.current()&&!records[i].sm.current()&&!records[i].om.current());}
 return m.aggregate_reserved_bytes;
}

void retire(rs_fold& x){x.~rs_fold();::new(static_cast<void*>(&x))rs_fold{};CHECK(!x.usable());}
template<class M>void execution(const M& x,const sampling_executor_plan& plan,unsigned workers){
 CHECK(x.attempted&&x.completed&&!x.cancelled&&x.runtime_stack_bytes<=x.runtime_control_bytes);
 if(x.parallel_tiles){CHECK(workers==4&&x.prepared&&x.joined&&x.drained&&x.joins&&x.drains&&x.submitted&&x.succeeded==x.submitted&&!x.failed);
  const uint64_t expected_workers=x.lanes_peak<uint64_t(workers)?x.lanes_peak:uint64_t(workers);
  if(x.runtime_control_bytes!=plan.owned_bytes||x.runtime_stack_bytes!=plan.runtime.stack_bytes||x.workers_used!=expected_workers||x.lanes_peak<2||x.lanes_peak>workers)
   fprintf(stderr,"execution report mismatch actual_control=%llu expected_control=%llu actual_stack=%llu expected_stack=%llu actual_workers=%llu expected_workers=%llu configured_workers=%u parallel_tiles=%llu submitted=%llu lanes_peak=%llu peak_active_jobs=%llu\n",
    (unsigned long long)x.runtime_control_bytes,(unsigned long long)plan.owned_bytes,(unsigned long long)x.runtime_stack_bytes,(unsigned long long)plan.runtime.stack_bytes,(unsigned long long)x.workers_used,(unsigned long long)expected_workers,workers,(unsigned long long)x.parallel_tiles,(unsigned long long)x.submitted,(unsigned long long)x.lanes_peak,(unsigned long long)x.peak_active_jobs);
  CHECK(x.runtime_control_bytes==plan.owned_bytes&&x.runtime_stack_bytes==plan.runtime.stack_bytes&&x.workers_used==expected_workers&&x.lanes_peak>=2&&x.lanes_peak<=workers);}
}
void chart_on_same_pool(sampling_executor& executor,const sampling_executor_plan& plan,unsigned workers){
 stage="persistent roots reused by actual chart columns, source retirement and owned witness";
 namespace f=rs_chart_test;namespace b=rs_scaffold_test;namespace g=rs_chart_optimize_test;namespace p=rs_chart_prefix_test;
 memory_budget sources{64*mib},primary{64*mib},alternate{64*mib},domain{64*mib},query{64*mib};error e{};
 {rs_fold carrier{},donor{};const auto data=b::observations();f::initialize(carrier,sources,b::display(15),data);f::initialize(donor,sources,b::display(),data);const rs_fold* inputs[]{&donor};
  auto finite=p::six(true);finite.swapped=true;unsigned zero[6]{};const auto truth=g::prefix(finite,0,zero,data);CHECK(truth.best_total==13&&truth.best_ua==1&&truth.best_rank==51);
  rs_chart_session_limits limits{};limits.family.kernel.work.max_work=5294967296ULL;limits.family.kernel.tile_classes=2;limits.max_prefixes=4294967396ULL;limits.max_extra_witnesses=4294967297ULL;
  rs_chart_session session{};rs_chart_session_metrics m{};rs_chart_execution_metrics x{};CHECK(session.begin_parallel(carrier,inputs,1,{3,6},output(primary),alternate,domain,query,limits,executor,{workers,64*mib},m,x,e));++calls;execution(x,plan,workers);parallel_chart+=x.parallel_tiles;
  CHECK(m.phase==rs_chart_session_phase::paused&&!m.search.completed&&m.search.upper_bound==14);retire(carrier);retire(donor);
  while(m.phase==rs_chart_session_phase::paused){const auto before=m.prefixes_completed;CHECK(session.advance_parallel(1,executor,{workers,64*mib},m,x,e));++calls;CHECK(m.prefixes_completed-before<=1);execution(x,plan,workers);parallel_chart+=x.parallel_tiles;}
  CHECK(m.phase==rs_chart_session_phase::complete&&m.search.completed&&m.search.optimal&&m.prefixes_completed==22&&m.search.upper_bound==13&&m.search.verification.ua_score==1&&m.search.selected_derivation==51);
  rs_fold value{};CHECK(session.finish(value,m,e));session.reset();CHECK(!domain.current()&&!query.current());f::exact(value,b::display(),data);memory_budget scratch{16*mib};rs_score_metrics score{};CHECK(value.score({},score,e,&scratch)&&score.completed&&score.score==13&&score.ua_score==1&&!scratch.current());++science_checks;retire(value);
 }CHECK(!sources.current()&&!primary.current()&&!alternate.current()&&!domain.current()&&!query.current());
}
void spr_on_same_pool(sampling_executor& executor,const sampling_executor_plan& plan,unsigned workers){
 stage="persistent roots reused by actual SPR columns and complete 68-move sweep";
 namespace cf=rs_context_test;namespace o=rs_spr_batch_test;memory_budget source_memory{16*mib},query{16*mib},owned{16*mib};error e{};
 cf::domain data{};data.sites=8;constexpr uint8_t columns[4][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},{1,1,1,2,1,2},{3,1,1,1,1,1}};
 for(unsigned s=0;s<8;++s){data.reference[s]=uint8_t((s%4==3)+(s>=4?2:0));for(unsigned leaf=0;leaf<6;++leaf){const auto mask=columns[s%4][leaf];data.masks[leaf][s]=uint8_t(s<4?mask:((mask<<2)|(mask>>2))&15);}}
 const char* shape="(((a,b),c),((d,e),f))";const auto tree=o::authored_tree(shape);const auto truth=o::independent(tree,data);CHECK(truth.baseline==14&&truth.baseline_ua==2&&truth.score==10&&truth.ua==2&&truth.moves==68);
 {rs_fold source{};{memory_budget raw{16*mib};graph g{};rs_fold_metrics m{};CHECK(cf::fixture(g,output(raw),e,shape,data)&&source.initialize(g,output(source_memory),rs_normalization::input_order_left_comb,{},m,e));}
  rs_spr_limits limits{};limits.reuse_inside=true;limits.cut_batch=1;limits.tile_classes=4;limits.work.max_work=1000000000;
  rs_spr_session session{};rs_spr_session_metrics m{};CHECK(session.begin(source,query,limits,m,e));retire(source);rs_spr_execution_metrics x{};bool four_lane_seen{};
  while(m.phase==rs_spr_session_phase::paused){CHECK(session.advance_parallel(1,executor,{workers,128*mib},m,x,e));++calls;execution(x,plan,workers);if(workers==4&&x.parallel_tiles&&x.lanes_peak==4&&x.workers_used==4&&x.submitted>=4)four_lane_seen=true;parallel_spr+=x.parallel_tiles;}
  if(workers==4)CHECK(four_lane_seen);
  CHECK(m.phase==rs_spr_session_phase::scanned&&m.neighborhood_complete&&m.sweep.moves_scored==68&&m.sweep.cuts_completed==10);
  rs_fold value{};CHECK(session.finish(value,output(owned),m,e));CHECK(m.phase==rs_spr_session_phase::finished&&m.sweep.completed&&m.retained&&!m.retained_is_seed&&m.retained_score==10&&m.retained_ua_score==2);session.reset();CHECK(!query.current());o::same_topology(value,truth.tree);const auto independent=o::full_assignments(truth.tree,data);CHECK(independent.total==10&&independent.ua==2);memory_budget scratch{16*mib};rs_score_metrics score{};CHECK(value.score({},score,e,&scratch)&&score.completed&&score.score==10&&score.ua_score==2&&!scratch.current());++science_checks;retire(value);
 }CHECK(!source_memory.current()&&!query.current()&&!owned.current());
}

struct sample_record{memory_budget memory{16*mib};graph value{};};
bool initialize_scoped(sampling_executor& executor,const sampling_batch_options& options,error& result){
 const auto facade=options;error local{};const bool okay=executor.initialize(4,facade,local);result=local;return okay;
}
void persistent(unsigned workers,storage_backend backend,genome_mode genomes){
 stage="persistent three roots, actual owner sizeof charge, repeated scopes/failure/stop";
 memory_budget control{16*mib};sample_record retained[4]{};
 {memory_budget source_memory{32*mib};graph source{};error e{};CHECK(sampling_test::fixture(source,output(source_memory),e,true));tree_sampler sampler{};CHECK(sampler.initialize(source,output(source_memory),e));sampling_test::frozen_tables frozen{source};
  // The same prepared pool also runs the closed chart/SPR families, whose
  // existing fixture requests this512MiB aggregate ceiling.
  ogi::stop_source stop{};sampling_batch_options options{.memory=&control,.workers=workers,.aggregate_owned_bytes=512*mib,.cancellation=stop.get_token()};sampling_executor_plan plan{};const auto allocations=control.allocation_count();CHECK(sampling_executor::requirements(4,options,plan,e));CHECK(!control.current()&&control.allocation_count()==allocations);
  CHECK(plan.owner_bytes>16&&plan.owned_bytes==plan.owner_bytes+plan.runtime.control_bytes&&plan.runtime.stack_bytes<=plan.runtime.control_bytes);
  {sampling_executor executor{};CHECK(initialize_scoped(executor,options,e));++calls;CHECK(control.current()==plan.owned_bytes&&control.scratch_current()==plan.runtime.control_bytes&&control.allocation_count()==4&&!control.tracked_copy_bytes());
   // Calls occur after initialize's temporary error/options facades are gone.
   for(unsigned turn=0;turn<4;++turn){sample_record records[4]{};sampling_job jobs[4]{};memory_budget tiny{128};for(unsigned i=0;i<4;++i)jobs[i]={.id=3-i,.output=&records[i].value,.options=output(records[i].memory,backend,genomes)};
    if(turn==1)jobs[1].options.memory=&tiny;sampling_batch_metrics m{};const bool okay=executor.run(sampler,1979,jobs,4,m,e);++calls;
    CHECK(okay==(turn!=1));CHECK(m.succeeded==(turn==1?3u:4u)&&m.failed==(turn==1?1u:0u)&&!m.cancelled&&m.workers_used==workers);
    for(unsigned i=0;i<4;++i){CHECK(jobs[i].status!=sampling_job_status::running&&jobs[i].status!=sampling_job_status::pending);if(jobs[i].status==sampling_job_status::succeeded){CHECK(sampling_test::oracle_matches(source,records[i].value,1979,jobs[i].id,jobs[i].sampling)&&sampling_test::literal_states(records[i].value,true)&&sampling_test::exact_payloads(source,records[i].value));++science_checks;}}
    CHECK(control.current()==plan.owned_bytes&&control.scratch_current()==plan.runtime.control_bytes&&control.allocation_count()==4&&frozen.unchanged(source));
   }
   chart_on_same_pool(executor,plan,workers);spr_on_same_pool(executor,plan,workers);CHECK(control.current()==plan.owned_bytes&&control.allocation_count()==4);
   sampling_job final[4]{};for(unsigned i=0;i<4;++i)final[i]={.id=i,.output=&retained[i].value,.options=output(retained[i].memory,backend,genomes)};sampling_batch_metrics m{};CHECK(executor.run(sampler,1979,final,4,m,e));++calls;
   CHECK(m.succeeded==4&&frozen.unchanged(source));
   {sample_record cancelled[4]{};sampling_job jobs[4]{};for(unsigned i=0;i<4;++i)jobs[i]={.id=i,.output=&cancelled[i].value,.options=output(cancelled[i].memory,backend,genomes)};
    stop_context context{&stop};pthread_t thread{};launch_stop(trial::concurrent_stop,context,thread);const bool okay=executor.run(sampler,1979,jobs,4,m,e);++calls;join_stop(trial::concurrent_stop,thread);
    CHECK(m.succeeded+m.cancelled==4&&!m.failed);if(m.cancelled)CHECK(!okay);else CHECK(okay);
    for(unsigned i=0;i<4;++i){CHECK(jobs[i].status!=sampling_job_status::pending&&jobs[i].status!=sampling_job_status::running);if(jobs[i].status==sampling_job_status::succeeded){CHECK(sampling_test::oracle_matches(source,cancelled[i].value,1979,jobs[i].id,jobs[i].sampling)&&sampling_test::exact_payloads(source,cancelled[i].value));++science_checks;}}
   }
   {sample_record cancelled[4]{};sampling_job jobs[4]{};for(unsigned i=0;i<4;++i)jobs[i]={.id=i,.output=&cancelled[i].value,.options=output(cancelled[i].memory,backend,genomes)};
    CHECK(!executor.run(sampler,1979,jobs,4,m,e)&&m.cancelled==4&&!m.succeeded);++calls;for(auto& r:cancelled)CHECK(!r.memory.current()&&!r.value.finalized);}
   CHECK(control.current()==plan.owned_bytes&&control.allocation_count()==4&&frozen.unchanged(source));executor.stop();CHECK(control.current()==plan.owned_bytes&&control.scratch_current()==plan.runtime.control_bytes);
   printf("persistent actual owner charge=%llu roots=%llu owned=%llu declared aligned-owner sizeof=%zu stack-subset=%llu workers=%u\n",(unsigned long long)plan.owner_bytes,(unsigned long long)plan.runtime.control_bytes,(unsigned long long)plan.owned_bytes,sizeof(ogi::owned_aligned_region),(unsigned long long)plan.runtime.stack_bytes,workers);
  }CHECK(!control.current()&&!control.scratch_current());
 }CHECK(!control.current());
 // The pool, sampler, source and source budget have retired. Each output owns
 // its payload independently and remains valid under its own live budget.
 for(auto& r:retained){error e{};CHECK(sampling_test::literal_states(r.value,true)&&validate_semantics(r.value,output(r.memory),e));++science_checks;}
}
void persistent_faults(){
 stage="persistent owner plus second/third root partial failure, complete rollback";
 for(uint64_t ordinal=1;ordinal<=6;++ordinal){memory_budget control{16*mib};error e{};sampling_batch_options options{.memory=&control,.workers=4,.aggregate_owned_bytes=128*mib};sampling_executor_plan plan{};CHECK(sampling_executor::requirements(4,options,plan,e));
  bool okay{};uint64_t acquired{};errc problem{};{sampling_executor executor{};arm(ordinal);++calls;okay=initialize_scoped(executor,options,e);disarm();acquired=control.allocation_count();problem=e.code;if(okay)CHECK(control.current()==plan.owned_bytes&&acquired==4);else CHECK(control.current()<=plan.owned_bytes&&control.scratch_current()<=plan.runtime.control_bytes&&control.scratch_current()<=control.current()&&acquired<=4);}
  CHECK(!control.current()&&!control.scratch_current());fault(4,ordinal,okay,0,acquired,problem);
  {sampling_executor recovery{};CHECK(initialize_scoped(recovery,options,e));CHECK(control.current()==plan.owned_bytes);recovery.stop();CHECK(control.current()==plan.owned_bytes);}CHECK(!control.current()&&!control.scratch_current());
 }
}
using batch_case=uint64_t(*)(unsigned,storage_backend,genome_mode,trial,uint64_t,uint64_t);
void matrix(){
 constexpr batch_case batches[]{fitch_case,validation_case,scored_case,anchored_case};constexpr uint64_t caps[]{128*mib,64*mib,256*mib,512*mib};
 for(unsigned engine=0;engine<4;++engine){auto run=batches[engine];for(auto backend:backends)for(auto genomes:genome_modes)for(unsigned workers:workers_set)run(workers,backend,genomes,trial::normal,caps[engine],0);
  const auto reserved=run(4,storage_backend::chain,genome_mode::shared,trial::normal,caps[engine],0);CHECK(reserved>1);
  run(4,storage_backend::chain,genome_mode::shared,trial::normal,reserved,0);run(4,storage_backend::chain,genome_mode::shared,trial::short_cap,reserved-1,0);
  for(unsigned workers:workers_set){run(workers,storage_backend::chain,genome_mode::shared,trial::partial,caps[engine],0);run(workers,storage_backend::chain,genome_mode::shared,trial::prestop,caps[engine],0);}
  run(4,storage_backend::chain,genome_mode::shared,trial::concurrent_stop,caps[engine],0);
  // Fixed before execution; no adaptive fitting to allocation outcomes.
  for(uint64_t ordinal=1;ordinal<=6;++ordinal)run(4,storage_backend::chain,genome_mode::shared,trial::normal,caps[engine],ordinal);
  run(4,storage_backend::chain,genome_mode::shared,trial::normal,caps[engine],0);
 }
 for(unsigned workers:workers_set)persistent(workers,workers==1?storage_backend::chain:storage_backend::cdra,workers==1?genome_mode::copied:genome_mode::shared);
 persistent_faults();for(unsigned engine=0;engine<5;++engine){printf("engine=%u actual root2 rollback=%llu root3 rollback=%llu\n",engine,(unsigned long long)root2[engine],(unsigned long long)root3[engine]);CHECK(root2[engine]&&root3[engine]);}
 CHECK(parallel_chart&&parallel_spr);
}
}
int main(){injection_owner=pthread_self();ogi::atomic_store(&injection_ready,true,ogi::memory_order::release);matrix();
 printf("all five owned-aligned runtime workflows PASS calls=%llu science=%llu chart-parallel-tiles=%llu SPR-parallel-tiles=%llu later-faults=%llu injected-survivors=%llu\n",(unsigned long long)calls,(unsigned long long)science_checks,(unsigned long long)parallel_chart,(unsigned long long)parallel_spr,(unsigned long long)later_failures,(unsigned long long)injected_successes);return 0;}
