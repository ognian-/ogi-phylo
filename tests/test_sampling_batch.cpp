#include "sampling_fixture.hpp"
#include <ogi/atomic.hpp>
#include <pthread.h>
#include <sched.h>

using namespace sampling_test;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("sampling batch assertion failed at %d\n",line);++failures;}}
#define CHECK(expression) check(bool(expression),__LINE__)
struct output_record { memory_budget memory{uint64_t{16}<<20};graph value{};sampling_job job{}; };
void setup(output_record* records,sampling_job* jobs,size_t count,storage_backend pool=storage_backend::chain,
           genome_mode mode=genome_mode::shared){
  for(size_t i=0;i<count;++i)jobs[i]={.id=uint64_t(count-1-i),.output=&records[i].value,
    .options={.memory=&records[i].memory,.storage=pool,.genomes=mode,.force_hash_collisions=true}};
}
void parallel_identity(storage_backend pool,genome_mode mode,uint32_t workers){
  memory_budget source_memory{uint64_t{32}<<20},control{uint64_t{16}<<20};
  {
    load_options so{.memory=&source_memory};graph source{};error err{};CHECK(fixture(source,so,err,true));
    tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));frozen_tables frozen{source};
    output_record outputs[4]{};sampling_job jobs[4]{};setup(outputs,jobs,4,pool,mode);
    auto* stable_job=&jobs[0];auto* stable_output=&outputs[0].value;auto* stable_budget=&outputs[0].memory;
    sampling_batch_options options{.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{128}<<20};
    sampling_batch_metrics metrics{};CHECK(sample_batch(sampler,1979,jobs,4,options,metrics,err));
    CHECK(metrics.submitted==4&&metrics.succeeded==4&&metrics.failed==0&&metrics.cancelled==0);
    CHECK(metrics.workers_used==workers&&metrics.workers_requested==workers);CHECK(metrics.queue_capacity==metrics.queue_bytes);
    CHECK(metrics.queue_bytes>0&&metrics.frame_bytes>0&&metrics.stack_bytes>=uint64_t(workers)*options.worker_stack_bytes);
    CHECK(metrics.aggregate_reserved_bytes<=options.aggregate_owned_bytes);
    uint64_t live=source_memory.current()+control.current(),peaks=source_memory.peak()+control.peak();
    for(size_t i=0;i<4;++i){
      CHECK(jobs[i].id==3-i&&jobs[i].status==sampling_job_status::succeeded);
      CHECK(oracle_matches(source,outputs[i].value,1979,jobs[i].id,jobs[i].sampling));
      CHECK(literal_states(outputs[i].value,true)&&exact_payloads(source,outputs[i].value));
      CHECK(jobs[i].validation.nodes==outputs[i].value.nodes.size()&&jobs[i].validation.leaves==3);
      live+=outputs[i].memory.current();peaks+=outputs[i].memory.peak();
    }
    // Control roots are drained by return; live values must describe that scope.
    CHECK(metrics.owned_live_bytes==live);CHECK(metrics.owned_peak_upper_bound_bytes==peaks);
    CHECK(metrics.owned_live_bytes<=metrics.owned_peak_upper_bound_bytes);
    CHECK(control.current()==0&&control.scratch_current()==0&&frozen.unchanged(source));
    CHECK(stable_job==&jobs[0]&&stable_output==&outputs[0].value&&stable_budget==&outputs[0].memory);
  }
  CHECK(source_memory.current()==0&&control.current()==0);
}
void admission_and_partial(){
  memory_budget source_memory{uint64_t{32}<<20};load_options so{.memory=&source_memory};graph source{};error err{};
  CHECK(fixture(source,so,err));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));frozen_tables frozen{source};
  for(unsigned variant=0;variant<11;++variant){
    memory_budget control{variant==9?128:uint64_t{16}<<20},huge{__UINT64_MAX__};
    output_record records[4]{};sampling_job jobs[4]{};setup(records,jobs,4);
    sampling_batch_options options{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20};
    if(variant==0)options.workers=0;
    if(variant==1)options.memory=nullptr;
    if(variant==2)jobs[0].output=nullptr;
    if(variant==3)jobs[1].options.memory=jobs[0].options.memory;
    if(variant==4)jobs[1].options.memory=&source_memory;
    if(variant==5)options.aggregate_owned_bytes=1;
    if(variant==6)options.maximum_frame_bytes=1;
    if(variant==7)options.worker_stack_bytes=1;
    if(variant==8)jobs[0].options.memory=&huge;
    if(variant==10)options.maximum_frame_bytes=__UINT64_MAX__;
    sampling_batch_metrics metrics{};CHECK(!sample_batch(sampler,1979,jobs,4,options,metrics,err));
    CHECK(metrics.succeeded==0);CHECK(control.current()==0&&control.scratch_current()==0);CHECK(frozen.unchanged(source));
    for(auto& job:jobs)CHECK(job.status!=sampling_job_status::running&&job.status!=sampling_job_status::succeeded);
    if(variant==6)CHECK(metrics.cancelled>0);
  }
  // A real private-budget exhaustion does not cancel independent siblings.
  for(uint32_t workers=1;workers<=4;workers*=2){
    memory_budget control{uint64_t{16}<<20},tiny{128};output_record records[4]{};sampling_job jobs[4]{};setup(records,jobs,4);
    jobs[1].options.memory=&tiny;
    sampling_batch_options options{.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{128}<<20};
    sampling_batch_metrics metrics{};CHECK(!sample_batch(sampler,1979,jobs,4,options,metrics,err));
    CHECK(metrics.succeeded==3&&metrics.failed==1&&metrics.cancelled==0);
    CHECK(jobs[1].status==sampling_job_status::failed&&jobs[1].problem.code==errc::resource_limit);
    for(size_t i=0;i<4;++i)if(i!=1)CHECK(jobs[i].status==sampling_job_status::succeeded&&sampler.verify(records[i].value,jobs[i].options,err));
    CHECK(control.current()==0&&frozen.unchanged(source));
    // Fresh outputs/budgets retry successfully with the same immutable source.
    output_record retry[4]{};sampling_job fresh[4]{};setup(retry,fresh,4);
    CHECK(sample_batch(sampler,1979,fresh,4,options,metrics,err));CHECK(metrics.succeeded==4);
  }
  // Distinct normal kernel errors expose the deterministic logical-ID choice,
  // independently of submission/completion order or original array slot.
  for(bool reverse:booleans){
    memory_budget control{uint64_t{16}<<20},tiny{1};output_record records[4]{};sampling_job jobs[4]{};setup(records,jobs,4);
    jobs[0].id=reverse?3:9;jobs[0].options.memory=&tiny;
    jobs[1].id=reverse?9:3;jobs[1].options.workers=0;
    sampling_batch_options options{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20};sampling_batch_metrics metrics{};
    CHECK(!sample_batch(sampler,1979,jobs,4,options,metrics,err));CHECK(metrics.failed==2&&metrics.succeeded==2&&metrics.cancelled==0);
    CHECK(err.code==(reverse?errc::resource_limit:errc::invalid_graph));
  }
}
void exact_aggregate_cap(){
  memory_budget source_memory{uint64_t{32}<<20},control{uint64_t{16}<<20};load_options so{.memory=&source_memory};
  graph source{};error err{};CHECK(fixture(source,so,err));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));
  frozen_tables frozen{source};uint64_t reservation{};
  {output_record records[4]{};sampling_job jobs[4]{};setup(records,jobs,4);
    sampling_batch_options options{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20};sampling_batch_metrics metrics{};
    CHECK(sample_batch(sampler,1979,jobs,4,options,metrics,err));reservation=metrics.aggregate_reserved_bytes;}
  CHECK(reservation>1&&control.current()==0);
  for(bool short_by_one:booleans){output_record records[4]{};sampling_job jobs[4]{};setup(records,jobs,4);
    sampling_batch_options options{.memory=&control,.workers=4,.aggregate_owned_bytes=reservation-uint64_t(short_by_one)};
    const auto allocations=control.allocation_count();sampling_batch_metrics metrics{};
    const bool sampled=sample_batch(sampler,1979,jobs,4,options,metrics,err);CHECK(sampled!=short_by_one);
    if(short_by_one){CHECK(err.code==errc::resource_limit&&metrics.submitted==0&&metrics.succeeded==0);
      CHECK(control.allocation_count()==allocations);for(auto& record:records)CHECK(record.memory.current()==0&&!record.value.finalized);}
    else CHECK(metrics.succeeded==4&&metrics.aggregate_reserved_bytes==reservation);
    CHECK(control.current()==0&&control.scratch_current()==0&&frozen.unchanged(source));
  }
}
struct stop_context { ogi::stop_source* source{};bool go{}; };
void* stop_thread(void* argument){auto& context=*static_cast<stop_context*>(argument);
  while(!ogi::atomic_load(&context.go,ogi::memory_order::acquire))sched_yield();
  timespec delay{0,100000};nanosleep(&delay,nullptr);context.source->request_stop();return nullptr;
}
void cancellation_and_lifetime(){
  memory_budget control{uint64_t{16}<<20};output_record retained[4]{};
  {
    memory_budget source_memory{uint64_t{32}<<20};load_options so{.memory=&source_memory};graph source{};error err{};
    CHECK(fixture(source,so,err));tree_sampler sampler{};CHECK(sampler.initialize(source,so,err));
    for(unsigned repetition=0;repetition<8;++repetition){
      ogi::stop_source stop{};stop_context context{&stop};pthread_t thread{};
      output_record records[32]{};sampling_job jobs[32]{};setup(records,jobs,32);
      sampling_batch_options options{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{768}<<20,.cancellation=stop.get_token()};
      sampling_batch_metrics metrics{};
      CHECK(pthread_create(&thread,nullptr,stop_thread,&context)==0);ogi::atomic_store(&context.go,true,ogi::memory_order::release);
      const bool success=sample_batch(sampler,1979,jobs,32,options,metrics,err);CHECK(pthread_join(thread,nullptr)==0);
      CHECK(metrics.succeeded+metrics.failed+metrics.cancelled==32);CHECK(metrics.failed==0);
      if(metrics.cancelled)CHECK(!success);
      for(size_t i=0;i<32;++i){CHECK(jobs[i].status!=sampling_job_status::running&&jobs[i].status!=sampling_job_status::pending);
        if(jobs[i].status==sampling_job_status::succeeded)CHECK(sampler.verify(records[i].value,jobs[i].options,err));}
      CHECK(control.current()==0); // stop_source destruction also asserts callback deregistration.
    }
    ogi::stop_source stop{};CHECK(stop.request_stop());output_record cancelled[4]{};sampling_job jobs[4]{};setup(cancelled,jobs,4);
    sampling_batch_options options{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20,.cancellation=stop.get_token()};
    sampling_batch_metrics metrics{};CHECK(!sample_batch(sampler,1979,jobs,4,options,metrics,err));CHECK(metrics.cancelled==4&&metrics.succeeded==0);
    sampling_job final_jobs[4]{};setup(retained,final_jobs,4);options.cancellation={};
    CHECK(sample_batch(sampler,1979,final_jobs,4,options,metrics,err));
  }
  // Both the pool and immutable source/sampler are gone; outputs remain valid.
  for(auto& record:retained){load_options options{.memory=&record.memory};error err{};
    CHECK(literal_states(record.value,false)&&validate_semantics(record.value,options,err));}
  CHECK(control.current()==0);
}
}
int main(){
  for(auto pool:pools)for(auto mode:modes)for(uint32_t workers=1;workers<=4;workers*=2)parallel_identity(pool,mode,workers);
  // Repeated actual multiworker cases are also run under TSan by the campaign.
  for(unsigned repeat=0;repeat<8;++repeat)parallel_identity(storage_backend::chain,genome_mode::shared,repeat%2?2:4);
  admission_and_partial();exact_aggregate_cap();cancellation_and_lifetime();
  if(!failures)printf("sampling planned-batch identity/admission/cancellation tests passed\n");return failures?1:0;
}
