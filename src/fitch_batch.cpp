#include <ogi_phylo/fitch.hpp>
#include <ogi/owned_aligned_region.hpp>

#include <ogi/coro/task_scope.hpp>
#include <ogi/thread_pool.hpp>
#include <ogi/atomic.hpp>

namespace ogi_phylo {
namespace {

struct job_traits : ogi::planned_io_trait {
  static constexpr ogi::error_kind error_mode = ogi::error_kind::fail_fast;
};
using scope_type = ogi::task_scope<job_traits>;
using pool_type = ogi::thread_pool<>;

struct job_lifetimes {
  uint64_t current{}, peak{};
};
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

uint64_t saturated_add(uint64_t a, uint64_t b) noexcept {
  return b > __UINT64_MAX__ - a ? __UINT64_MAX__ : a + b;
}

// memory_budget's accounting header is two u64s, aligned to sixteen bytes.
constexpr uint64_t allocation_header_bytes = 16;
bool control_root_charge(const ogi::resource_requirements& required,
                         uint64_t& payload,uint64_t& charge,error& err) noexcept {
  const auto plan=ogi::plan_aligned_region(required.backing_bytes,required.alignment);
  if(!plan)return fail(err,errc::overflow,0,"Fitch control-root charge overflow");
  payload=plan->allocation_bytes;
  return checked_add(payload,allocation_header_bytes,charge)||
    fail(err,errc::overflow,0,"Fitch control-root charge overflow");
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
  return fail(err,errc::resource_limit,0,"Fitch runtime root binding failed");
}

ogi::task<void, job_traits> run_job(fitch_job* job, job_lifetimes* observed) {
  job->status = fitch_job_status::running;
  if (co_await ogi::cancel_point{}) {
    job->status = fitch_job_status::cancelled;
    co_return;
  }
  active_job_lifetime active{*observed};
  if (!job->owner->reassign(*job->output, job->options, job->algorithm,
                             job->reassignment, job->problem)) {
    job->status = fitch_job_status::failed;
    co_return;
  }
  if (co_await ogi::cancel_point{}) {
    job->status = fitch_job_status::cancelled;
    co_return;
  }
  if (!job->owner->verify(*job->output, job->options, job->algorithm,
                           job->problem, &job->validation)) {
    job->status = fitch_job_status::failed;
    co_return;
  }
  job->status = fitch_job_status::succeeded;
}

bool first_source_graph(const fitch_job* jobs, size_t slot) noexcept {
  const auto* source = jobs[slot].owner->source();
  for (size_t i = 0; i < slot; ++i)
    if (jobs[i].owner->source() == source) return false;
  return true;
}
bool first_source_budget(const fitch_job* jobs, size_t slot,
                         const memory_budget* controller) noexcept {
  const auto* memory = jobs[slot].owner->source()->memory;
  if (memory == controller) return false;
  for (size_t i = 0; i < slot; ++i)
    if (jobs[i].owner->source()->memory == memory) return false;
  return true;
}
void account_budget(const memory_budget& memory, fitch_batch_metrics& metrics) noexcept {
  metrics.owned_live_bytes = saturated_add(metrics.owned_live_bytes, memory.current());
  metrics.owned_peak_upper_bound_bytes = saturated_add(metrics.owned_peak_upper_bound_bytes, memory.peak());
  metrics.scratch_peak_upper_bound_bytes = saturated_add(metrics.scratch_peak_upper_bound_bytes, memory.scratch_peak());
  metrics.allocation_count = saturated_add(metrics.allocation_count, memory.allocation_count());
  metrics.tracked_copy_bytes = saturated_add(metrics.tracked_copy_bytes, memory.tracked_copy_bytes());
}
void account_graph(const graph& graph, fitch_batch_metrics& metrics) noexcept {
  metrics.planned_bytes = saturated_add(metrics.planned_bytes, graph.pool.metrics.planned_bytes);
  metrics.reserved_bytes = saturated_add(metrics.reserved_bytes, graph.pool.metrics.reserved_bytes);
  metrics.metadata_bytes = saturated_add(metrics.metadata_bytes, graph.pool.metrics.metadata_bytes);
  metrics.index_bytes = saturated_add(metrics.index_bytes, graph.genome_storage.index_bytes());
  metrics.virtual_bytes = saturated_add(metrics.virtual_bytes, graph.pool.metrics.virtual_bytes);
}

}  // namespace

bool fitch_batch(fitch_job* jobs, size_t count, const fitch_batch_options& options,
                 fitch_batch_metrics& metrics, error& err) noexcept {
  metrics = {};
  metrics.workers_requested = options.workers;
  const auto started = clock_ns();
  if (!options.memory || !jobs || !count || !options.workers || options.workers > 64 ||
      !options.worker_stack_bytes || options.worker_stack_bytes > __SIZE_MAX__ ||
      !options.maximum_frame_bytes || options.maximum_frame_bytes > __SIZE_MAX__)
    return fail(err, errc::invalid_graph, 0, "invalid Fitch batch plan");
  uint64_t total_slots{}, record_span{};
  if (!checked_add(count, options.workers, total_slots) || total_slots > __SIZE_MAX__ ||
      !checked_mul(count, sizeof(fitch_job), record_span) || record_span > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "Fitch queue or work-record span overflow");
  // Validate before the executor's trapping convenience rounding helper.
  const auto queue_required = ogi::queue<std::coroutine_handle<>, 14>::requirements(size_t(total_slots));
  if (!queue_required || queue_required->backing_bytes > pool_type::legacy_queue_capacity)
    return fail(err, errc::resource_limit, 0, "Fitch queue plan exceeds executor bounds");

  // First establish every source pointer before cross-job alias comparisons.
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    const auto* source = job.owner ? job.owner->source() : nullptr;
    if (!source || !source->finalized || !source->memory || !job.output ||
        !job.options.memory || job.options.memory == options.memory ||
        job.options.memory->current() || job.output->memory || job.output->finalized ||
        job.output->nodes.size() || job.output->edges.size() ||
        job.status != fitch_job_status::pending)
      return fail(err, errc::invalid_graph, i, "Fitch jobs need frozen sources and fresh independent outputs/budgets");
  }
  uint64_t admission = options.memory->current();
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    for (size_t j = 0; j < count; ++j)
      if (job.output == jobs[j].owner->source() ||
          job.options.memory == jobs[j].owner->source()->memory)
        return fail(err, errc::invalid_graph, i, "Fitch output graph/budget aliases an input");
    for (size_t j = 0; j < i; ++j)
      if (job.output == jobs[j].output || job.options.memory == jobs[j].options.memory)
        return fail(err, errc::invalid_graph, i, "Fitch jobs cannot share output or private budget");
    if (first_source_budget(jobs, i, options.memory) &&
        !checked_add(admission, job.owner->source()->memory->current(), admission))
      return fail(err, errc::overflow, i, "Fitch aggregate source budget overflow");
    if (!checked_add(admission, job.options.memory->limit(), admission))
      return fail(err, errc::overflow, i, "Fitch aggregate private budget overflow");
  }

  ogi::thread_pool_options pool_options{};
  pool_options.queue_capacity = pool_type::minimum_queue_capacity(size_t(total_slots));
  pool_options.threads.stack_bytes = size_t(options.worker_stack_bytes);
  const auto pool_required = pool_type::requirements(options.workers, pool_options);
  ogi::frame_class_options frame_class{size_t(options.maximum_frame_bytes), count, 64};
  ogi::frame_domain_options frame_options{};
  frame_options.classes = &frame_class;
  frame_options.class_count = 1;
  frame_options.reservation_capacity = 1;
  frame_options.oversize_policy = ogi::frame_oversize_policy::reject;
  const auto frame_required = ogi::frame_domain::requirements(frame_options);
  const auto scope_required = scope_type::requirements(count);
  if (!pool_required || !frame_required || !scope_required)
    return fail(err, errc::resource_limit, 0, "unsupported or excessive Fitch runtime plan");
  uint64_t pool_payload{}, frame_payload{}, scope_payload{}, pool_charge{}, frame_charge{}, scope_charge{};
  if (!control_root_charge(*pool_required, pool_payload, pool_charge, err) ||
      !control_root_charge(*frame_required, frame_payload, frame_charge, err) ||
      !control_root_charge(*scope_required, scope_payload, scope_charge, err) ||
      !checked_add(pool_charge, frame_charge, metrics.control_bytes) ||
      !checked_add(metrics.control_bytes, scope_charge, metrics.control_bytes) ||
      !checked_add(admission, metrics.control_bytes, admission))
    return fail(err, errc::overflow, 0, "Fitch aggregate control plan overflow");
  metrics.aggregate_reserved_bytes = admission;
  if (admission > options.aggregate_owned_bytes)
    return fail(err, errc::resource_limit, 0, "Fitch aggregate owned-memory admission exceeded");

  metrics.queue_capacity = pool_options.queue_capacity;
  metrics.queue_bytes = pool_options.queue_capacity;
  metrics.stack_bytes = pool_required->stack_bytes;
  metrics.frame_bytes = frame_required->backing_bytes;
  metrics.scope_bytes = scope_required->backing_bytes;
  error admission_problem{};
  bool prepared{};
  // Stack lifetime extends through all coroutine destruction, join and stop.
  job_lifetimes observed{};
  {
    ogi::owned_aligned_region pool_root{}, frame_root{}, scope_root{};
    auto execute = [&]() noexcept {
      if (!acquire_control_root(pool_root,*options.memory, *pool_required, pool_payload, err) ||
          !acquire_control_root(frame_root,*options.memory, *frame_required, frame_payload, err) ||
          !acquire_control_root(scope_root,*options.memory, *scope_required, scope_payload, err)) return false;
      auto pool_region = ogi::borrowed_region<pool_type::storage_tag>::try_make(
          pool_root.data(), pool_required->backing_bytes, pool_required->alignment);
      auto frame_region = ogi::borrowed_region<ogi::frame_domain_storage_tag>::try_make(
          frame_root.data(), frame_required->backing_bytes, frame_required->alignment);
      auto scope_region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
          scope_root.data(), scope_required->backing_bytes, scope_required->alignment);
      if (!pool_region || !frame_region || !scope_region)
        return fail(err, errc::resource_limit, 0, "Fitch runtime root binding failed");
      auto domain = ogi::frame_domain::try_prepare(*frame_region, frame_options);
      if (!domain) return fail(err, errc::resource_limit, 0, "Fitch frame-domain preparation failed");
      auto reservation = domain->try_reserve(count, size_t(options.maximum_frame_bytes));
      if (!reservation) return fail(err, errc::resource_limit, 0, "Fitch frame reservation failed");
      auto pool = pool_type::try_prepare(*pool_region, options.workers, pool_options);
      if (!pool) return fail(err, errc::resource_limit, pool.error().index,
                            "Fitch worker-pool preparation failed");
      auto scope = scope_type::try_prepare(*scope_region, ogi::executor_ref{*pool},
                                           ogi::move(*reservation), count);
      if (!scope) return fail(err, errc::resource_limit, 0, "Fitch task-scope preparation failed");
      prepared = true;
      metrics.workers_used = options.workers;
      metrics.prepare_ns = clock_ns() - started;
      const auto batch_start = clock_ns();
      {
        // Unregister while scope is alive. The callback never joins work.
        ogi::stop_callback cancel{options.cancellation, [owner = &*scope]() noexcept {
          (void)owner->request_cancel();
        }};
        for (size_t i = 0; i < count; ++i) {
          jobs[i].reassignment = {}; jobs[i].validation = {}; jobs[i].problem = {};
          auto submitted = scope->try_spawn([job = jobs + i, &observed]() { return run_job(job, &observed); });
          if (!submitted) {
            admission_problem = {errc::resource_limit, i, "Fitch job admission failed or batch cancelled"};
            (void)scope->request_cancel();
            break;
          }
          ++metrics.submitted;
        }
        scope->join();
      }
      pool->stop();
      metrics.batch_ns = clock_ns() - batch_start;
      return true;
    };
    if (!execute() && !prepared) {
      metrics.prepare_ns = clock_ns() - started;
      return false;
    }
  }

  // All task final-suspend destructors and runtime roots are gone now.
  metrics.peak_active_job_lifetimes = ogi::atomic_load(&observed.peak, ogi::memory_order::relaxed);
  account_budget(*options.memory, metrics);
  for (size_t i = 0; i < count; ++i) {
    if (first_source_budget(jobs, i, options.memory))
      account_budget(*jobs[i].owner->source()->memory, metrics);
    if (first_source_graph(jobs, i)) account_graph(*jobs[i].owner->source(), metrics);
  }
  metrics.planned_bytes = saturated_add(metrics.planned_bytes,
      saturated_add(pool_required->backing_bytes, saturated_add(frame_required->backing_bytes, scope_required->backing_bytes)));
  metrics.reserved_bytes = saturated_add(metrics.reserved_bytes,
      saturated_add(pool_payload, saturated_add(frame_payload, scope_payload)));
  metrics.metadata_bytes = saturated_add(metrics.metadata_bytes,
      saturated_add(pool_required->metadata_bytes, saturated_add(frame_required->metadata_bytes, scope_required->metadata_bytes)));
  metrics.virtual_bytes = saturated_add(metrics.virtual_bytes, pool_required->virtual_bytes);
  size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    account_budget(*job.options.memory, metrics);
    account_graph(*job.output, metrics);
    if (job.status == fitch_job_status::pending) job.status = fitch_job_status::cancelled;
    if (job.status == fitch_job_status::succeeded) ++metrics.succeeded;
    else if (job.status == fitch_job_status::failed) {
      ++metrics.failed;
      if (earliest == count || job.id < jobs[earliest].id) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err, errc::unsupported, 0, "Fitch batch cancelled");
  return true;
}

}  // namespace ogi_phylo
