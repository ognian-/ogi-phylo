#include "scored_spr_internal.hpp"
#include <ogi/owned_aligned_region.hpp>

#include <ogi/coro/task_scope.hpp>
#include <ogi/thread_pool.hpp>

namespace ogi_phylo {
namespace {
struct job_traits : ogi::planned_io_trait {
  static constexpr ogi::error_kind error_mode = ogi::error_kind::fail_fast;
};
using scope_type = ogi::task_scope<job_traits>;
using pool_type = ogi::thread_pool<>;
uint64_t add(uint64_t a, uint64_t b) noexcept {
  return b > __UINT64_MAX__ - a ? __UINT64_MAX__ : a + b;
}
bool control_root_charge(const ogi::resource_requirements& required,
                         uint64_t& payload,uint64_t& charge,error& err) noexcept {
  const auto plan=ogi::plan_aligned_region(required.backing_bytes,required.alignment);
  if(!plan)return fail(err,errc::overflow,0,"scored-SPR control-root charge overflow");
  payload=plan->allocation_bytes;
  return checked_add(payload,16,charge)||
    fail(err,errc::overflow,0,"scored-SPR control-root charge overflow");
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
  return fail(err,errc::resource_limit,0,"scored-SPR runtime root binding failed");
}
struct address_span { uintptr_t begin{}, end{}; };
bool span(const void* pointer, uint64_t bytes, address_span& out) noexcept {
  const auto at = reinterpret_cast<uintptr_t>(pointer);
  if (!pointer || bytes > __UINTPTR_MAX__ - at) return false;
  out = {at, at + uintptr_t(bytes)}; return true;
}
bool overlap(address_span a, address_span b) noexcept {
  return a.begin < b.end && b.begin < a.end;
}
ogi::task<void, job_traits> run_job(scored_spr_job* job, ogi::stop_token token) {
  job->status = scored_spr_status::running;
  if (co_await ogi::cancel_point{}) {
    job->status = scored_spr_status::cancelled; co_return;
  }
  (void)score_spr_candidate(*job, job->problem, token);
}
void account_budget(const memory_budget& memory, scored_spr_batch_metrics& metrics) noexcept {
  metrics.owned_live_bytes = add(metrics.owned_live_bytes, memory.current());
  metrics.owned_peak_upper_bound_bytes = add(metrics.owned_peak_upper_bound_bytes, memory.peak());
  metrics.scratch_peak_upper_bound_bytes = add(metrics.scratch_peak_upper_bound_bytes, memory.scratch_peak());
  metrics.allocation_count = add(metrics.allocation_count, memory.allocation_count());
  metrics.tracked_copy_bytes = add(metrics.tracked_copy_bytes, memory.tracked_copy_bytes());
}
void account_graph(const graph& graph, scored_spr_batch_metrics& metrics) noexcept {
  metrics.planned_bytes = add(metrics.planned_bytes, graph.pool.metrics.planned_bytes);
  metrics.reserved_bytes = add(metrics.reserved_bytes, graph.pool.metrics.reserved_bytes);
  metrics.metadata_bytes = add(metrics.metadata_bytes, graph.pool.metrics.metadata_bytes);
  metrics.index_bytes = add(metrics.index_bytes, graph.genome_storage.index_bytes());
  metrics.virtual_bytes = add(metrics.virtual_bytes, graph.pool.metrics.virtual_bytes);
}
}  // namespace

bool scored_spr_detail::check_jobs(scored_spr_job* jobs,size_t count,memory_budget* controller,
    uint64_t aggregate,uint64_t& admission,error& err) noexcept {
  if(!controller||!jobs||!count||reinterpret_cast<uintptr_t>(jobs)%alignof(scored_spr_job))
    return fail(err,errc::invalid_graph,0,"invalid scored-SPR job span/controller");
  uint64_t record_bytes{};address_span records{};
  if(!checked_mul(count,sizeof(scored_spr_job),record_bytes)||record_bytes>__SIZE_MAX__||!span(jobs,record_bytes,records))
    return fail(err,errc::overflow,0,"scored-SPR work-record span overflows");
  const auto* incumbent = jobs[0].incumbent;
  if (!incumbent || !incumbent->finalized || !incumbent->memory)
    return fail(err, errc::invalid_graph, 0, "scored-SPR needs a frozen common incumbent");
  admission = controller->current();
  if (incumbent->memory != controller &&
      !checked_add(admission, incumbent->memory->current(), admission))
    return fail(err, errc::overflow, 0, "scored-SPR source accounting overflow");
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    const auto* work = job.options.snapshot.memory;
    const auto* output = job.options.output.memory;
    if (job.incumbent != incumbent || !job.snapshot || !job.output || job.snapshot == job.output ||
        job.snapshot == incumbent || job.output == incumbent || !work || !output || work == output ||
        work == controller || output == controller ||
        work == incumbent->memory || output == incumbent->memory || work->current() || output->current() ||
        job.snapshot->memory || job.output->memory || job.snapshot->finalized || job.output->finalized ||
        job.snapshot->nodes.size() || job.snapshot->edges.size() ||
        job.output->nodes.size() || job.output->edges.size() || job.status != scored_spr_status::pending ||
        !job.options.max_attempts || !job.proposals ||
        (job.options.prescribed ? (!job.options.prescribed_count ||
          job.options.prescribed_count > job.options.max_attempts) : job.options.prescribed_count != 0))
      return fail(err, errc::invalid_graph, i, "scored-SPR jobs need fresh independent graphs, budgets and logs");
    const uint64_t bound = job.options.prescribed ? job.options.prescribed_count : job.options.max_attempts;
    uint64_t log_bytes{};
    address_span log{};
    if (bound > job.proposal_capacity ||
        !checked_mul(job.proposal_capacity, sizeof(scored_spr_proposal), log_bytes) ||
        log_bytes > __SIZE_MAX__ || !span(job.proposals, log_bytes, log))
      return fail(err, errc::overflow, i, "scored-SPR proposal span is short or overflows");
    address_span source_object{};
    (void)span(incumbent, sizeof(graph), source_object);
    if (reinterpret_cast<uintptr_t>(job.proposals) % alignof(scored_spr_proposal) ||
        overlap(log, records) || overlap(log, source_object))
      return fail(err, errc::invalid_graph, i, "scored-SPR proposal span aliases work records");
    for (size_t j = 0; j < count; ++j) {
      address_span object{};
      if (jobs[j].snapshot && span(jobs[j].snapshot, sizeof(graph), object) && overlap(log, object))
        return fail(err, errc::invalid_graph, i, "scored-SPR log aliases a snapshot object");
      if (jobs[j].output && span(jobs[j].output, sizeof(graph), object) && overlap(log, object))
        return fail(err, errc::invalid_graph, i, "scored-SPR log aliases an output object");
      if (jobs[j].options.prescribed) {
        uint64_t pair_bytes{}; address_span pairs{};
        if (!checked_mul(jobs[j].options.prescribed_count, sizeof(scored_spr_pair), pair_bytes) ||
            pair_bytes > __SIZE_MAX__ || !span(jobs[j].options.prescribed, pair_bytes, pairs) ||
            reinterpret_cast<uintptr_t>(jobs[j].options.prescribed) % alignof(scored_spr_pair))
          return fail(err, errc::overflow, j, "scored-SPR prescribed-pair span overflows");
        if (overlap(log, pairs))
          return fail(err, errc::invalid_graph, i, "scored-SPR logs alias prescribed pairs");
      }
    }
    for (size_t j = 0; j < i; ++j) {
      const auto& prior = jobs[j];
      if (job.id == prior.id || job.snapshot == prior.snapshot || job.snapshot == prior.output ||
          job.output == prior.snapshot || job.output == prior.output ||
          work == prior.options.snapshot.memory || work == prior.options.output.memory ||
          output == prior.options.snapshot.memory || output == prior.options.output.memory)
        return fail(err, errc::invalid_graph, i, "scored-SPR jobs alias IDs, graphs or private budgets");
      uint64_t prior_bytes{}; address_span prior_log{};
      if (!checked_mul(prior.proposal_capacity, sizeof(scored_spr_proposal), prior_bytes) ||
          !span(prior.proposals, prior_bytes, prior_log) || overlap(log, prior_log))
        return fail(err, errc::invalid_graph, i, "scored-SPR proposal spans overlap");
    }
    if (!checked_add(admission, work->limit(), admission) ||
        !checked_add(admission, output->limit(), admission))
      return fail(err, errc::overflow, i, "scored-SPR private-quota sum overflows");
  }
  return admission<=aggregate || fail(err,errc::resource_limit,0,"scored-SPR aggregate owned-memory admission exceeded");
}

bool scored_spr_batch(scored_spr_job* jobs, size_t count, const scored_spr_batch_options& options,
                      scored_spr_batch_metrics& metrics, error& err) noexcept {
  metrics = {}; metrics.workers_requested = options.workers;
  const auto started = clock_ns();
  if (!options.memory || !jobs || reinterpret_cast<uintptr_t>(jobs) % alignof(scored_spr_job) ||
      !count || !options.workers || options.workers > 64 ||
      !options.worker_stack_bytes || options.worker_stack_bytes > __SIZE_MAX__ ||
      !options.maximum_frame_bytes || options.maximum_frame_bytes > __SIZE_MAX__)
    return fail(err, errc::invalid_graph, 0, "invalid scored-SPR batch plan");
  uint64_t total_slots{}, record_bytes{};
  address_span records{};
  if (!checked_add(count, options.workers, total_slots) || total_slots > __SIZE_MAX__ ||
      !checked_mul(count, sizeof(scored_spr_job), record_bytes) ||
      record_bytes > __SIZE_MAX__ || !span(jobs, record_bytes, records))
    return fail(err, errc::overflow, 0, "scored-SPR queue or work-record span overflow");
  const auto queue_required = ogi::queue<std::coroutine_handle<>, 14>::requirements(size_t(total_slots));
  if (!queue_required || queue_required->backing_bytes > pool_type::legacy_queue_capacity)
    return fail(err, errc::resource_limit, 0, "scored-SPR queue exceeds executor bounds");
  uint64_t admission{};
  if(!scored_spr_detail::check_jobs(jobs,count,options.memory,options.aggregate_owned_bytes,admission,err))return false;
  const auto* incumbent=jobs[0].incumbent;
  ogi::thread_pool_options pool_options{};
  pool_options.queue_capacity = pool_type::minimum_queue_capacity(size_t(total_slots));
  pool_options.threads.stack_bytes = size_t(options.worker_stack_bytes);
  const auto pool_required = pool_type::requirements(options.workers, pool_options);
  ogi::frame_class_options frame_class{size_t(options.maximum_frame_bytes), count, 64};
  ogi::frame_domain_options frame_options{};
  frame_options.classes = &frame_class; frame_options.class_count = 1;
  frame_options.reservation_capacity = 1;
  frame_options.oversize_policy = ogi::frame_oversize_policy::reject;
  const auto frame_required = ogi::frame_domain::requirements(frame_options);
  const auto scope_required = scope_type::requirements(count);
  if (!pool_required || !frame_required || !scope_required)
    return fail(err, errc::resource_limit, 0, "unsupported scored-SPR runtime plan");
  uint64_t pool_payload{}, frame_payload{}, scope_payload{}, pool_charge{}, frame_charge{}, scope_charge{};
  if (!control_root_charge(*pool_required, pool_payload, pool_charge, err) ||
      !control_root_charge(*frame_required, frame_payload, frame_charge, err) ||
      !control_root_charge(*scope_required, scope_payload, scope_charge, err) ||
      !checked_add(pool_charge, frame_charge, metrics.control_bytes) ||
      !checked_add(metrics.control_bytes, scope_charge, metrics.control_bytes) ||
      !checked_add(admission, metrics.control_bytes, admission))
    return fail(err, errc::overflow, 0, "scored-SPR control admission overflows");
  metrics.aggregate_reserved_bytes = admission;
  if (admission > options.aggregate_owned_bytes)
    return fail(err, errc::resource_limit, 0, "scored-SPR aggregate owned-memory admission exceeded");
  metrics.queue_capacity = pool_options.queue_capacity;
  metrics.queue_bytes = pool_options.queue_capacity;
  metrics.stack_bytes = pool_required->stack_bytes;
  metrics.frame_bytes = frame_required->backing_bytes;
  metrics.scope_bytes = scope_required->backing_bytes;
  error admission_problem{}; bool prepared{};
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
        return fail(err, errc::resource_limit, 0, "scored-SPR runtime root binding failed");
      auto domain = ogi::frame_domain::try_prepare(*frame_region, frame_options);
      if (!domain) return fail(err, errc::resource_limit, 0, "scored-SPR frame preparation failed");
      auto reservation = domain->try_reserve(count, size_t(options.maximum_frame_bytes));
      if (!reservation) return fail(err, errc::resource_limit, 0, "scored-SPR frame reservation failed");
      auto pool = pool_type::try_prepare(*pool_region, options.workers, pool_options);
      if (!pool) return fail(err, errc::resource_limit, pool.error().index, "scored-SPR pool preparation failed");
      auto scope = scope_type::try_prepare(*scope_region, ogi::executor_ref{*pool},
                                           ogi::move(*reservation), count);
      if (!scope) return fail(err, errc::resource_limit, 0, "scored-SPR scope preparation failed");
      ogi::stop_source cancellation{};
      prepared = true; metrics.workers_used = options.workers;
      metrics.prepare_ns = clock_ns() - started;
      const auto batch_start = clock_ns();
      {
        ogi::stop_callback cancel{options.cancellation, [&]() noexcept {
          (void)cancellation.request_stop(); (void)scope->request_cancel();
        }};
        for (size_t i = 0; i < count; ++i) {
          jobs[i].metrics = {}; jobs[i].problem = {};
          auto submitted = scope->try_spawn([job = jobs + i, token = cancellation.get_token()]() {
            return run_job(job, token);
          });
          if (!submitted) {
            admission_problem = {errc::resource_limit, i, "scored-SPR admission failed or batch cancelled"};
            (void)cancellation.request_stop(); (void)scope->request_cancel(); break;
          }
          ++metrics.submitted;
        }
        scope->join();
      }
      pool->stop(); metrics.batch_ns = clock_ns() - batch_start; return true;
    };
    if (!execute() && !prepared) { metrics.prepare_ns = clock_ns() - started; return false; }
  }
  account_budget(*options.memory, metrics);
  if (incumbent->memory != options.memory) account_budget(*incumbent->memory, metrics);
  account_graph(*incumbent, metrics);
  metrics.planned_bytes = add(metrics.planned_bytes,
      add(pool_required->backing_bytes, add(frame_required->backing_bytes, scope_required->backing_bytes)));
  metrics.reserved_bytes = add(metrics.reserved_bytes, add(pool_payload, add(frame_payload, scope_payload)));
  metrics.metadata_bytes = add(metrics.metadata_bytes,
      add(pool_required->metadata_bytes, add(frame_required->metadata_bytes, scope_required->metadata_bytes)));
  metrics.virtual_bytes = add(metrics.virtual_bytes, pool_required->virtual_bytes);
  size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    account_budget(*job.options.snapshot.memory, metrics);
    account_budget(*job.options.output.memory, metrics);
    account_graph(*job.snapshot, metrics); account_graph(*job.output, metrics);
    const auto& working = job.metrics.working;
    metrics.planned_bytes = add(metrics.planned_bytes, working.planned_bytes);
    metrics.reserved_bytes = add(metrics.reserved_bytes, working.reserved_bytes);
    metrics.metadata_bytes = add(metrics.metadata_bytes, working.metadata_bytes);
    metrics.virtual_bytes = add(metrics.virtual_bytes, working.virtual_bytes);
    if (job.status == scored_spr_status::pending) job.status = scored_spr_status::cancelled;
    if (job.status == scored_spr_status::scored) { ++metrics.scored; ++metrics.succeeded; }
    else if (job.status == scored_spr_status::exhausted) { ++metrics.exhausted; ++metrics.succeeded; }
    else if (job.status == scored_spr_status::failed) {
      ++metrics.failed;
      if (earliest == count || job.id < jobs[earliest].id) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err, errc::unsupported, 0, "scored-SPR batch cancelled");
  return true;
}
}  // namespace ogi_phylo
