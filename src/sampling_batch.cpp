#include <ogi_phylo/sampling.hpp>

#include <ogi/coro/task_scope.hpp>
#include <ogi/thread_pool.hpp>

namespace ogi_phylo {
namespace {

struct job_traits : ogi::planned_io_trait {
  static constexpr ogi::error_kind error_mode = ogi::error_kind::fail_fast;
};
using scope_type = ogi::task_scope<job_traits>;
using pool_type = ogi::thread_pool<>;

uint64_t saturated_add(uint64_t a, uint64_t b) noexcept {
  return b > __UINT64_MAX__ - a ? __UINT64_MAX__ : a + b;
}

// memory_budget::allocate stores its two-u64, alignas(16) accounting header.
// Keep this pre-admission charge distinct from actual allocation statistics.
constexpr uint64_t allocation_header_bytes = 16;
bool root_charge(const ogi::resource_requirements& required,
                 uint64_t& payload, uint64_t& charge, error& err) noexcept {
  return (checked_add(required.backing_bytes, required.alignment - 1, payload) &&
          checked_add(payload, allocation_header_bytes, charge) && payload <= __SIZE_MAX__) ||
    fail(err, errc::overflow, 0, "sampling control-root charge overflow");
}

class aligned_root {
  memory_budget* memory_{};
  void* allocation_{};
 public:
  void* data{};
  ~aligned_root() { if (memory_) memory_->deallocate(allocation_); }
  bool allocate(memory_budget& memory, const ogi::resource_requirements& required,
                uint64_t payload, error& err) noexcept {
    allocation_ = memory.allocate(size_t(payload), err, true);
    if (!allocation_) return false;
    memory_ = &memory;
    auto address = reinterpret_cast<uintptr_t>(allocation_);
    auto aligned = (address + required.alignment - 1) & ~(uintptr_t(required.alignment) - 1);
    data = reinterpret_cast<void*>(aligned);
    return true;
  }
};

ogi::task<void, job_traits> run_job(const tree_sampler* sampler, uint64_t seed,
                                   sampling_job* job) {
  job->status = sampling_job_status::running;
  if (co_await ogi::cancel_point{}) {
    job->status = sampling_job_status::cancelled;
    co_return;
  }
  if (!sampler->sample(seed, job->id, *job->output, job->options,
                       job->sampling, job->problem)) {
    job->status = sampling_job_status::failed;
    co_return;
  }
  if (co_await ogi::cancel_point{}) {
    job->status = sampling_job_status::cancelled;
    co_return;
  }
  if (!sampler->verify(*job->output, job->options, job->problem, &job->validation)) {
    job->status = sampling_job_status::failed;
    co_return;
  }
  job->status = sampling_job_status::succeeded;
}

void account_budget(const memory_budget& memory, sampling_batch_metrics& metrics) noexcept {
  metrics.owned_live_bytes = saturated_add(metrics.owned_live_bytes, memory.current());
  metrics.owned_peak_upper_bound_bytes = saturated_add(metrics.owned_peak_upper_bound_bytes, memory.peak());
  metrics.scratch_peak_upper_bound_bytes = saturated_add(metrics.scratch_peak_upper_bound_bytes, memory.scratch_peak());
  metrics.allocation_count = saturated_add(metrics.allocation_count, memory.allocation_count());
  metrics.tracked_copy_bytes = saturated_add(metrics.tracked_copy_bytes, memory.tracked_copy_bytes());
}
void account_graph(const graph& graph, sampling_batch_metrics& metrics) noexcept {
  metrics.planned_bytes = saturated_add(metrics.planned_bytes, graph.pool.metrics.planned_bytes);
  metrics.reserved_bytes = saturated_add(metrics.reserved_bytes, graph.pool.metrics.reserved_bytes);
  metrics.metadata_bytes = saturated_add(metrics.metadata_bytes, graph.pool.metrics.metadata_bytes);
  metrics.index_bytes = saturated_add(metrics.index_bytes, graph.genome_storage.index_bytes());
  metrics.virtual_bytes = saturated_add(metrics.virtual_bytes, graph.pool.metrics.virtual_bytes);
}

}  // namespace

bool sample_batch(const tree_sampler& sampler, uint64_t seed, sampling_job* jobs,
                  size_t count, const sampling_batch_options& options,
                  sampling_batch_metrics& metrics, error& err) noexcept {
  metrics = {};
  metrics.workers_requested = options.workers;
  const auto started = clock_ns();
  const auto* source = sampler.source();
  if (!source || !source->finalized || !source->memory || !options.memory ||
      !jobs || !count || !options.workers || options.workers > 64 ||
      !options.worker_stack_bytes || options.worker_stack_bytes > __SIZE_MAX__ ||
      !options.maximum_frame_bytes || options.maximum_frame_bytes > __SIZE_MAX__)
    return fail(err, errc::invalid_graph, 0, "invalid sampling batch plan");

  uint64_t total_slots{}, record_span{};
  if (!checked_add(count, options.workers, total_slots) || total_slots > __SIZE_MAX__ ||
      !checked_mul(count, sizeof(sampling_job), record_span) || record_span > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "sampling queue or work-record span overflow");
  // The convenience minimum_queue_capacity() rounds with a trapping helper;
  // reject unrepresentable plans through the checked queue planner first.
  auto queue_required = ogi::queue<std::coroutine_handle<>, 14>::requirements(size_t(total_slots));
  if (!queue_required || queue_required->backing_bytes > pool_type::legacy_queue_capacity)
    return fail(err, errc::resource_limit, 0, "sampling queue plan exceeds executor bounds");

  uint64_t admission = options.memory->current();
  if (source->memory != options.memory &&
      !checked_add(admission, source->memory->current(), admission))
    return fail(err, errc::overflow, 0, "sampling aggregate budget overflow");
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    if (!job.output || job.output == source || !job.options.memory ||
        job.options.memory == options.memory || job.options.memory == source->memory ||
        job.options.memory->current() || job.output->memory || job.output->finalized ||
        job.output->nodes.size() || job.output->edges.size() ||
        job.status != sampling_job_status::pending)
      return fail(err, errc::invalid_graph, i, "sampling jobs need fresh independent outputs and budgets");
    for (size_t j = 0; j < i; ++j)
      if (jobs[j].output == job.output || jobs[j].options.memory == job.options.memory)
        return fail(err, errc::invalid_graph, i, "sampling jobs cannot share output or budget");
    if (!checked_add(admission, job.options.memory->limit(), admission))
      return fail(err, errc::overflow, i, "sampling aggregate budget overflow");
  }
  ogi::thread_pool_options pool_options{};
  pool_options.queue_capacity = pool_type::minimum_queue_capacity(size_t(total_slots));
  pool_options.threads.stack_bytes = size_t(options.worker_stack_bytes);
  auto pool_required = pool_type::requirements(options.workers, pool_options);
  ogi::frame_class_options frame_class{size_t(options.maximum_frame_bytes), count, 64};
  ogi::frame_domain_options frame_options{};
  frame_options.classes = &frame_class;
  frame_options.class_count = 1;
  frame_options.reservation_capacity = 1;
  frame_options.oversize_policy = ogi::frame_oversize_policy::reject;
  auto frame_required = ogi::frame_domain::requirements(frame_options);
  auto scope_required = scope_type::requirements(count);
  if (!pool_required || !frame_required || !scope_required)
    return fail(err, errc::resource_limit, 0, "unsupported or excessive sampling runtime plan");
  uint64_t pool_payload{}, frame_payload{}, scope_payload{}, pool_charge{}, frame_charge{}, scope_charge{};
  if (!root_charge(*pool_required, pool_payload, pool_charge, err) ||
      !root_charge(*frame_required, frame_payload, frame_charge, err) ||
      !root_charge(*scope_required, scope_payload, scope_charge, err) ||
      !checked_add(pool_charge, frame_charge, metrics.control_bytes) ||
      !checked_add(metrics.control_bytes, scope_charge, metrics.control_bytes) ||
      !checked_add(admission, metrics.control_bytes, admission))
    return fail(err, errc::overflow, 0, "sampling aggregate control plan overflow");
  metrics.aggregate_reserved_bytes = admission;
  if (admission > options.aggregate_owned_bytes)
    return fail(err, errc::resource_limit, 0, "sampling aggregate owned-memory admission exceeded");

  metrics.queue_capacity = pool_options.queue_capacity;
  // Exact shared work-ring bytes, not all non-stack executor metadata.
  metrics.queue_bytes = pool_options.queue_capacity;
  metrics.stack_bytes = pool_required->stack_bytes;
  metrics.frame_bytes = frame_required->backing_bytes;
  metrics.scope_bytes = scope_required->backing_bytes;
  error admission_problem{};
  bool prepared{};
  {
    aligned_root pool_root{}, frame_root{}, scope_root{};
    auto execute = [&]() noexcept {
      if (!pool_root.allocate(*options.memory, *pool_required, pool_payload, err) ||
          !frame_root.allocate(*options.memory, *frame_required, frame_payload, err) ||
          !scope_root.allocate(*options.memory, *scope_required, scope_payload, err)) return false;
      auto pool_region = ogi::borrowed_region<pool_type::storage_tag>::try_make(
          pool_root.data, pool_required->backing_bytes, pool_required->alignment);
      auto frame_region = ogi::borrowed_region<ogi::frame_domain_storage_tag>::try_make(
          frame_root.data, frame_required->backing_bytes, frame_required->alignment);
      auto scope_region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
          scope_root.data, scope_required->backing_bytes, scope_required->alignment);
      if (!pool_region || !frame_region || !scope_region)
        return fail(err, errc::resource_limit, 0, "sampling runtime root binding failed");
      auto domain = ogi::frame_domain::try_prepare(*frame_region, frame_options);
      if (!domain) return fail(err, errc::resource_limit, 0, "sampling frame-domain preparation failed");
      auto reservation = domain->try_reserve(count, size_t(options.maximum_frame_bytes));
      if (!reservation) return fail(err, errc::resource_limit, 0, "sampling frame reservation failed");
      auto pool = pool_type::try_prepare(*pool_region, options.workers, pool_options);
      if (!pool) return fail(err, errc::resource_limit, pool.error().index,
                            "sampling worker-pool preparation failed");
      auto scope = scope_type::try_prepare(*scope_region, ogi::executor_ref{*pool},
                                           ogi::move(*reservation), count);
      if (!scope) return fail(err, errc::resource_limit, 0, "sampling task-scope preparation failed");
      prepared = true;
      metrics.workers_used = options.workers;
      metrics.prepare_ns = clock_ns() - started;
      const auto batch_start = clock_ns();
      {
        // Callback only closes admission/requests cooperative stop. It neither
        // joins nor waits for executor work. Unregister it while scope lives.
        ogi::stop_callback cancel{options.cancellation, [owner = &*scope]() noexcept {
          (void)owner->request_cancel();
        }};
        for (size_t i = 0; i < count; ++i) {
          jobs[i].sampling = {}; jobs[i].validation = {}; jobs[i].problem = {};
          auto submitted = scope->try_spawn([&sampler, seed, job = jobs + i]() {
            return run_job(&sampler, seed, job);
          });
          if (!submitted) {
            admission_problem = {errc::resource_limit, i, "sampling job admission failed or batch cancelled"};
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

  // No worker or final-suspend destructor can access these records now.
  account_budget(*options.memory, metrics);
  if (source->memory != options.memory) account_budget(*source->memory, metrics);
  account_graph(*source, metrics);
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
    if (job.status == sampling_job_status::pending) job.status = sampling_job_status::cancelled;
    if (job.status == sampling_job_status::succeeded) ++metrics.succeeded;
    else if (job.status == sampling_job_status::failed) {
      ++metrics.failed;
      if (earliest == count || job.id < jobs[earliest].id) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err, errc::unsupported, 0, "sampling batch cancelled");
  return true;
}

}  // namespace ogi_phylo
