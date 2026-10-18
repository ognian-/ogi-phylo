#include "scored_spr_fixture.hpp"
#include <ogi/atomic.hpp>
#include <pthread.h>
#include <sched.h>
using namespace scored_spr_test;
namespace {
int failures{};void check(bool value,int line){if(!value){printf("Scored SPR batch assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
constexpr scored_spr_pair accepted{5,7};
void setup(output_record* records,scored_spr_job* jobs,size_t count,const graph& source,storage_backend pool=storage_backend::chain,
           genome_mode mode=genome_mode::shared){for(size_t i=0;i<count;++i)jobs[i]=job(records[i],source,count-i-1,&accepted,1,pool,mode,true);}
void identity(storage_backend pool,genome_mode mode,uint32_t workers){memory_budget sm{uint64_t{32}<<20},control{uint64_t{16}<<20};
  {load_options so{.memory=&sm};graph source{};error err{};CHECK(scored_fixture(source,so,err));frozen saved{source};output_record out[4]{};scored_spr_job jobs[4]{};setup(out,jobs,4,source,pool,mode);
    auto* stable=&jobs[0];scored_spr_batch_options o{.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{256}<<20};scored_spr_batch_metrics m{};
    CHECK(scored_spr_batch(jobs,4,o,m,err));CHECK(m.submitted==4&&m.succeeded==4&&m.scored==4&&!m.exhausted&&!m.failed&&!m.cancelled&&m.workers_used==workers);
    uint64_t live=sm.current()+control.current(),peaks=sm.peak()+control.peak();
    for(size_t i=0;i<4;++i){CHECK(jobs[i].id==3-i&&jobs[i].status==scored_spr_status::scored&&exact_output(source,jobs[i],err));
      live+=out[i].work_memory.current()+out[i].output_memory.current();peaks+=out[i].work_memory.peak()+out[i].output_memory.peak();}
    CHECK(m.owned_live_bytes==live&&m.owned_peak_upper_bound_bytes==peaks&&live<=peaks&&control.current()==0&&control.scratch_current()==0);
    CHECK(m.queue_bytes&&m.queue_capacity==m.queue_bytes&&m.frame_bytes&&m.scope_bytes&&m.control_bytes&&m.stack_bytes>=uint64_t(workers)*o.worker_stack_bytes);
    CHECK(stable==&jobs[0]&&saved.unchanged(source));scored_spr_selection selected{};CHECK(select_scored_spr(jobs,4,2,selected,err)&&selected.id==0&&selected.slot==3&&selected.score==1);
  }CHECK(sm.current()==0&&control.current()==0);
}
void admission_and_failure(){memory_budget sm{uint64_t{32}<<20};load_options so{.memory=&sm};graph source{},other{};error err{};CHECK(scored_fixture(source,so,err));CHECK(scored_fixture(other,so,err));frozen saved{source};
  for(unsigned variant=0;variant<24;++variant){memory_budget control{variant==12?128:uint64_t{16}<<20},huge{__UINT64_MAX__};
    output_record out[4]{};scored_spr_job jobs[4]{};setup(out,jobs,4,source);scored_spr_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{256}<<20};
    if(variant==0)o.workers=0;if(variant==1)o.memory=nullptr;if(variant==2)jobs[0].snapshot=nullptr;if(variant==3)jobs[1].options.snapshot.memory=jobs[0].options.snapshot.memory;
    if(variant==4)jobs[1].options.output.memory=jobs[0].options.snapshot.memory;if(variant==5)jobs[0].options.output.memory=&sm;
    if(variant==6)jobs[0].options.snapshot.memory=&sm;if(variant==7)o.aggregate_owned_bytes=1;if(variant==8)o.maximum_frame_bytes=1;
    if(variant==9)o.worker_stack_bytes=1;if(variant==10)jobs[0].options.output.memory=&huge;if(variant==11)o.maximum_frame_bytes=__UINT64_MAX__;
    if(variant==13)jobs[0].incumbent=nullptr;if(variant==14)jobs[1].incumbent=&other;if(variant==15)jobs[1].id=jobs[0].id;
    if(variant==16)jobs[1].snapshot=jobs[0].snapshot;if(variant==17)jobs[1].output=jobs[0].snapshot;if(variant==18)jobs[0].output=&source;
    if(variant==19)jobs[0].options.snapshot.memory=&control;if(variant==20)jobs[1].proposals=jobs[0].proposals;
    if(variant==21)jobs[1].proposals=jobs[0].proposals+1;if(variant==22)jobs[0].proposals=nullptr;if(variant==23)jobs[0].proposal_capacity=0;
    // Full declared spans must be disjoint, even when a prescribed job uses one
    // record. Expose two actually overlapping effective records for variant21.
    if(variant==21){jobs[0].options.prescribed=nullptr;jobs[0].options.prescribed_count=0;jobs[0].options.max_attempts=2;}
    scored_spr_batch_metrics m{};CHECK(!scored_spr_batch(jobs,4,o,m,err));CHECK(!m.succeeded&&control.current()==0&&control.scratch_current()==0&&saved.unchanged(source));
    for(const auto& j:jobs)CHECK(j.status!=scored_spr_status::running&&j.status!=scored_spr_status::scored);}
  for(uint32_t workers=1;workers<=4;workers*=2){memory_budget control{uint64_t{16}<<20},tiny{1};output_record out[4]{};scored_spr_job jobs[4]{};setup(out,jobs,4,source);
    jobs[1].options.output.memory=&tiny;scored_spr_batch_options o{.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{256}<<20};scored_spr_batch_metrics m{};
    CHECK(!scored_spr_batch(jobs,4,o,m,err));CHECK(m.scored==3&&m.succeeded==3&&m.failed==1&&!m.cancelled&&jobs[1].problem.code==errc::resource_limit);
    for(size_t i=0;i<4;++i)if(i!=1)CHECK(exact_output(source,jobs[i],err));scored_spr_selection selection{};CHECK(!select_scored_spr(jobs,4,2,selection,err));
    output_record fresh[4]{};scored_spr_job retry[4]{};setup(fresh,retry,4,source);CHECK(scored_spr_batch(retry,4,o,m,err)&&m.scored==4&&control.current()==0);}
  for(bool reverse:booleans){memory_budget control{uint64_t{16}<<20},tiny{1};output_record out[4]{};scored_spr_job jobs[4]{};setup(out,jobs,4,source);
    jobs[0].id=reverse?7:9;jobs[0].options.output.memory=&tiny;jobs[1].id=reverse?9:7;jobs[1].options.algorithm.max_node_site_work=0;
    scored_spr_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{256}<<20};scored_spr_batch_metrics m{};
    CHECK(!scored_spr_batch(jobs,4,o,m,err));CHECK(m.failed==2&&m.scored==2&&!m.cancelled);
    const auto& expected=jobs[reverse?0:1].problem;CHECK(err.code==expected.code&&err.offset==expected.offset&&err.message==expected.message);}
  CHECK(saved.unchanged(source));
}
void exact_cap_and_exhaustion(){memory_budget sm{uint64_t{32}<<20},control{uint64_t{16}<<20};load_options so{.memory=&sm};graph source{},single{};error err{};CHECK(scored_fixture(source,so,err));CHECK(single_leaf(single,so,err));
  uint64_t reservation{};{output_record out[4]{};scored_spr_job jobs[4]{};setup(out,jobs,4,source);scored_spr_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{256}<<20};
    scored_spr_batch_metrics m{};CHECK(scored_spr_batch(jobs,4,o,m,err));reservation=m.aggregate_reserved_bytes;}
  for(bool short_one:booleans){output_record out[4]{};scored_spr_job jobs[4]{};setup(out,jobs,4,source);scored_spr_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=reservation-uint64_t(short_one)};
    scored_spr_batch_metrics m{};const auto before=control.allocation_count();CHECK(scored_spr_batch(jobs,4,o,m,err)!=short_one);
    if(short_one){CHECK(!m.submitted&&control.allocation_count()==before&&err.code==errc::resource_limit);for(auto& r:out)CHECK(!r.work_memory.current()&&!r.output_memory.current());}
    else CHECK(m.scored==4&&m.aggregate_reserved_bytes==reservation);CHECK(control.current()==0);}
  {output_record out[4]{};scored_spr_job jobs[4]{};for(size_t i=0;i<4;++i){jobs[i]=job(out[i],single,i);jobs[i].options.max_attempts=7;}
    scored_spr_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{256}<<20};scored_spr_batch_metrics m{};
    CHECK(scored_spr_batch(jobs,4,o,m,err)&&m.succeeded==4&&m.exhausted==4&&!m.scored);scored_spr_selection s{};CHECK(select_scored_spr(jobs,4,0,s,err)&&!s.improved);}
}
struct stop_context{ogi::stop_source* source{};bool go{};};
void* stop_thread(void* argument){auto& c=*static_cast<stop_context*>(argument);while(!ogi::atomic_load(&c.go,ogi::memory_order::acquire))sched_yield();
  timespec delay{0,100000};nanosleep(&delay,nullptr);c.source->request_stop();return nullptr;}
void cancellation_lifetime(){memory_budget control{uint64_t{16}<<20};output_record retained[4]{};error err{};
  {memory_budget sm{uint64_t{32}<<20};load_options so{.memory=&sm};graph source{};CHECK(scored_fixture(source,so,err));frozen saved{source};
    for(unsigned repeat=0;repeat<8;++repeat){ogi::stop_source stop{};stop_context context{&stop};pthread_t thread{};output_record out[16]{};scored_spr_job jobs[16]{};setup(out,jobs,16,source);
      scored_spr_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{1}<<30,.cancellation=stop.get_token()};scored_spr_batch_metrics m{};
      CHECK(pthread_create(&thread,nullptr,stop_thread,&context)==0);ogi::atomic_store(&context.go,true,ogi::memory_order::release);
      const bool result=scored_spr_batch(jobs,16,o,m,err);CHECK(pthread_join(thread,nullptr)==0);CHECK(m.succeeded+m.failed+m.cancelled==16&&!m.failed);if(m.cancelled)CHECK(!result);
      for(size_t i=0;i<16;++i){CHECK(jobs[i].status!=scored_spr_status::pending&&jobs[i].status!=scored_spr_status::running);if(jobs[i].status==scored_spr_status::scored)CHECK(exact_output(source,jobs[i],err));}
      CHECK(control.current()==0&&saved.unchanged(source));}
    ogi::stop_source stop{};CHECK(stop.request_stop());output_record out[4]{};scored_spr_job jobs[4]{};setup(out,jobs,4,source);
    scored_spr_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{256}<<20,.cancellation=stop.get_token()};scored_spr_batch_metrics m{};
    CHECK(!scored_spr_batch(jobs,4,o,m,err)&&m.cancelled==4&&!m.succeeded);scored_spr_job fresh[4]{};setup(retained,fresh,4,source);o.cancellation={};
    CHECK(scored_spr_batch(fresh,4,o,m,err)&&m.scored==4&&saved.unchanged(source));}
  for(auto& r:retained){load_options s{.memory=&r.work_memory},o{.memory=&r.output_memory};CHECK(validate_semantics(r.snapshot,s,err)&&validate_semantics(r.output,o,err));
    uint64_t score{},ua{};CHECK(exact(r.snapshot,r.output,score,ua,err)&&score==1);}CHECK(control.current()==0);
}
}
int main(){for(auto pool:pools)for(auto mode:modes)for(uint32_t workers=1;workers<=4;workers*=2)identity(pool,mode,workers);
  admission_and_failure();exact_cap_and_exhaustion();cancellation_lifetime();if(!failures)printf("Scored SPR planned batches admission/cancellation/lifetime passed\n");return failures?1:0;}
