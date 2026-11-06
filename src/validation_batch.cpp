#include <ogi_phylo/validation_batch.hpp>
#include <ogi/owned_aligned_region.hpp>

#include <ogi/atomic.hpp>
#include <ogi/coro/task_scope.hpp>
#include <ogi/thread_pool.hpp>

namespace ogi_phylo {
namespace {

struct job_traits : ogi::planned_io_trait {
  static constexpr ogi::error_kind error_mode = ogi::error_kind::fail_fast;
};
using scope_type = ogi::task_scope<job_traits>;
using pool_type = ogi::thread_pool<>;

uint64_t observed_add(uint64_t a, uint64_t b) noexcept {
  return b > __UINT64_MAX__ - a ? __UINT64_MAX__ : a + b;
}

struct job_lifetimes { uint64_t current{}, peak{}; };
class active_job_lifetime {
  job_lifetimes* observed_;
 public:
  explicit active_job_lifetime(job_lifetimes& observed) noexcept : observed_{&observed} {
    const auto active = ogi::atomic_fetch_add(&observed.current, uint64_t{1}, ogi::memory_order::relaxed) + 1;
    auto peak = ogi::atomic_load(&observed.peak, ogi::memory_order::relaxed);
    while (peak < active && !ogi::atomic_compare_exchange_weak(&observed.peak, &peak, active,
               ogi::memory_order::relaxed, ogi::memory_order::relaxed)) {}
  }
  ~active_job_lifetime() {
    (void)ogi::atomic_fetch_sub(&observed_->current, uint64_t{1}, ogi::memory_order::relaxed);
  }
};

bool control_root_charge(const ogi::resource_requirements& required,
                         uint64_t& payload,uint64_t& charge,error& err) noexcept {
  const auto plan=ogi::plan_aligned_region(required.backing_bytes,required.alignment);
  if(!plan)return fail(err,errc::overflow,0,"validation control-root charge overflow");
  payload=plan->allocation_bytes;
  return checked_add(payload,16,charge)||
    fail(err,errc::overflow,0,"validation control-root charge overflow");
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
  return fail(err,errc::resource_limit,0,"validation runtime root binding failed");
}

bool first_source_budget(const validation_job* jobs, size_t slot) noexcept {
  for (size_t i = 0; i < slot; ++i)
    if (jobs[i].source->memory == jobs[slot].source->memory) return false;
  return true;
}
bool first_source_graph(const validation_job* jobs, size_t slot) noexcept {
  for (size_t i = 0; i < slot; ++i)
    if (jobs[i].source == jobs[slot].source) return false;
  return true;
}
void account_budget(const memory_budget& memory, validation_batch_metrics& metrics) noexcept {
  metrics.owned_live_bytes = observed_add(metrics.owned_live_bytes, memory.current());
  metrics.owned_peak_upper_bound_bytes = observed_add(metrics.owned_peak_upper_bound_bytes, memory.peak());
  metrics.scratch_peak_upper_bound_bytes = observed_add(metrics.scratch_peak_upper_bound_bytes, memory.scratch_peak());
  metrics.allocation_count = observed_add(metrics.allocation_count, memory.allocation_count());
  metrics.tracked_copy_bytes = observed_add(metrics.tracked_copy_bytes, memory.tracked_copy_bytes());
}
void account_graph(const graph& value, validation_batch_metrics& metrics) noexcept {
  metrics.planned_bytes = observed_add(metrics.planned_bytes, value.pool.metrics.planned_bytes);
  metrics.reserved_bytes = observed_add(metrics.reserved_bytes, value.pool.metrics.reserved_bytes);
  metrics.metadata_bytes = observed_add(metrics.metadata_bytes, value.pool.metrics.metadata_bytes);
  metrics.index_bytes = observed_add(metrics.index_bytes, value.genome_storage.index_bytes());
  metrics.virtual_bytes = observed_add(metrics.virtual_bytes, value.pool.metrics.virtual_bytes);
}
void account_runtime(const ogi::resource_requirements& required, uint64_t payload,
                     validation_batch_metrics& metrics) noexcept {
  metrics.planned_bytes = observed_add(metrics.planned_bytes, required.backing_bytes);
  metrics.reserved_bytes = observed_add(metrics.reserved_bytes, payload);
  metrics.metadata_bytes = observed_add(metrics.metadata_bytes, required.metadata_bytes);
}
void observe_job(validation_job& job) noexcept {
  const auto& memory = *job.options.memory;
  job.scratch = {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
                 memory.allocation_count(), memory.tracked_copy_bytes()};
}

ogi::task<void, job_traits> run_job(validation_job* job, size_t slot, job_lifetimes* observed) {
  job->status = validation_job_status::running;
  if (co_await ogi::cancel_point{}) {
    job->status = validation_job_status::cancelled;
    job->problem = {errc::unsupported, slot, "validation batch cancelled before entry"};
    co_return;
  }
  active_job_lifetime active{*observed};
  const auto started = clock_ns();
  const bool valid = validate_semantics(*job->source, job->options, job->problem, &job->validation);
  job->validation_ns = clock_ns() - started;
  // No cancellation check after the synchronous kernel: its real completed
  // success/failure is retained even if stop arrived while it was running.
  job->status = valid ? validation_job_status::succeeded : validation_job_status::failed;
  if (job->options.memory->current()) {
    job->problem = {errc::invalid_graph, slot, "validation scratch ownership imbalance"};
    job->status = validation_job_status::failed;
  }
}

}  // namespace

bool validation_batch(validation_job* jobs, size_t count, const validation_batch_options& options,
                      validation_batch_metrics& metrics, error& err) noexcept {
  metrics = {};
  metrics.workers_requested = options.workers;
  const auto started = clock_ns();
  if (!options.memory || !jobs || !count || count > validation_batch_max_jobs ||
      !options.workers || options.workers > validation_batch_max_jobs ||
      !options.aggregate_owned_bytes || !options.worker_stack_bytes ||
      options.worker_stack_bytes > __SIZE_MAX__ || !options.maximum_frame_bytes ||
      options.maximum_frame_bytes > __SIZE_MAX__ ||
      reinterpret_cast<uintptr_t>(jobs) % alignof(validation_job) ||
      reinterpret_cast<uintptr_t>(options.memory) % alignof(memory_budget))
    return fail(err, errc::invalid_graph, 0, "invalid validation batch plan");

  // Establish all source/budget pointers before any cross-job alias check.
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    if (!job.source || reinterpret_cast<uintptr_t>(job.source) % alignof(graph) ||
        !job.source->finalized || !job.source->memory ||
        reinterpret_cast<uintptr_t>(job.source->memory) % alignof(memory_budget) ||
        !job.options.memory || reinterpret_cast<uintptr_t>(job.options.memory) % alignof(memory_budget) ||
        job.options.memory->current() || job.status != validation_job_status::pending)
      return fail(err, errc::invalid_graph, i, "validation needs frozen sources and empty private budgets");
  }
  uint64_t admission = options.memory->current();
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    if (job.source->memory == options.memory || job.options.memory == options.memory)
      return fail(err, errc::invalid_graph, i, "validation controller must not alias source or scratch budgets");
    for (size_t j = 0; j < count; ++j)
      if (job.options.memory == jobs[j].source->memory)
        return fail(err, errc::invalid_graph, i, "validation scratch budget aliases an input");
    for (size_t j = 0; j < i; ++j)
      if (job.options.memory == jobs[j].options.memory)
        return fail(err, errc::invalid_graph, i, "validation jobs cannot share scratch budgets");
    if ((first_source_budget(jobs, i) &&
         !checked_add(admission, job.source->memory->current(), admission)) ||
        !checked_add(admission, job.options.memory->limit(), admission))
      return fail(err, errc::overflow, i, "validation aggregate source/private budget overflow");
  }

  const auto workers = options.workers < count ? options.workers : uint32_t(count);
  const auto total_slots = count + workers;
  const auto queue_required = ogi::queue<std::coroutine_handle<>, 14>::requirements(total_slots);
  if (!queue_required || queue_required->backing_bytes > pool_type::legacy_queue_capacity)
    return fail(err, errc::resource_limit, 0, "validation queue exceeds executor bounds");
  ogi::thread_pool_options pool_options{};
  pool_options.queue_capacity = pool_type::minimum_queue_capacity(total_slots);
  pool_options.threads.stack_bytes = size_t(options.worker_stack_bytes);
  const auto pool_required = pool_type::requirements(workers, pool_options);
  ogi::frame_class_options frame_class{size_t(options.maximum_frame_bytes), count, 64};
  ogi::frame_domain_options frame_options{};
  frame_options.classes = &frame_class;
  frame_options.class_count = 1;
  frame_options.reservation_capacity = 1;
  frame_options.oversize_policy = ogi::frame_oversize_policy::reject;
  const auto frame_required = ogi::frame_domain::requirements(frame_options);
  const auto scope_required = scope_type::requirements(count);
  if (!pool_required || !frame_required || !scope_required)
    return fail(err, errc::resource_limit, 0, "unsupported validation runtime plan");
  uint64_t pool_payload{}, frame_payload{}, scope_payload{}, pool_charge{}, frame_charge{}, scope_charge{};
  if (!control_root_charge(*pool_required, pool_payload, pool_charge, err) ||
      !control_root_charge(*frame_required, frame_payload, frame_charge, err) ||
      !control_root_charge(*scope_required, scope_payload, scope_charge, err) ||
      !checked_add(pool_charge, frame_charge, metrics.control_bytes) ||
      !checked_add(metrics.control_bytes, scope_charge, metrics.control_bytes) ||
      !checked_add(admission, metrics.control_bytes, admission))
    return fail(err, errc::overflow, 0, "validation aggregate control plan overflow");
  metrics.aggregate_reserved_bytes = admission;
  if (admission > options.aggregate_owned_bytes)
    return fail(err, errc::resource_limit, 0, "validation aggregate owned-memory admission exceeded");
  if (metrics.control_bytes > options.memory->limit() - options.memory->current())
    return fail(err, errc::resource_limit, 0, "validation controller budget cannot hold planned roots");
  metrics.queue_capacity = metrics.queue_bytes = pool_options.queue_capacity;
  metrics.stack_bytes = pool_required->stack_bytes;
  metrics.frame_bytes = frame_required->backing_bytes;
  metrics.scope_bytes = scope_required->backing_bytes;
  for (size_t i = 0; i < count; ++i) {
    jobs[i].validation = {}; jobs[i].scratch = {}; jobs[i].problem = {}; jobs[i].validation_ns = 0;
  }

  job_lifetimes observed{};
  bool pool_acquired{}, frame_acquired{}, scope_acquired{}, pool_prepared{};
  error preparation_problem{};
  if (options.cancellation.stop_requested()) {
    for (size_t i = 0; i < count; ++i) {
      jobs[i].status = validation_job_status::cancelled;
      jobs[i].problem = {errc::unsupported, i, "validation batch cancelled before entry"};
    }
    metrics.prepare_ns = clock_ns() - started;
  } else {
    // All roots outlive scope callbacks, coroutine destruction, join and stop.
    ogi::owned_aligned_region pool_root{}, frame_root{}, scope_root{};
    auto execute = [&]() noexcept {
      if (!acquire_control_root(pool_root,*options.memory, *pool_required, pool_payload, preparation_problem)) return false;
      pool_acquired = true;
      if (!acquire_control_root(frame_root,*options.memory, *frame_required, frame_payload, preparation_problem)) return false;
      frame_acquired = true;
      if (!acquire_control_root(scope_root,*options.memory, *scope_required, scope_payload, preparation_problem)) return false;
      scope_acquired = true;
      auto pool_region = ogi::borrowed_region<pool_type::storage_tag>::try_make(
          pool_root.data(), pool_required->backing_bytes, pool_required->alignment);
      auto frame_region = ogi::borrowed_region<ogi::frame_domain_storage_tag>::try_make(
          frame_root.data(), frame_required->backing_bytes, frame_required->alignment);
      auto scope_region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
          scope_root.data(), scope_required->backing_bytes, scope_required->alignment);
      if (!pool_region || !frame_region || !scope_region)
        return fail(preparation_problem, errc::resource_limit, 0, "validation runtime root binding failed");
      auto domain = ogi::frame_domain::try_prepare(*frame_region, frame_options);
      if (!domain) return fail(preparation_problem, errc::resource_limit, 0, "validation frame-domain preparation failed");
      auto reservation = domain->try_reserve(count, size_t(options.maximum_frame_bytes));
      if (!reservation) return fail(preparation_problem, errc::resource_limit, 0, "validation frame reservation failed");
      auto pool = pool_type::try_prepare(*pool_region, workers, pool_options);
      if (!pool) return fail(preparation_problem, errc::resource_limit, pool.error().index,
                             "validation worker-pool preparation failed");
      pool_prepared = true;
      auto scope = scope_type::try_prepare(*scope_region, ogi::executor_ref{*pool},
                                           ogi::move(*reservation), count);
      if (!scope) return fail(preparation_problem, errc::resource_limit, 0, "validation task-scope preparation failed");
      metrics.workers_used = workers;
      metrics.prepare_ns = clock_ns() - started;
      const auto batch_started = clock_ns();
      {
        // Unregister before scope destruction. The callback never joins work.
        ogi::stop_callback cancel{options.cancellation, [owner = &*scope]() noexcept {
          (void)owner->request_cancel();
        }};
        for (size_t i = 0; i < count; ++i) {
          auto submitted = scope->try_spawn([job = jobs + i, i, &observed]() {
            return run_job(job, i, &observed);
          });
          if (!submitted) {
            if (submitted.error() == ogi::resource_errc::closed) {
              jobs[i].status = validation_job_status::cancelled;
              jobs[i].problem = {errc::unsupported, i, "validation batch cancelled before entry"};
            } else {
              jobs[i].status = validation_job_status::failed;
              jobs[i].problem = {errc::resource_limit, i, "validation job admission failed"};
            }
            (void)scope->request_cancel();
            break;
          }
          ++metrics.submitted;
        }
        scope->join();
      }
      pool->stop();
      metrics.batch_ns = clock_ns() - batch_started;
      return true;
    };
    if (!execute()) metrics.prepare_ns = clock_ns() - started;
  }

  // No controller roots or running tasks survive this point. Budget histories
  // are read only after all writers have joined, never polled concurrently.
  metrics.peak_active_job_lifetimes = ogi::atomic_load(&observed.peak, ogi::memory_order::relaxed);
  account_budget(*options.memory, metrics);
  if (pool_acquired) account_runtime(*pool_required, pool_payload, metrics);
  if (frame_acquired) account_runtime(*frame_required, frame_payload, metrics);
  if (scope_acquired) account_runtime(*scope_required, scope_payload, metrics);
  if (pool_prepared) metrics.virtual_bytes = observed_add(metrics.virtual_bytes, pool_required->virtual_bytes);
  size_t first_failed = count, first_cancelled = count;
  for (size_t i = 0; i < count; ++i) {
    if (first_source_budget(jobs, i)) account_budget(*jobs[i].source->memory, metrics);
    if (first_source_graph(jobs, i)) account_graph(*jobs[i].source, metrics);
    account_budget(*jobs[i].options.memory, metrics);
    observe_job(jobs[i]);
    if (jobs[i].status == validation_job_status::pending) {
      jobs[i].status = validation_job_status::cancelled;
      jobs[i].problem = preparation_problem.code != errc::none ? preparation_problem :
        error{errc::unsupported, i, "validation batch cancelled before entry"};
    }
    if (jobs[i].status == validation_job_status::succeeded) ++metrics.succeeded;
    else if (jobs[i].status == validation_job_status::failed) {
      ++metrics.failed;
      if (first_failed == count) first_failed = i;
    } else {
      ++metrics.cancelled;
      if (first_cancelled == count) first_cancelled = i;
    }
  }
  if (first_failed != count) { err = jobs[first_failed].problem; return false; }
  if (first_cancelled != count) { err = jobs[first_cancelled].problem; return false; }
  err = {};
  return true;
}

}  // namespace ogi_phylo
