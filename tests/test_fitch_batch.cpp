#include "fitch_fixture.hpp"
#include <ogi/atomic.hpp>
#include <pthread.h>
#include <sched.h>
using namespace fitch_test;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("Fitch batch assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
void observed_peak(const fitch_batch_metrics& metrics,size_t count,uint32_t workers,bool entered){
  const auto bound=uint64_t(count)<workers?uint64_t(count):uint64_t(workers);
  CHECK(metrics.peak_active_job_lifetimes<=bound);
  if(entered)CHECK(metrics.peak_active_job_lifetimes>=1);
}
struct output_record {memory_budget memory{uint64_t{16}<<20};graph value{};};
void setup(output_record* records,fitch_job* jobs,size_t count,const tree_fitch& a,const tree_fitch& b,
           storage_backend pool=storage_backend::chain,genome_mode mode=genome_mode::shared){
  for(size_t i=0;i<count;++i)jobs[i]={.id=uint64_t(count-i-1),.owner=i%2?&b:&a,.output=&records[i].value,
    .options={.memory=&records[i].memory,.storage=pool,.genomes=mode,.force_hash_collisions=true}};
}
void identity(storage_backend pool,genome_mode mode,uint32_t workers){
  memory_budget source_memory{uint64_t{32}<<20},control{uint64_t{16}<<20};
  {load_options so{.memory=&source_memory};graph sources[2]{};error err{};tree_fitch owners[2]{};
    CHECK(fixture(sources[0],so,err));CHECK(fixture(sources[1],so,err,true));
    CHECK(owners[0].initialize(sources[0],so,err)&&owners[1].initialize(sources[1],so,err));frozen first{sources[0]},second{sources[1]};
    output_record outputs[4]{};fitch_job jobs[4]{};setup(outputs,jobs,4,owners[0],owners[1],pool,mode);
    auto* stable_job=&jobs[0];auto* stable_output=&outputs[0].value;auto* stable_budget=&outputs[0].memory;
    fitch_batch_options options{.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{128}<<20};fitch_batch_metrics m{};
    CHECK(fitch_batch(jobs,4,options,m,err));CHECK(m.submitted==4&&m.succeeded==4&&!m.failed&&!m.cancelled&&m.workers_used==workers);
    observed_peak(m,4,workers,true);
    uint64_t live=source_memory.current()+control.current(),peaks=source_memory.peak()+control.peak();
    for(size_t i=0;i<4;++i){CHECK(jobs[i].id==3-i&&jobs[i].status==fitch_job_status::succeeded);uint64_t score{},ua{};
      CHECK(exact(sources[i%2],outputs[i].value,score,ua,err));CHECK(jobs[i].reassignment.score==6&&jobs[i].validation.score==6);
      live+=outputs[i].memory.current();peaks+=outputs[i].memory.peak();}
    CHECK(m.owned_live_bytes==live&&m.owned_peak_upper_bound_bytes==peaks&&m.owned_live_bytes<=m.owned_peak_upper_bound_bytes);
    CHECK(m.queue_bytes>0&&m.queue_capacity==m.queue_bytes&&m.frame_bytes>0&&m.stack_bytes>=uint64_t(workers)*options.worker_stack_bytes);
    CHECK(control.current()==0&&control.scratch_current()==0&&first.unchanged(sources[0])&&second.unchanged(sources[1]));
    CHECK(stable_job==&jobs[0]&&stable_output==&outputs[0].value&&stable_budget==&outputs[0].memory);
  }CHECK(source_memory.current()==0&&control.current()==0);
}
void admission_and_failure(){memory_budget source_memory{uint64_t{32}<<20};load_options so{.memory=&source_memory};graph source{};error err{};
  CHECK(fixture(source,so,err));tree_fitch owner{};CHECK(owner.initialize(source,so,err));frozen snapshot{source};
  for(unsigned variant=0;variant<15;++variant){memory_budget control{variant==9?128:uint64_t{16}<<20},huge{__UINT64_MAX__};
    output_record outputs[4]{};fitch_job jobs[4]{};setup(outputs,jobs,4,owner,owner);
    fitch_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20};
    if(variant==0)o.workers=0;if(variant==1)o.memory=nullptr;if(variant==2)jobs[0].output=nullptr;
    if(variant==3)jobs[1].options.memory=jobs[0].options.memory;if(variant==4)jobs[1].options.memory=&source_memory;
    if(variant==5)o.aggregate_owned_bytes=1;if(variant==6)o.maximum_frame_bytes=1;if(variant==7)o.worker_stack_bytes=1;
    if(variant==8)jobs[0].options.memory=&huge;if(variant==10)o.maximum_frame_bytes=__UINT64_MAX__;
    if(variant==11)jobs[0].owner=nullptr;if(variant==12)jobs[0].output=jobs[1].output;
    if(variant==13)jobs[0].output=&source;if(variant==14)jobs[0].options.memory=&control;
    fitch_batch_metrics m{};m.peak_active_job_lifetimes=__UINT64_MAX__;
    CHECK(!fitch_batch(jobs,4,o,m,err));CHECK(!m.succeeded&&control.current()==0&&control.scratch_current()==0);
    CHECK(m.peak_active_job_lifetimes==0);
    CHECK(snapshot.unchanged(source));for(auto& job:jobs)CHECK(job.status!=fitch_job_status::running&&job.status!=fitch_job_status::succeeded);}
  for(uint32_t workers=1;workers<=4;workers*=2){memory_budget control{uint64_t{16}<<20},tiny{128};output_record outputs[4]{};fitch_job jobs[4]{};setup(outputs,jobs,4,owner,owner);
    jobs[1].options.memory=&tiny;fitch_batch_options o{.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{128}<<20};fitch_batch_metrics m{};
    CHECK(!fitch_batch(jobs,4,o,m,err));CHECK(m.succeeded==3&&m.failed==1&&!m.cancelled&&jobs[1].problem.code==errc::resource_limit);
    observed_peak(m,4,workers,true);
    for(size_t i=0;i<4;++i)if(i!=1)CHECK(jobs[i].status==fitch_job_status::succeeded&&owner.verify(outputs[i].value,jobs[i].options,{},err));
    output_record fresh[4]{};fitch_job retry[4]{};setup(fresh,retry,4,owner,owner);m.peak_active_job_lifetimes=__UINT64_MAX__;
    CHECK(fitch_batch(retry,4,o,m,err));CHECK(m.succeeded==4&&control.current()==0);observed_peak(m,4,workers,true);}
  for(bool reverse:booleans){memory_budget control{uint64_t{16}<<20},tiny{1};output_record outputs[4]{};fitch_job jobs[4]{};setup(outputs,jobs,4,owner,owner);
    jobs[0].id=reverse?3:9;jobs[0].options.memory=&tiny;jobs[1].id=reverse?9:3;jobs[1].algorithm.tile_sites=0;
    fitch_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20};fitch_batch_metrics m{};
    CHECK(!fitch_batch(jobs,4,o,m,err));CHECK(m.failed==2&&m.succeeded==2&&!m.cancelled);
    observed_peak(m,4,4,true);
    CHECK(err.code==jobs[reverse?0:1].problem.code&&err.message==jobs[reverse?0:1].problem.message);}
  CHECK(snapshot.unchanged(source));
}
void exact_cap(){memory_budget source_memory{uint64_t{32}<<20},control{uint64_t{16}<<20};load_options so{.memory=&source_memory};graph source{};error err{};
  CHECK(fixture(source,so,err));tree_fitch owner{};CHECK(owner.initialize(source,so,err));frozen snapshot{source};uint64_t reservation{};
  {output_record out[4]{};fitch_job jobs[4]{};setup(out,jobs,4,owner,owner);fitch_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20};
    fitch_batch_metrics m{};CHECK(fitch_batch(jobs,4,o,m,err));reservation=m.aggregate_reserved_bytes;}
  for(bool short_one:booleans){output_record out[4]{};fitch_job jobs[4]{};setup(out,jobs,4,owner,owner);
    fitch_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=reservation-uint64_t(short_one)};fitch_batch_metrics m{};
    const auto before=control.allocation_count();CHECK(fitch_batch(jobs,4,o,m,err)!=short_one);
    if(short_one){CHECK(err.code==errc::resource_limit&&!m.submitted&&control.allocation_count()==before);for(auto& r:out)CHECK(r.memory.current()==0&&!r.value.finalized);}
    else CHECK(m.succeeded==4&&m.aggregate_reserved_bytes==reservation);CHECK(control.current()==0&&snapshot.unchanged(source));}
}
void one_job_lifetime(){memory_budget source_memory{uint64_t{32}<<20},control{uint64_t{16}<<20};load_options so{.memory=&source_memory};graph source{};error err{};
  CHECK(fixture(source,so,err));tree_fitch owner{};CHECK(owner.initialize(source,so,err));
  output_record output[1]{};fitch_job job[1]{};setup(output,job,1,owner,owner);
  fitch_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20};fitch_batch_metrics m{};
  CHECK(fitch_batch(job,1,o,m,err)&&m.succeeded==1);observed_peak(m,1,4,true);CHECK(control.current()==0);
}
struct stop_context{ogi::stop_source* source{};bool go{};};
void* stop_thread(void* argument){auto& c=*static_cast<stop_context*>(argument);while(!ogi::atomic_load(&c.go,ogi::memory_order::acquire))sched_yield();
  timespec delay{0,100000};nanosleep(&delay,nullptr);c.source->request_stop();return nullptr;}
void cancellation_lifetime(){memory_budget control{uint64_t{16}<<20};output_record retained[4]{};
  {memory_budget sm{uint64_t{32}<<20};load_options so{.memory=&sm};graph source{};error err{};CHECK(fixture(source,so,err));tree_fitch owner{};CHECK(owner.initialize(source,so,err));frozen snapshot{source};
    for(unsigned repeat=0;repeat<8;++repeat){ogi::stop_source stop{};stop_context context{&stop};pthread_t thread{};output_record out[32]{};fitch_job jobs[32]{};setup(out,jobs,32,owner,owner);
      fitch_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{768}<<20,.cancellation=stop.get_token()};fitch_batch_metrics m{};
      CHECK(pthread_create(&thread,nullptr,stop_thread,&context)==0);ogi::atomic_store(&context.go,true,ogi::memory_order::release);
      const bool result=fitch_batch(jobs,32,o,m,err);CHECK(pthread_join(thread,nullptr)==0);CHECK(m.succeeded+m.failed+m.cancelled==32&&!m.failed);if(m.cancelled)CHECK(!result);
      observed_peak(m,32,4,m.succeeded!=0);
      for(size_t i=0;i<32;++i){CHECK(jobs[i].status!=fitch_job_status::pending&&jobs[i].status!=fitch_job_status::running);
        if(jobs[i].status==fitch_job_status::succeeded)CHECK(owner.verify(out[i].value,jobs[i].options,{},err));}CHECK(control.current()==0&&snapshot.unchanged(source));}
    ogi::stop_source stop{};CHECK(stop.request_stop());output_record out[4]{};fitch_job jobs[4]{};setup(out,jobs,4,owner,owner);
    fitch_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20,.cancellation=stop.get_token()};fitch_batch_metrics m{};
    m.peak_active_job_lifetimes=__UINT64_MAX__;
    CHECK(!fitch_batch(jobs,4,o,m,err)&&m.cancelled==4&&!m.succeeded&&m.peak_active_job_lifetimes==0);
    fitch_job fresh[4]{};setup(retained,fresh,4,owner,owner);o.cancellation={};
    CHECK(fitch_batch(fresh,4,o,m,err)&&m.succeeded==4&&snapshot.unchanged(source));observed_peak(m,4,4,true);}
  for(auto& r:retained){load_options o{.memory=&r.memory};error err{};CHECK(validate_semantics(r.value,o,err));CHECK(base(r.value,1,1)==0&&base(r.value,1,3)==1);}
  CHECK(control.current()==0);
}
}
int main(){for(auto pool:pools)for(auto mode:modes)for(uint32_t workers=1;workers<=4;workers*=2)identity(pool,mode,workers);
  for(unsigned repeat=0;repeat<8;++repeat)identity(storage_backend::chain,genome_mode::shared,repeat%2?2:4);
  admission_and_failure();exact_cap();one_job_lifetime();cancellation_lifetime();if(!failures)printf("Fitch planned batches admission/cancellation/lifetime passed\n");return failures?1:0;}
