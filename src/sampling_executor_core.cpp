#include "sampling_executor_core.hpp"
#include "radius_spr_optimizer_internal.hpp"
#include <ogi_phylo/sampling_spr.hpp>

namespace ogi_phylo {
namespace {
using sampling_executor_detail::add;
using sampling_executor_detail::job_traits;
using sampling_executor_detail::pool_type;
using sampling_executor_detail::runtime_plan;
using sampling_executor_detail::scope_type;
bool control_root_charge(const ogi::resource_requirements& required,
                         uint64_t& payload,uint64_t& charge,error& err) noexcept {
  const auto plan=ogi::plan_aligned_region(required.backing_bytes,required.alignment);
  if(!plan)return fail(err,errc::overflow,0,"sampling control-root charge overflow");
  payload=plan->allocation_bytes;
  return checked_add(payload,16,charge)||
    fail(err,errc::overflow,0,"sampling control-root charge overflow");
}
void release_control_root(void* context,void* allocation) noexcept {
  static_cast<memory_budget*>(context)->deallocate(allocation);
}
bool acquire_control_root(ogi::owned_aligned_region& owner,memory_budget& memory,
    const ogi::resource_requirements& required,uint64_t payload,error& err) noexcept {
  void* allocation=memory.allocate(size_t(payload),err,true);
  if(!allocation)return false;
  if(owner.adopt_fresh(allocation,{required.backing_bytes,required.alignment,size_t(payload)},
       {&memory,release_control_root}))return true;
  // Adoption does not consume a rejected fresh allocation. Keep the budget
  // itself as the only release context retained by a successful owner.
  memory.deallocate(allocation);
  return fail(err,errc::resource_limit,0,"sampling runtime root binding failed");
}
bool make_plan(size_t capacity, const sampling_batch_options& options,
                runtime_plan& plan, sampling_batch_metrics& metrics, error& err) noexcept {
  metrics = {}; metrics.workers_requested = options.workers;
  if (!capacity || !options.memory || !options.workers || options.workers > 64 ||
      !options.aggregate_owned_bytes || !options.worker_stack_bytes ||
      options.worker_stack_bytes > __SIZE_MAX__ || !options.maximum_frame_bytes ||
      options.maximum_frame_bytes > __SIZE_MAX__)
    return fail(err, errc::invalid_graph, 0, "invalid sampling executor plan");
  uint64_t total_slots{}, record_span{};
  if (!checked_add(capacity, options.workers, total_slots) || total_slots > __SIZE_MAX__ ||
      !checked_mul(capacity, sizeof(sampling_job), record_span) || record_span > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "sampling queue or work-record span overflow");
  const auto queue = ogi::queue<std::coroutine_handle<>, 14>::requirements(size_t(total_slots));
  if (!queue || queue->backing_bytes > pool_type::legacy_queue_capacity)
    return fail(err, errc::resource_limit, 0, "sampling queue plan exceeds executor bounds");
  plan.pool_options.queue_capacity = pool_type::minimum_queue_capacity(size_t(total_slots));
  plan.pool_options.threads.stack_bytes = size_t(options.worker_stack_bytes);
  plan.frame_class = {size_t(options.maximum_frame_bytes), capacity, 64};
  plan.frame_options.classes = &plan.frame_class;
  plan.frame_options.class_count = 1;
  plan.frame_options.reservation_capacity = 1;
  plan.frame_options.oversize_policy = ogi::frame_oversize_policy::reject;
  const auto pool = pool_type::requirements(options.workers, plan.pool_options);
  const auto frames = ogi::frame_domain::requirements(plan.frame_options);
  const auto scope = scope_type::requirements(capacity);
  if (!pool || !frames || !scope)
    return fail(err, errc::resource_limit, 0, "unsupported or excessive sampling runtime plan");
  plan.pool = *pool; plan.frames = *frames; plan.scope = *scope;
  uint64_t pool_charge{}, frame_charge{}, scope_charge{};
  if (!control_root_charge(plan.pool, plan.pool_payload, pool_charge, err) ||
      !control_root_charge(plan.frames, plan.frame_payload, frame_charge, err) ||
      !control_root_charge(plan.scope, plan.scope_payload, scope_charge, err) ||
      !checked_add(pool_charge, frame_charge, metrics.control_bytes) ||
      !checked_add(metrics.control_bytes, scope_charge, metrics.control_bytes))
    return fail(err, errc::overflow, 0, "sampling aggregate control plan overflow");
  metrics.queue_capacity = metrics.queue_bytes = plan.pool_options.queue_capacity;
  metrics.stack_bytes = pool->stack_bytes; metrics.frame_bytes = frames->backing_bytes;
  metrics.scope_bytes = scope->backing_bytes;
  metrics.planned_bytes = add(pool->backing_bytes, add(frames->backing_bytes, scope->backing_bytes));
  metrics.reserved_bytes = add(plan.pool_payload, add(plan.frame_payload, plan.scope_payload));
  metrics.metadata_bytes = add(pool->metadata_bytes, add(frames->metadata_bytes, scope->metadata_bytes));
  metrics.virtual_bytes = pool->virtual_bytes;
  return true;
}
ogi::task<void,job_traits> run_optimizer_source_job(radius_spr_optimizer_detail::source_job* job,ogi::stop_token token) {
  if(co_await ogi::cancel_point{}){
    job->cancelled=true;job->problem={errc::unsupported,job->begin,"productive SPR source job cancelled before execution"};co_return;
  }
  job->okay=radius_spr_optimizer_detail::run_source_job(*job,token);
}

} // namespace

bool sampling_executor_impl::prepare(error& err) noexcept {
  if (!make_plan(capacity, options, plan, geometry, err) ||
      !acquire_control_root(pool_root,controller, plan.pool, plan.pool_payload, err) ||
      !acquire_control_root(frame_root,controller, plan.frames, plan.frame_payload, err) ||
      !acquire_control_root(scope_root,controller, plan.scope, plan.scope_payload, err)) return false;
  const auto pool_region = ogi::borrowed_region<pool_type::storage_tag>::try_make(
      pool_root.data(), plan.pool.backing_bytes, plan.pool.alignment);
  const auto frame_region = ogi::borrowed_region<ogi::frame_domain_storage_tag>::try_make(
      frame_root.data(), plan.frames.backing_bytes, plan.frames.alignment);
  if (!pool_region || !frame_region)
    return fail(err, errc::resource_limit, 0, "sampling runtime root binding failed");
  const auto prepared_domain = ogi::frame_domain::try_prepare(*frame_region, plan.frame_options);
  if (!prepared_domain) return fail(err, errc::resource_limit, 0, "sampling frame-domain preparation failed");
  domain = *prepared_domain;
  auto prepared_pool = pool_type::try_prepare(*pool_region, options.workers, plan.pool_options);
  if (!prepared_pool) return fail(err, errc::resource_limit, prepared_pool.error().index,
                                  "sampling worker-pool preparation failed");
  pool = ::new (static_cast<void*>(pool_storage)) pool_type{ogi::move(*prepared_pool)};
  geometry.workers_used = options.workers; ready = true; return true;
}

sampling_executor::~sampling_executor() {
  if (impl_) { impl_->~sampling_executor_impl(); memory_->deallocate(impl_); }
}
bool sampling_executor::requirements(size_t capacity, const sampling_batch_options& options,
                                      sampling_executor_plan& result, error& err) noexcept {
  result = {}; runtime_plan plan{};
  if (!make_plan(capacity, options, plan, result.runtime, err)) return false;
  result.owner_bytes = sizeof(sampling_executor_impl) + 16;
  return checked_add(result.owner_bytes, result.runtime.control_bytes, result.owned_bytes) ||
    fail(err, errc::overflow, 0, "sampling executor owner charge overflow");
}
bool sampling_executor::initialize(size_t capacity, const sampling_batch_options& options,
                                    error& err) noexcept {
  err = {}; const auto started = clock_ns(); sampling_executor_plan plan{}; uint64_t admission{};
  if (impl_) return fail(err, errc::invalid_graph, 0, "sampling executor initialized twice");
  if (!requirements(capacity, options, plan, err)) return false;
  if (!checked_add(options.memory->current(), plan.owned_bytes, admission))
    return fail(err, errc::overflow, 0, "sampling executor admission overflow");
  if (admission > options.aggregate_owned_bytes)
    return fail(err, errc::resource_limit, 0, "sampling executor roots exceed aggregate cap");
  memory_ = options.memory;
  auto* allocation = memory_->allocate(sizeof(sampling_executor_impl), err);
  if (!allocation) return false;
  impl_ = ::new (allocation) sampling_executor_impl{*memory_, capacity, options};
  const bool success = impl_->prepare(err);
  impl_->geometry.prepare_ns = clock_ns() - started;
  return success;
}
sampling_batch_metrics sampling_executor::metrics() const noexcept { return impl_ ? impl_->geometry : sampling_batch_metrics{}; }
void sampling_executor::stop() noexcept {
  if (impl_) { impl_->ready = false; if (impl_->pool) impl_->pool->stop(); }
}
bool sampling_executor::run_optimizer_sources(radius_spr_optimizer_detail::source_job* jobs,size_t count,
    sampling_spr_batch_metrics& report,error& err) noexcept {
  if(!impl_||!impl_->ready||!jobs||!count||count>impl_->capacity||count>64)
    return fail(err,errc::invalid_graph,0,"productive SPR executor needs prepared source lanes");
  auto& s=*impl_;report={};report.workers_requested=s.options.workers;
  report.workers_used=count<s.options.workers?uint32_t(count):s.options.workers;
  for(size_t i=0;i<count;++i){const auto& job=jobs[i];
    if(!job.working||!job.index||!job.query||!job.sources||!job.candidates||job.begin>=job.end)
      return fail(err,errc::invalid_graph,i,"productive SPR source lane is incomplete");
    for(size_t j=0;j<i;++j)if(jobs[j].query==job.query||
        (jobs[j].candidates==job.candidates&&jobs[j].begin<job.end&&job.begin<jobs[j].end))
      return fail(err,errc::invalid_graph,i,"productive SPR source lanes overlap mutable state");
  }
  const auto started=clock_ns();
  if(s.options.cancellation.stop_requested())return fail(err,errc::unsupported,0,"productive SPR cancelled before source dispatch");
  auto reservation=s.domain.try_reserve(count,size_t(s.options.maximum_frame_bytes));
  const auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
    s.scope_root.data(),s.plan.scope.backing_bytes,s.plan.scope.alignment);
  if(!reservation||!region)return fail(err,errc::resource_limit,0,"productive SPR source scope reservation failed");
  auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*s.pool},ogi::move(*reservation),count);
  if(!scope)return fail(err,errc::resource_limit,0,"productive SPR source scope preparation failed");
  report.started=true;error admission{};
  for(size_t i=0;i<count;++i){
    if(!scope->try_spawn([job=jobs+i,token=s.options.cancellation](){return run_optimizer_source_job(job,token);})){
      admission={errc::resource_limit,i,"productive SPR source admission failed"};break;
    }
    ++report.submitted;
  }
  scope->join();while(s.pool->drain_destroy(s.capacity)){}
  report.total_ns=clock_ns()-started;size_t earliest=count;
  for(size_t i=0;i<report.submitted;++i){const auto& job=jobs[i];
    if(job.okay)++report.succeeded;
    else if(job.cancelled){++report.cancelled;if(earliest==count)earliest=i;}
    else{++report.failed;if(earliest==count)earliest=i;}
  }
  if(admission.code!=errc::none){err=admission;return false;}
  if(earliest!=count){err=jobs[earliest].problem;return false;}
  return true;
}
bool sampling_executor::run_radius_spr_optimizer(radius_spr_optimizer_job& job,error& err) noexcept {
  if(!impl_||!impl_->ready)return fail(err,errc::invalid_graph,0,"productive SPR executor is unprepared");
  return radius_spr_optimizer_detail::run(*this,*impl_->options.memory,impl_->options.aggregate_owned_bytes,
    impl_->capacity,impl_->options.cancellation,job,err);
}
} // namespace ogi_phylo
