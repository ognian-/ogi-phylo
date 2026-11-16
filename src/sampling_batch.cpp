#include <ogi_phylo/sampling.hpp>
#include <ogi/owned_aligned_region.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/sampling_export.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/spr_merge.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <ogi_phylo/retained_spr.hpp>
#include <ogi_phylo/radius_spr.hpp>
#include <ogi_phylo/radius_spr_descent.hpp>
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/radius_spr_prefix.hpp>
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/anchored_retained.hpp>
#include "radius_spr_internal.hpp"
#include "scored_spr_internal.hpp"
#include "fitch_verify_internal.hpp"
#include "fitch_generate_internal.hpp"
#include "rs_chart_execution_internal.hpp"
#include "rs_spr_execution_internal.hpp"
#include "rs_local_spr_execution_internal.hpp"
#include "radius_spr_optimizer_internal.hpp"

#include <ogi/coro/task_scope.hpp>
#include <ogi/thread_pool.hpp>

namespace ogi_phylo {
namespace {
struct job_traits : ogi::planned_io_trait {
  static constexpr ogi::error_kind error_mode = ogi::error_kind::fail_fast;
};
using scope_type = ogi::task_scope<job_traits>;
using pool_type = ogi::thread_pool<>;
ogi::task<void,job_traits> run_rs_chart_tile(rs_chart_execution_detail::job* job) {
  job->run();co_return;
}
ogi::task<void,job_traits> run_rs_spr_tile(rs_spr_execution_detail::job* job) {
  job->run();co_return;
}
ogi::task<void,job_traits> run_rs_local_spr_tile(rs_local_spr_execution_detail::job* job) {
  job->run();co_return;
}
uint64_t add(uint64_t a, uint64_t b) noexcept {
  return b > __UINT64_MAX__ - a ? __UINT64_MAX__ : a + b;
}
bool overlap(const void* left, uint64_t bytes, const void* right, uint64_t other) noexcept {
  if (!bytes || !other) return false;
  const auto a = reinterpret_cast<uintptr_t>(left), b = reinterpret_cast<uintptr_t>(right);
  return a <= b ? b - a < bytes : a - b < other;
}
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
struct runtime_plan {
  ogi::thread_pool_options pool_options{};
  ogi::frame_class_options frame_class{};
  ogi::frame_domain_options frame_options{};
  ogi::resource_requirements pool{}, frames{}, scope{};
  uint64_t pool_payload{}, frame_payload{}, scope_payload{};
};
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
struct stage_observer {
  const memory_budget& memory;
  sampling_stage_metrics& result;
  uint64_t current, allocations, copies;
  stage_observer(const memory_budget& budget, sampling_stage_metrics& out) noexcept
      : memory{budget}, result{out}, current{budget.current()},
        allocations{budget.allocation_count()}, copies{budget.tracked_copy_bytes()} {}
  ~stage_observer() {
    result = {memory.current() >= current ? memory.current() - current : 0,
              memory.allocation_count() - allocations, memory.tracked_copy_bytes() - copies};
  }
};
ogi::task<void, job_traits> run_job(const tree_sampler* sampler, uint64_t seed,
                                   sampling_job* job) {
  job->status = sampling_job_status::running;
  if (co_await ogi::cancel_point{}) { job->status = sampling_job_status::cancelled; co_return; }
  if (job->mode == sampling_output_mode::owned) {
    if (!sampler->sample(seed, job->id, *job->output, job->options, job->sampling, job->problem)) {
      job->status = sampling_job_status::failed; co_return;
    }
    if (co_await ogi::cancel_point{}) { job->status = sampling_job_status::cancelled; co_return; }
    if (!sampler->verify(*job->output, job->options, job->problem, &job->validation)) {
      job->status = sampling_job_status::failed; co_return;
    }
    if (job->consume) {
      if (co_await ogi::cancel_point{}) { job->status = sampling_job_status::cancelled; co_return; }
      if (!consume_sample(*job->output, job->consumer, job->problem)) {
        job->status = sampling_job_status::failed; co_return;
      }
    }
  } else {
    {
      stage_observer observed{*job->options.memory, job->view_stage};
      if (!sampler->sample_view(seed, job->id, *job->view, job->options, job->sampling, job->problem)) {
        job->status = sampling_job_status::failed; co_return;
      }
      if (co_await ogi::cancel_point{}) { job->status = sampling_job_status::cancelled; co_return; }
      if (!sampler->verify_view(*job->view, job->options, job->problem, &job->projection_validation)) {
        job->status = sampling_job_status::failed; co_return;
      }
      job->validation = job->projection_validation;
      if (job->mode == sampling_output_mode::source_view) {
        if (co_await ogi::cancel_point{}) { job->status = sampling_job_status::cancelled; co_return; }
        if (!consume_sample(*job->view, job->consumer, job->problem)) {
          job->status = sampling_job_status::failed; co_return;
        }
      }
    }
    if (job->mode == sampling_output_mode::view_materialized) {
      if (co_await ogi::cancel_point{}) { job->status = sampling_job_status::cancelled; co_return; }
      stage_observer observed{*job->options.memory, job->materialization_stage};
      if (!sampler->materialize_view(*job->view, *job->output, job->options,
                                      job->materialization, job->problem)) {
        job->status = sampling_job_status::failed; co_return;
      }
      if (co_await ogi::cancel_point{}) { job->status = sampling_job_status::cancelled; co_return; }
      if (!sampler->verify(*job->output, job->options, job->problem, &job->validation)) {
        job->status = sampling_job_status::failed; co_return;
      }
      if (co_await ogi::cancel_point{}) { job->status = sampling_job_status::cancelled; co_return; }
      if (!consume_sample(*job->output, job->consumer, job->problem)) {
        job->status = sampling_job_status::failed; co_return;
      }
    }
  }
  job->status = sampling_job_status::succeeded;
}
ogi::task<void, job_traits> run_export(uint64_t seed, const char* prefix,
                                      sampling_export_job* job) {
  job->status = sampling_job_status::running;
  if (co_await ogi::cancel_point{}) { job->status = sampling_job_status::cancelled; co_return; }
  auto& memory = *job->sample->options.memory;
  const auto allocations = memory.allocation_count(), copies = memory.tracked_copy_bytes();
  const bool success = save_sample_pair(*job->sample, seed, prefix, job->problem, job->metrics);
  job->allocation_delta = memory.allocation_count() - allocations;
  job->copy_delta = memory.tracked_copy_bytes() - copies;
  // A pair that completed remains successful even if cancellation arrived
  // while its synchronous writers were running. Never fabricate rollback.
  job->status = success ? sampling_job_status::succeeded : sampling_job_status::failed;
}
ogi::task<void, job_traits> run_spr_job(const sampling_spr_options* options,
                                      sampling_spr_job* job) {
  if (co_await ogi::cancel_point{}) { job->status = sampling_job_status::cancelled; co_return; }
  // A bounded synchronous kernel owns all its mutable state. Cancellation
  // after it starts does not invent rollback or discard completed snapshots.
  (void)run_sample_spr(*options, *job);
}
ogi::task<void, job_traits> run_spr_merge_job(const spr_merge_options* options,
                                            spr_merge_job* job) {
  if (co_await ogi::cancel_point{}) { job->status = sampling_job_status::cancelled; co_return; }
  (void)run_prepare_spr_merge(*options, *job);
}
ogi::task<void, job_traits> run_working_fitch_job(working_fitch_job* job) {
  if (co_await ogi::cancel_point{}) { job->status=sampling_job_status::cancelled;co_return; }
  (void)ogi_phylo::run_working_fitch(*job);
}
ogi::task<void, job_traits> run_working_fitch_prepare_job(working_fitch_job* job,tree_fitch* verifier) {
  if (co_await ogi::cancel_point{}) { job->status=sampling_job_status::cancelled; co_return; }
  (void)working_fitch_detail::prepare_output(*job,*verifier);
}
ogi::task<void, job_traits> run_working_fitch_source_job(working_fitch_job* job,tree_fitch* owner) {
  if (co_await ogi::cancel_point{}) { job->status=sampling_job_status::cancelled; co_return; }
  (void)working_fitch_detail::prepare_source(*job,*owner);
}
ogi::task<void, job_traits> run_fitch_generation_lane(fitch_generate_detail::prepared* plan,
    size_t index,fitch_generate_lane* lane,ogi::stop_token token) {
  if (co_await ogi::cancel_point{}) { lane->status=fitch_job_status::cancelled; co_return; }
  (void)fitch_generate_detail::run_lane(*plan,index,*lane,token);
}
ogi::task<void, job_traits> run_fitch_verification_lane(fitch_verify_detail::prepared* plan,
    size_t index,fitch_verify_lane* lane,ogi::stop_token token) {
  if (co_await ogi::cancel_point{}) { lane->status=fitch_job_status::cancelled; co_return; }
  (void)fitch_verify_detail::run_lane(*plan,index,*lane,token);
}
ogi::task<void, job_traits> run_retained_spr_job(retained_spr_job* job,ogi::stop_token token) {
  if(co_await ogi::cancel_point{}){job->status=sampling_job_status::cancelled;co_return;}
  (void)ogi_phylo::run_retained_spr(*job,token);
}
ogi::task<void, job_traits> run_radius_spr_job(radius_spr_job* job, ogi::stop_token token) {
  if (co_await ogi::cancel_point{}) {
    job->status = sampling_job_status::cancelled; job->report.cancelled = true; co_return;
  }
  (void)ogi_phylo::run_radius_spr(*job, token);
}
ogi::task<void, job_traits> run_radius_spr_descent_job(radius_spr_descent_job* job, ogi::stop_token token) {
  if (co_await ogi::cancel_point{}) {
    job->status = sampling_job_status::cancelled; job->report.cancelled = true; co_return;
  }
  (void)ogi_phylo::run_radius_spr_descent(*job, token);
}
ogi::task<void, job_traits> run_radius_spr_collect_job(radius_spr_collect_job* job, ogi::stop_token token) {
  if (co_await ogi::cancel_point{}) {
    job->status = sampling_job_status::cancelled; job->report.cancelled = true; co_return;
  }
  (void)ogi_phylo::run_radius_spr_collect(*job, token);
}
ogi::task<void, job_traits> run_radius_spr_parallel_job(radius_spr_parallel_job* job,
    size_t lane,const working_fitch_detail::scan_index::query_lane* binding,ogi::stop_token token,
    uint64_t candidate_base=0,bool retained=false) {
  if (co_await ogi::cancel_point{}) {
    job->lanes[lane].status = sampling_job_status::cancelled;
    job->lanes[lane].report.cancelled = true; co_return;
  }
  (void)radius_spr_collect_detail::score_parallel_lane(*job,lane,token,binding,candidate_base,retained);
}
ogi::task<void, job_traits> run_radius_spr_walk_job(radius_spr_walk_job* job, ogi::stop_token token) {
  if (co_await ogi::cancel_point{}) {
    job->status = sampling_job_status::cancelled; job->report.cancelled = true; co_return;
  }
  (void)ogi_phylo::run_radius_spr_walk(*job, token);
}
ogi::task<void,job_traits> run_optimizer_source_job(radius_spr_optimizer_detail::source_job* job,ogi::stop_token token) {
  if(co_await ogi::cancel_point{}){
    job->cancelled=true;job->problem={errc::unsupported,job->begin,"productive SPR source job cancelled before execution"};co_return;
  }
  job->okay=radius_spr_optimizer_detail::run_source_job(*job,token);
}
ogi::task<void,job_traits> run_scored_spr_job(scored_spr_job* job,ogi::stop_token token) {
  if(co_await ogi::cancel_point{}){job->status=scored_spr_status::cancelled;
    job->problem={errc::unsupported,job->id,"scored-SPR candidate cancelled before generation"};co_return;}
  job->status=scored_spr_status::running;(void)score_spr_candidate(*job,job->problem,token);
}
ogi::task<void,job_traits> run_index_preparation_lane(working_fitch_detail::scan_index* index,
    working_fitch_detail::scan_index::preparation_lane* lane,ogi::stop_token token) {
  if(co_await ogi::cancel_point{}){
    lane->problem={errc::unsupported,lane->begin,"scan Fitch preparation task cancelled"};co_return;
  }
  (void)index->prepare_range(*lane,lane->problem,token);
}
ogi::task<void, job_traits> run_merge_preparation_job(merge_preparation_job* job, ogi::stop_token token) {
  job->status = merge_preparation_status::running;
  if (co_await ogi::cancel_point{}) {
    job->status = merge_preparation_status::cancelled; job->report.cancelled = true; co_return;
  }
  const auto prepared = job->kind == merge_preparation_kind::anchored_tree
    ? job->output->initialize_fragment(*job->source, job->options, job->report, job->problem, token)
    : job->kind == merge_preparation_kind::subdag_donor
    ? job->output->initialize_subdag_donor(*job->source,job->options,job->report,job->problem,token)
    : job->kind == merge_preparation_kind::selected_dag && job->borrowed_donor
    ? job->output->initialize_subdag(*job->borrowed_donor,job->source_edge,job->options,job->report,job->problem,token)
    : job->kind == merge_preparation_kind::selected_dag
    ? job->output->initialize_subdag(*job->source,job->source_edge,job->options,job->report,job->problem,token)
    : job->output->initialize(*job->source, job->options, job->scope, job->report, job->problem, token);
  if (prepared)
    job->status = merge_preparation_status::succeeded;
  else job->status = job->report.cancelled ? merge_preparation_status::cancelled : merge_preparation_status::failed;
}
ogi::task<void, job_traits> run_anchored_retained_job(anchored_retained_job* job,ogi::stop_token token) {
  if(co_await ogi::cancel_point{}){job->status=sampling_job_status::cancelled;co_return;}
  (void)ogi_phylo::run_anchored_retained(*job,token);
}
ogi::task<void, job_traits> run_anchored_extraction_job(anchored_extraction_job* job,ogi::stop_token token) {
  if (co_await ogi::cancel_point{}) { job->status = anchored_job_status::cancelled; co_return; }
  (void)ogi_phylo::run_anchored_extraction(*job,token);
}
void account_budget(const memory_budget& memory, sampling_batch_metrics& metrics) noexcept {
  metrics.owned_live_bytes = add(metrics.owned_live_bytes, memory.current());
  metrics.owned_peak_upper_bound_bytes = add(metrics.owned_peak_upper_bound_bytes, memory.peak());
  metrics.scratch_peak_upper_bound_bytes = add(metrics.scratch_peak_upper_bound_bytes, memory.scratch_peak());
  metrics.allocation_count = add(metrics.allocation_count, memory.allocation_count());
  metrics.tracked_copy_bytes = add(metrics.tracked_copy_bytes, memory.tracked_copy_bytes());
}
void account_graph(const graph& value, sampling_batch_metrics& metrics) noexcept {
  metrics.planned_bytes = add(metrics.planned_bytes, value.pool.metrics.planned_bytes);
  metrics.reserved_bytes = add(metrics.reserved_bytes, value.pool.metrics.reserved_bytes);
  metrics.metadata_bytes = add(metrics.metadata_bytes, value.pool.metrics.metadata_bytes);
  metrics.index_bytes = add(metrics.index_bytes, value.genome_storage.index_bytes());
  metrics.virtual_bytes = add(metrics.virtual_bytes, value.pool.metrics.virtual_bytes);
}
void account_view(const sampled_tree_view& value, sampling_batch_metrics& metrics) noexcept {
  const auto geometry = value.pool_metrics();
  metrics.planned_bytes = add(metrics.planned_bytes, geometry.planned_bytes);
  metrics.reserved_bytes = add(metrics.reserved_bytes, geometry.reserved_bytes);
  metrics.metadata_bytes = add(metrics.metadata_bytes, geometry.metadata_bytes);
  metrics.virtual_bytes = add(metrics.virtual_bytes, geometry.virtual_bytes);
}
bool fitch_verification_admission(const graph& source,const graph& candidate,
    const sampling_batch_options& options,const fitch_verify_lane* lanes,size_t count,
    uint64_t& admission,error& err) noexcept {
  admission=options.memory->current();
  if ((source.memory!=options.memory && !checked_add(admission,source.memory->current(),admission)) ||
      (candidate.memory!=options.memory && candidate.memory!=source.memory &&
       !checked_add(admission,candidate.memory->current(),admission)))
    return fail(err,errc::overflow,0,"parallel Fitch CURRENT admission overflows");
  for (size_t i=0;i<count;++i) if (!checked_add(admission,lanes[i].memory->limit(),admission))
    return fail(err,errc::overflow,i,"parallel Fitch lane LIMIT admission overflows");
  return admission<=options.aggregate_owned_bytes ||
    fail(err,errc::resource_limit,0,"parallel Fitch aggregate admission exceeded");
}
bool check_fitch_verification(const tree_fitch& owner, const graph& candidate,
    const load_options& requested, fitch_verify_lane* lanes, size_t count,
    const sampling_batch_options& options, const sampling_fitch_verification_metrics& output,
    const error& external, uint64_t& admission, bool& error_safe, error& err) noexcept {
  error_safe=false;
  if (!lanes || !count || count>64 || reinterpret_cast<uintptr_t>(lanes)%alignof(fitch_verify_lane))
    return fail(err,errc::invalid_graph,0,"parallel Fitch verification needs 1..64 lane records");
  const uint64_t span=uint64_t(count)*sizeof(fitch_verify_lane);
  if (span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(lanes))
    return fail(err,errc::overflow,0,"parallel Fitch lane span overflows");
  const void* known[]{&owner,&candidate,lanes,&output,&external,options.memory};
  const uint64_t sizes[]{sizeof(owner),sizeof(candidate),span,sizeof(output),sizeof(external),sizeof(memory_budget)};
  for (size_t i=0;i<6;++i) for (size_t j=0;j<i;++j)
    if (overlap(known[i],sizes[i],known[j],sizes[j]))
      return fail(err,errc::invalid_graph,0,"parallel Fitch input/output roles overlap");
  for (size_t i=0;i<count;++i) {
    const auto* memory=lanes[i].memory;
    if (!memory || reinterpret_cast<uintptr_t>(memory)%alignof(memory_budget))
      return fail(err,errc::invalid_graph,i,"parallel Fitch lane budget is invalid");
    for (size_t k=0;k<6;++k) if (overlap(memory,sizeof(memory_budget),known[k],sizes[k]))
      return fail(err,errc::invalid_graph,i,"parallel Fitch lane budget overlaps records or controller");
    for (size_t j=0;j<i;++j) if (overlap(memory,sizeof(memory_budget),lanes[j].memory,sizeof(memory_budget)))
      return fail(err,errc::invalid_graph,i,"parallel Fitch lanes share a budget");
  }
  const auto* source=owner.source();
  if (source) {
    if (reinterpret_cast<uintptr_t>(source)%alignof(graph))
      return fail(err,errc::invalid_graph,0,"parallel Fitch source is misaligned");
    for (size_t k=0;k<6;++k) if (!(k==1 && source==&candidate) && overlap(source,sizeof(graph),known[k],sizes[k]))
      return fail(err,errc::invalid_graph,0,"parallel Fitch source overlaps caller roles");
    for (size_t i=0;i<count;++i) if (overlap(source,sizeof(graph),lanes[i].memory,sizeof(memory_budget)))
      return fail(err,errc::invalid_graph,i,"parallel Fitch source overlaps lane budget");
  }
  const memory_budget* borrowed[]{source?source->memory:nullptr,candidate.memory};
  for (const auto* memory:borrowed) if (memory) {
    if (reinterpret_cast<uintptr_t>(memory)%alignof(memory_budget))
      return fail(err,errc::invalid_graph,0,"parallel Fitch borrowed budget is misaligned");
    for (size_t k=0;k<6;++k) if (!(k==5 && memory==options.memory) && overlap(memory,sizeof(memory_budget),known[k],sizes[k]))
      return fail(err,errc::invalid_graph,0,"parallel Fitch borrowed budget overlaps caller records");
    if (source && overlap(memory,sizeof(memory_budget),source,sizeof(graph)))
      return fail(err,errc::invalid_graph,0,"parallel Fitch source budget overlaps its graph");
    for (size_t i=0;i<count;++i) if (overlap(memory,sizeof(memory_budget),lanes[i].memory,sizeof(memory_budget)))
      return fail(err,errc::invalid_graph,i,"parallel Fitch scratch overlaps a borrowed budget");
  }
  if (borrowed[0] && borrowed[1] && borrowed[0]!=borrowed[1] &&
      overlap(borrowed[0],sizeof(memory_budget),borrowed[1],sizeof(memory_budget)))
    return fail(err,errc::invalid_graph,0,"parallel Fitch borrowed budgets partially overlap");
  error_safe=true;
  if (!source || !source->finalized || !source->memory || !candidate.finalized || !candidate.memory ||
      requested.memory!=options.memory || source->memory==options.memory)
    return fail(err,errc::invalid_graph,0,"parallel Fitch needs frozen graphs and its executor controller");
  for (size_t i=0;i<count;++i) {
    if (lanes[i].status!=fitch_job_status::pending || lanes[i].memory->current() || !lanes[i].memory->limit())
      return fail(err,errc::invalid_graph,i,"parallel Fitch needs pending lanes and empty positive scratch budgets");
  }
  return fitch_verification_admission(*source,candidate,options,lanes,count,admission,err);
}
bool add_fitch_projection(fitch_projection_metrics& a,const fitch_projection_metrics& b,error& err) noexcept {
  uint64_t* left[]{&a.cells,&a.point_lookups,&a.cursor_initializations,&a.cursor_advances,&a.cursor_entries,
    &a.cursor_capacity,&a.cursor_workspace_bytes,&a.event_comparisons,&a.reference_fill_cells,&a.reference_fill_bytes,
    &a.sparse_overrides,&a.reference_template_bytes,&a.tile_projection_ns,&a.genome.branch_visits,&a.genome.leaf_visits,
    &a.genome.shared_subtrees_skipped,&a.genome.shared_entries_skipped};
  const uint64_t right[]{b.cells,b.point_lookups,b.cursor_initializations,b.cursor_advances,b.cursor_entries,
    b.cursor_capacity,b.cursor_workspace_bytes,b.event_comparisons,b.reference_fill_cells,b.reference_fill_bytes,
    b.sparse_overrides,b.reference_template_bytes,b.tile_projection_ns,b.genome.branch_visits,b.genome.leaf_visits,
    b.genome.shared_subtrees_skipped,b.genome.shared_entries_skipped};
  for (size_t i=0;i<sizeof(right)/sizeof(*right);++i) if (!checked_add(*left[i],right[i],*left[i]))
    return fail(err,errc::overflow,0,"parallel Fitch projection observations overflow");
  if (b.cursor_record_bytes>a.cursor_record_bytes) a.cursor_record_bytes=b.cursor_record_bytes;
  return true;
}
bool add_fitch_lane(fitch_validation_metrics& a,const fitch_validation_metrics& b,error& err) noexcept {
  uint64_t* left[]{&a.tiles,&a.node_site_cells,&a.edge_site_cells,&a.workspace_bytes,
    &a.genome.branch_visits,&a.genome.leaf_visits,&a.genome.shared_subtrees_skipped,&a.genome.shared_entries_skipped};
  const uint64_t right[]{b.tiles,b.node_site_cells,b.edge_site_cells,b.workspace_bytes,
    b.genome.branch_visits,b.genome.leaf_visits,b.genome.shared_subtrees_skipped,b.genome.shared_entries_skipped};
  for (size_t i=0;i<sizeof(right)/sizeof(*right);++i) if (!checked_add(*left[i],right[i],*left[i]))
    return fail(err,errc::overflow,0,"parallel Fitch lane observations overflow");
  return add_fitch_projection(a.leaf_projection,b.leaf_projection,err) &&
    add_fitch_projection(a.candidate_projection,b.candidate_projection,err);
}
bool fitch_generation_admission(const graph& source,memory_budget& output,
    const sampling_batch_options& options,const fitch_generate_lane* lanes,size_t count,
    uint64_t& admission,error& err) noexcept {
  admission=options.memory->current();
  if ((source.memory!=options.memory && !checked_add(admission,source.memory->current(),admission)) ||
      !checked_add(admission,output.limit(),admission))
    return fail(err,errc::overflow,0,"parallel Fitch generation owner admission overflows");
  for (size_t i=0;i<count;++i) if (!checked_add(admission,lanes[i].memory->limit(),admission))
    return fail(err,errc::overflow,i,"parallel Fitch generation lane admission overflows");
  return admission<=options.aggregate_owned_bytes ||
    fail(err,errc::resource_limit,0,"parallel Fitch generation aggregate admission exceeded");
}
bool check_fitch_generation(const tree_fitch& owner,const graph& output,const load_options& requested,
    fitch_generate_lane* lanes,size_t count,const sampling_batch_options& options,
    const sampling_fitch_generation_metrics& report,const error& external,
    uint64_t& admission,bool& error_safe,error& err) noexcept {
  error_safe=false;
  if (!lanes || !count || count>64 || reinterpret_cast<uintptr_t>(lanes)%alignof(fitch_generate_lane) ||
      !requested.memory || reinterpret_cast<uintptr_t>(requested.memory)%alignof(memory_budget))
    return fail(err,errc::invalid_graph,0,"parallel generation needs lanes and an OUTPUT owner");
  const uint64_t span=count*sizeof(*lanes);
  if (span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(lanes))
    return fail(err,errc::overflow,0,"parallel generation lane span overflows");
  const void* known[]{&owner,&output,lanes,&report,&external,options.memory,requested.memory};
  const uint64_t sizes[]{sizeof(owner),sizeof(output),span,sizeof(report),sizeof(external),sizeof(memory_budget),sizeof(memory_budget)};
  for (size_t i=0;i<7;++i) for (size_t j=0;j<i;++j)
    if (!(i==6 && j==5 && known[i]==known[j]) && overlap(known[i],sizes[i],known[j],sizes[j]))
      return fail(err,errc::invalid_graph,0,"parallel generation input/output roles overlap");
  for (size_t i=0;i<count;++i) {
    const auto* memory=lanes[i].memory;
    if (!memory || reinterpret_cast<uintptr_t>(memory)%alignof(memory_budget))
      return fail(err,errc::invalid_graph,i,"parallel generation lane budget is invalid");
    for (size_t j=0;j<7;++j) if (overlap(memory,sizeof(memory_budget),known[j],sizes[j]))
      return fail(err,errc::invalid_graph,i,"parallel generation lane overlaps caller roles");
    for (size_t j=0;j<i;++j) if (overlap(memory,sizeof(memory_budget),lanes[j].memory,sizeof(memory_budget)))
      return fail(err,errc::invalid_graph,i,"parallel generation lanes share a budget");
  }
  const auto* source=owner.source();
  if (source) {
    if (reinterpret_cast<uintptr_t>(source)%alignof(graph))
      return fail(err,errc::invalid_graph,0,"parallel generation source is misaligned");
    for (size_t j=0;j<7;++j) if (overlap(source,sizeof(graph),known[j],sizes[j]))
      return fail(err,errc::invalid_graph,0,"parallel generation source overlaps caller roles");
    for (size_t i=0;i<count;++i) if (overlap(source,sizeof(graph),lanes[i].memory,sizeof(memory_budget)))
      return fail(err,errc::invalid_graph,i,"parallel generation source overlaps lane memory");
  }
  if (source && source->memory) {
    auto* memory=source->memory;
    if (reinterpret_cast<uintptr_t>(memory)%alignof(memory_budget))
      return fail(err,errc::invalid_graph,0,"parallel generation source budget is misaligned");
    for (size_t j=0;j<7;++j) if (!((j==5 || j==6) && memory==known[j]) &&
        overlap(memory,sizeof(memory_budget),known[j],sizes[j]))
      return fail(err,errc::invalid_graph,0,"parallel generation source budget overlaps caller roles");
    if (overlap(memory,sizeof(memory_budget),source,sizeof(graph)))
      return fail(err,errc::invalid_graph,0,"parallel generation source budget overlaps graph");
    for (size_t i=0;i<count;++i) if (overlap(memory,sizeof(memory_budget),lanes[i].memory,sizeof(memory_budget)))
      return fail(err,errc::invalid_graph,i,"parallel generation lane overlaps source budget");
  }
  error_safe=true;
  if (!source || !source->finalized || !source->memory || source->memory==options.memory ||
      requested.memory==options.memory || requested.memory==source->memory)
    return fail(err,errc::invalid_graph,0,"parallel generation needs distinct SOURCE, CTRL and OUTPUT budgets");
  if (output.memory || output.finalized || output.nodes.size() || output.edges.size())
    return fail(err,errc::invalid_graph,0,"parallel generation needs a fresh output graph");
  if (!requested.memory->limit()) return fail(err,errc::resource_limit,0,"parallel generation OUTPUT limit must be positive");
  for (size_t i=0;i<count;++i) if (lanes[i].status!=fitch_job_status::pending ||
      lanes[i].memory->current() || !lanes[i].memory->limit())
    return fail(err,errc::invalid_graph,i,"parallel generation needs pending empty positive lane budgets");
  return fitch_generation_admission(*source,*requested.memory,options,lanes,count,admission,err);
}
bool add_fitch_generation_lane(fitch_metrics& a,const fitch_metrics& b,error& err) noexcept {
  uint64_t* left[]{&a.tiles,&a.node_site_cells,&a.edge_site_cells,&a.leaf_lookups,&a.workspace_bytes,&a.count_ns,
    &a.score,&a.ua_score,&a.genome.branch_visits,&a.genome.leaf_visits,&a.genome.shared_subtrees_skipped,
    &a.genome.shared_entries_skipped,&a.journal.capacity,&a.journal.workspace_bytes,&a.journal.entries};
  const uint64_t right[]{b.tiles,b.node_site_cells,b.edge_site_cells,b.leaf_lookups,b.workspace_bytes,b.count_ns,
    b.score,b.ua_score,b.genome.branch_visits,b.genome.leaf_visits,b.genome.shared_subtrees_skipped,
    b.genome.shared_entries_skipped,b.journal.capacity,b.journal.workspace_bytes,b.journal.entries};
  for (size_t i=0;i<sizeof(right)/sizeof(*right);++i) if (!checked_add(*left[i],right[i],*left[i]))
    return fail(err,errc::overflow,0,"parallel generation observations overflow");
  if (b.dp_passes>a.dp_passes) a.dp_passes=b.dp_passes;
  if (b.journal.record_bytes>a.journal.record_bytes) a.journal.record_bytes=b.journal.record_bytes;
  return add_fitch_projection(a.leaf_projection,b.leaf_projection,err);
}
bool check_preparation_budget(const tree_sampler& sampler,
                               const sampling_batch_options& options, error& err) noexcept {
  const auto* prepared = sampler.preparation_memory();
  if (!prepared) return true;
  const auto* source = sampler.source();
  // Admission/accounting already counts these unique budgets. A third plan
  // owner or a worker-private output budget is deliberately not supported.
  return (source && prepared &&
          (prepared == options.memory || prepared == source->memory)) ||
    fail(err, errc::invalid_graph, 0,
         "minimum-mutation plan budget must be the source or batch controller budget");
}
bool check_jobs(const tree_sampler& sampler, sampling_job* jobs, size_t count,
                  const sampling_batch_options& options, uint64_t extra,
                  uint64_t& admission, error& err) noexcept {
  const auto* source = sampler.source(); uint64_t span{};
  if (!source || !source->finalized || !source->memory || !options.memory || !jobs || !count ||
      reinterpret_cast<uintptr_t>(jobs) % alignof(sampling_job))
    return fail(err, errc::invalid_graph, 0, "invalid sampling batch source or jobs");
  if (!check_preparation_budget(sampler, options, err)) return false;
  if (!checked_mul(count, sizeof(sampling_job), span) || span > __SIZE_MAX__ ||
      span > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(jobs))
    return fail(err, errc::overflow, 0, "sampling work-record span overflow");
  admission = options.memory->current();
  if (!checked_add(admission, extra, admission) ||
      (source->memory != options.memory && !checked_add(admission, source->memory->current(), admission)))
    return fail(err, errc::overflow, 0, "sampling aggregate budget overflow");
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    const bool view = job.mode != sampling_output_mode::owned;
    const bool output = job.mode != sampling_output_mode::source_view;
    if ((job.mode != sampling_output_mode::owned && job.mode != sampling_output_mode::source_view &&
         job.mode != sampling_output_mode::view_materialized) ||
        (job.output && reinterpret_cast<uintptr_t>(job.output) % alignof(graph)) ||
        (job.view && (reinterpret_cast<uintptr_t>(job.view) % alignof(sampled_tree_view) ||
          static_cast<const void*>(job.view) == static_cast<const void*>(source) ||
          static_cast<const void*>(job.view) == static_cast<const void*>(job.output))) ||
        (output ? !job.output : job.output != nullptr) || job.output == source || !job.options.memory ||
        job.options.memory == options.memory || job.options.memory == source->memory ||
        job.options.memory->current() ||
        (output && (job.output->memory || job.output->finalized || job.output->nodes.size() || job.output->edges.size())) ||
        (view ? (!job.view || job.view->memory() || job.view->usable()) : job.view != nullptr) ||
        job.status != sampling_job_status::pending)
      return fail(err, errc::invalid_graph, i, "sampling jobs need fresh independent outputs and budgets");
    for (size_t j = 0; j < i; ++j)
      if ((job.output && jobs[j].output == job.output) || (job.view && jobs[j].view == job.view) ||
          jobs[j].options.memory == job.options.memory)
        return fail(err, errc::invalid_graph, i, "sampling jobs cannot share output or budget");
    if (!checked_add(admission, job.options.memory->limit(), admission))
      return fail(err, errc::overflow, i, "sampling aggregate budget overflow");
  }
  return admission <= options.aggregate_owned_bytes ||
    fail(err, errc::resource_limit, 0, "sampling aggregate owned-memory admission exceeded");
}
bool check_exports(const tree_sampler& sampler, const char* prefix,
                     const sampling_export_job* jobs, size_t count,
                     const sampling_batch_options& options, uint64_t& admission,
                     error& err) noexcept {
  const auto* source = sampler.source(); uint64_t span{};
  if (!source || !source->finalized || !source->memory || !options.memory ||
      !prefix || !*prefix || !jobs || !count ||
      reinterpret_cast<uintptr_t>(jobs) % alignof(sampling_export_job))
    return fail(err, errc::invalid_graph, 0, "invalid sampling export source, path or records");
  if (!check_preparation_budget(sampler, options, err)) return false;
  if (!checked_mul(count, sizeof(sampling_export_job), span) || span > __SIZE_MAX__ ||
      span > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(jobs))
    return fail(err, errc::overflow, 0, "sampling export-record span overflow");
  if (overlap(jobs, span, source, sizeof(graph)) ||
      overlap(jobs, span, options.memory, sizeof(memory_budget)) ||
      overlap(jobs, span, source->memory, sizeof(memory_budget)))
    return fail(err, errc::invalid_graph, 0, "sampling export records overlap source or controller owners");
  admission = options.memory->current();
  if (source->memory != options.memory &&
      !checked_add(admission, source->memory->current(), admission))
    return fail(err, errc::overflow, 0, "sampling export aggregate budget overflow");
  for (size_t i = 0; i < count; ++i) {
    const auto* sample = jobs[i].sample;
    if (!sample || reinterpret_cast<uintptr_t>(sample) % alignof(sampling_job) ||
        overlap(jobs, span, sample, sizeof(sampling_job)) ||
        sample->status != sampling_job_status::succeeded || jobs[i].status != sampling_job_status::pending ||
        !sample->options.memory || sample->options.memory == options.memory ||
        sample->options.memory == source->memory)
      return fail(err, errc::invalid_graph, i, "export needs successful independently budgeted samples");
    if (sampler.minimum_policy() && sample->mode != sampling_output_mode::owned)
      return fail(err, errc::unsupported, i, "minimum-mutation sampling does not support source views");
    if (overlap(jobs, span, sample->options.memory, sizeof(memory_budget)) ||
        (sample->output && overlap(jobs, span, sample->output, sizeof(graph))) ||
        (sample->view && overlap(jobs, span, sample->view, sizeof(sampled_tree_view))))
      return fail(err, errc::invalid_graph, i, "sampling export records overlap private sample owners");
    if (sample->mode == sampling_output_mode::source_view) {
      if (sample->output || !sample->view || !sample->view->usable() ||
          sample->view->source() != source || sample->view->memory() != sample->options.memory)
        return fail(err, errc::invalid_graph, i, "export source view does not match frozen source");
    } else if ((sample->mode != sampling_output_mode::owned &&
                sample->mode != sampling_output_mode::view_materialized) ||
               !sample->output || !sample->output->finalized || sample->output == source ||
               sample->output->memory != sample->options.memory) {
      return fail(err, errc::invalid_graph, i, "export needs a finalized owned sample");
    }
    for (size_t j = 0; j < i; ++j)
      if (jobs[j].sample == sample || jobs[j].sample->id == sample->id ||
          jobs[j].sample->options.memory == sample->options.memory)
        return fail(err, errc::invalid_graph, i, "export jobs cannot share identity or budget");
    if (!checked_add(admission, sample->options.memory->limit(), admission))
      return fail(err, errc::overflow, i, "sampling export aggregate quota overflow");
  }
  return admission <= options.aggregate_owned_bytes ||
    fail(err, errc::resource_limit, 0, "sampling export aggregate owned-memory admission exceeded");
}
bool check_spr_jobs(const tree_sampler& sampler, const sampling_spr_options& requested,
                    const sampling_spr_job* jobs, size_t count,
                    const sampling_batch_options& options, uint64_t& admission,
                    error& err) noexcept {
  const auto* source = sampler.source(); uint64_t span{};
  if (!source || !source->finalized || !source->memory || !options.memory ||
      requested.moves > 64 || !requested.attempts || !count || !jobs ||
      reinterpret_cast<uintptr_t>(jobs) % alignof(sampling_spr_job))
    return fail(err, errc::invalid_graph, 0, "invalid sampled SPR source, options or records");
  if (!check_preparation_budget(sampler, options, err)) return false;
  if (!checked_mul(count, sizeof(sampling_spr_job), span) || span > __SIZE_MAX__ ||
      span > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(jobs))
    return fail(err, errc::overflow, 0, "sampled SPR record span overflow");
  auto owner_overlap = [&](const void* address, uint64_t bytes) noexcept {
    return overlap(address, bytes, source, sizeof(graph)) ||
      overlap(address, bytes, options.memory, sizeof(memory_budget)) ||
      overlap(address, bytes, source->memory, sizeof(memory_budget)) ||
      overlap(address, bytes, &sampler, sizeof(tree_sampler)) ||
      overlap(address, bytes, &requested, sizeof(sampling_spr_options)) ||
      overlap(address, bytes, &options, sizeof(sampling_batch_options));
  };
  if (owner_overlap(jobs, span))
    return fail(err, errc::invalid_graph, 0, "sampled SPR records overlap source/controller");
  admission = options.memory->current();
  if (source->memory != options.memory && !checked_add(admission, source->memory->current(), admission))
    return fail(err, errc::overflow, 0, "sampled SPR aggregate budget overflow");
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; const auto* sample = job.sample;
    if (!sample || reinterpret_cast<uintptr_t>(sample) % alignof(sampling_job) ||
        overlap(jobs, span, sample, sizeof(sampling_job)) ||
        sample->status != sampling_job_status::succeeded || job.status != sampling_job_status::pending ||
        !sample->options.memory || sample->options.memory == options.memory || sample->options.memory == source->memory ||
        !job.snapshot || reinterpret_cast<uintptr_t>(job.snapshot) % alignof(graph) ||
        owner_overlap(job.snapshot, sizeof(graph)) || overlap(jobs, span, job.snapshot, sizeof(graph)))
      return fail(err, errc::invalid_graph, i, "sampled SPR needs independent successful samples and fresh snapshot owners");
    if (sampler.minimum_policy() && sample->mode != sampling_output_mode::owned)
      return fail(err, errc::unsupported, i, "minimum-mutation sampling does not support source views");
    uint64_t move_span{};
    if (!checked_mul(job.move_capacity, sizeof(spr_result), move_span) || move_span > __SIZE_MAX__ ||
        (move_span && move_span > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(job.moves)))
      return fail(err, errc::overflow, i, "sampled SPR transcript capacity overflow");
    if (job.move_capacity < requested.moves ||
        (move_span && (!job.moves || reinterpret_cast<uintptr_t>(job.moves) % alignof(spr_result))) ||
        owner_overlap(job.moves, move_span) || overlap(jobs, span, job.moves, move_span) ||
        overlap(job.moves, move_span, job.snapshot, sizeof(graph)))
      return fail(err, errc::invalid_graph, i, "sampled SPR needs distinct bounded transcript storage");
    auto sample_overlap = [&](const void* address, uint64_t bytes, const sampling_job& other) noexcept {
      return overlap(address, bytes, &other, sizeof(sampling_job)) ||
        overlap(address, bytes, other.options.memory, sizeof(memory_budget)) ||
        (other.output && overlap(address, bytes, other.output, sizeof(graph))) ||
        (other.view && overlap(address, bytes, other.view, sizeof(sampled_tree_view)));
    };
    if (sample_overlap(jobs, span, *sample) || sample_overlap(job.snapshot, sizeof(graph), *sample) ||
        sample_overlap(job.moves, move_span, *sample) || job.snapshot->memory || job.snapshot->finalized ||
        job.snapshot->nodes.size() || job.snapshot->edges.size())
      return fail(err, errc::invalid_graph, i, "sampled SPR outputs/transcripts overlap borrowed owners or are not fresh");
    if (sample->mode == sampling_output_mode::source_view) {
      if (sample->output || !sample->view || !sample->view->usable() ||
          sample->view->source() != source || sample->view->memory() != sample->options.memory)
        return fail(err, errc::invalid_graph, i, "sampled SPR view does not match the frozen source");
    } else if ((sample->mode != sampling_output_mode::owned && sample->mode != sampling_output_mode::view_materialized) ||
               !sample->output || !sample->output->finalized || sample->output == source ||
               sample->output->memory != sample->options.memory) {
      return fail(err, errc::invalid_graph, i, "sampled SPR needs a finalized owned sample");
    }
    for (size_t j = 0; j < i; ++j) {
      const auto& other = jobs[j]; const auto other_span = uint64_t(other.move_capacity) * sizeof(spr_result);
      if (other.sample == sample || other.sample->id == sample->id ||
          other.sample->options.memory == sample->options.memory ||
          overlap(job.snapshot, sizeof(graph), other.snapshot, sizeof(graph)) ||
          overlap(job.moves, move_span, other.moves, other_span) ||
          overlap(job.moves, move_span, other.snapshot, sizeof(graph)) ||
          overlap(other.moves, other_span, job.snapshot, sizeof(graph)) ||
          sample_overlap(job.snapshot, sizeof(graph), *other.sample) ||
          sample_overlap(job.moves, move_span, *other.sample) ||
          sample_overlap(other.snapshot, sizeof(graph), *sample) ||
          sample_overlap(other.moves, other_span, *sample))
        return fail(err, errc::invalid_graph, i, "sampled SPR jobs share identity, budget or writable storage");
    }
    if (!checked_add(admission, sample->options.memory->limit(), admission))
      return fail(err, errc::overflow, i, "sampled SPR aggregate quota overflow");
  }
  return admission <= options.aggregate_owned_bytes ||
    fail(err, errc::resource_limit, 0, "sampled SPR aggregate admission exceeded");
}
bool check_spr_merge_jobs(const tree_sampler& sampler, const spr_merge_options& requested,
                          const spr_merge_job* jobs, size_t count,
                          const sampling_batch_options& options, uint64_t& admission,
                          error& err) noexcept {
  const auto* source = sampler.source(); uint64_t span{};
  if (!source || !source->finalized || !source->memory || !options.memory || !jobs || !count ||
      requested.spr.moves > 64 || !requested.spr.attempts ||
      (requested.mode != spr_merge_mode::direct && requested.mode != spr_merge_mode::snapshot) ||
      reinterpret_cast<uintptr_t>(jobs) % alignof(spr_merge_job))
    return fail(err, errc::invalid_graph, 0, "invalid retained SPR source, mode or records");
  if (sampler.minimum_policy())
    return fail(err, errc::unsupported, 0, "minimum-mutation sampling does not support retained source views");
  if (!check_preparation_budget(sampler, options, err)) return false;
  if (!checked_mul(count, sizeof(spr_merge_job), span) || span > __SIZE_MAX__ ||
      span > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(jobs))
    return fail(err, errc::overflow, 0, "retained SPR record span overflow");
  auto common_overlap = [&](const void* address, uint64_t bytes) noexcept {
    return overlap(address, bytes, source, sizeof(graph)) ||
      overlap(address, bytes, source->memory, sizeof(memory_budget)) ||
      overlap(address, bytes, options.memory, sizeof(memory_budget)) ||
      overlap(address, bytes, &sampler, sizeof(tree_sampler)) ||
      overlap(address, bytes, &requested, sizeof(spr_merge_options)) ||
      overlap(address, bytes, &options, sizeof(sampling_batch_options));
  };
  if (common_overlap(jobs, span))
    return fail(err, errc::invalid_graph, 0, "retained SPR records overlap controller/source");
  admission = options.memory->current();
  if (source->memory != options.memory && !checked_add(admission, source->memory->current(), admission))
    return fail(err, errc::overflow, 0, "retained SPR aggregate overflow");
  // Validate every record before looking across records. Freshness is an
  // explicit owner condition, not simply !usable() after a failed attempt.
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i]; const auto* sample = job.sample;
    if (!sample || reinterpret_cast<uintptr_t>(sample) % alignof(sampling_job) ||
        common_overlap(sample, sizeof(sampling_job)) || overlap(jobs, span, sample, sizeof(sampling_job)) ||
        sample->status != sampling_job_status::succeeded || job.status != sampling_job_status::pending ||
        !sample->options.memory || sample->options.memory == options.memory || sample->options.memory == source->memory ||
        !job.working || reinterpret_cast<uintptr_t>(job.working) % alignof(working_tree) ||
        (requested.mode == spr_merge_mode::direct ? job.projection != nullptr :
          (!job.projection || reinterpret_cast<uintptr_t>(job.projection) % alignof(graph))))
      return fail(err, errc::invalid_graph, i, "retained SPR needs independent samples and fresh owners");
    if (sample->mode != sampling_output_mode::source_view || sample->output ||
        !sample->view || !sample->view->usable() || sample->view->source() != source ||
        sample->view->memory() != sample->options.memory)
      return fail(err, errc::invalid_graph, i, "retained SPR view does not match source");
    uint64_t move_span{};
    if (!checked_mul(job.move_capacity, sizeof(spr_result), move_span) || move_span > __SIZE_MAX__ ||
        (move_span && move_span > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(job.moves)))
      return fail(err, errc::overflow, i, "retained SPR transcript capacity overflow");
    if (job.move_capacity < requested.spr.moves ||
        (move_span && (!job.moves || reinterpret_cast<uintptr_t>(job.moves) % alignof(spr_result))))
      return fail(err, errc::invalid_graph, i, "retained SPR needs bounded transcript storage");
    if (!checked_add(admission, sample->options.memory->limit(), admission))
      return fail(err, errc::overflow, i, "retained SPR aggregate quota overflow");
  }
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    const uint64_t move_span = uint64_t(job.move_capacity) * sizeof(spr_result);
    const void* writable[]{job.working, job.projection, job.moves};
    const uint64_t sizes[]{sizeof(working_tree), job.projection ? sizeof(graph) : 0, move_span};
    for (size_t a = 0; a < 3; ++a) {
      if (common_overlap(writable[a], sizes[a]) || overlap(writable[a], sizes[a], jobs, span))
        return fail(err, errc::invalid_graph, i, "retained SPR storage overlaps controller/source/records");
      for (size_t b = 0; b < a; ++b)
        if (overlap(writable[a], sizes[a], writable[b], sizes[b]))
          return fail(err, errc::invalid_graph, i, "retained SPR writable owners overlap");
    }
    for (size_t j = 0; j < count; ++j) {
      const auto& other = jobs[j]; const auto& sample = *other.sample;
      if (i != j && (job.sample == other.sample || job.sample->id == sample.id ||
          job.sample->options.memory == sample.options.memory))
        return fail(err, errc::invalid_graph, i, "retained SPR jobs share identity or budget");
      auto sample_overlap = [&](const void* address, uint64_t bytes) noexcept {
        return overlap(address, bytes, &sample, sizeof(sampling_job)) ||
          overlap(address, bytes, sample.options.memory, sizeof(memory_budget)) ||
          (sample.output && overlap(address, bytes, sample.output, sizeof(graph))) ||
          (sample.view && overlap(address, bytes, sample.view, sizeof(sampled_tree_view)));
      };
      if (sample_overlap(jobs, span))
        return fail(err, errc::invalid_graph, i, "retained SPR records overlap borrowed sample");
      for (size_t a = 0; a < 3; ++a) {
        if (sample_overlap(writable[a], sizes[a]))
          return fail(err, errc::invalid_graph, i, "retained SPR storage overlaps borrowed sample");
        if (i != j && (overlap(writable[a], sizes[a], other.working, sizeof(working_tree)) ||
            (other.projection && overlap(writable[a], sizes[a], other.projection, sizeof(graph))) ||
            overlap(writable[a], sizes[a], other.moves, uint64_t(other.move_capacity) * sizeof(spr_result))))
          return fail(err, errc::invalid_graph, i, "retained SPR jobs share writable storage");
      }
    }
  }
  // Only dereference mutable-owner objects after every known alias/span was
  // rejected. In particular a caller cannot disguise a borrowed sample record
  // or a transcript region as a fresh working_tree/graph object.
  for (size_t i = 0; i < count; ++i) {
    const auto& job = jobs[i];
    if (job.working->memory() || job.working->usable() ||
        (job.projection && (job.projection->memory || job.projection->finalized ||
          job.projection->nodes.size() || job.projection->edges.size())))
      return fail(err, errc::invalid_graph, i, "retained SPR owners are not fresh");
  }
  return admission <= options.aggregate_owned_bytes ||
    fail(err, errc::resource_limit, 0, "retained SPR aggregate admission exceeded");
}
bool check_working_fitch_jobs(const working_fitch_job* jobs,size_t count,
                               const sampling_batch_options& options,uint64_t& admission,error& err) noexcept {
  uint64_t span{};
  if(!jobs||!count||!options.memory||reinterpret_cast<uintptr_t>(jobs)%alignof(working_fitch_job))
    return fail(err,errc::invalid_graph,0,"invalid working Fitch records or controller");
  if(!checked_mul(count,sizeof(working_fitch_job),span)||span>__SIZE_MAX__||
      span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(jobs))
    return fail(err,errc::overflow,0,"working Fitch record span overflow");
  if(overlap(jobs,span,options.memory,sizeof(memory_budget)))
    return fail(err,errc::invalid_graph,0,"working Fitch records overlap controller");
  // Reject all known record/owner aliases before querying mutable graph
  // freshness or retained-working accessors.
  for(size_t i=0;i<count;++i) {
    const auto& j=jobs[i];
    if(!j.input||reinterpret_cast<uintptr_t>(j.input)%alignof(working_tree)||!j.memory||
        reinterpret_cast<uintptr_t>(j.memory)%alignof(memory_budget)||
        j.options.memory!=j.memory||j.memory==options.memory||j.status!=sampling_job_status::pending||
        !j.algorithm.tile_sites||!j.options.workers||j.options.workers>256||
        (j.mode!=working_fitch_mode::direct&&j.mode!=working_fitch_mode::snapshot&&j.mode!=working_fitch_mode::compact_snapshot)||
        (j.leaf_access!=working_fitch_leaf_access::point&&j.leaf_access!=working_fitch_leaf_access::stream)||
        (j.mode!=working_fitch_mode::direct&&j.leaf_access!=working_fitch_leaf_access::point)||
        (j.mode==working_fitch_mode::direct?(j.projection||j.output):(!j.projection||!j.output||
          reinterpret_cast<uintptr_t>(j.projection)%alignof(graph)||reinterpret_cast<uintptr_t>(j.output)%alignof(graph))))
      return fail(err,errc::invalid_graph,i,"working Fitch needs pending independently owned queries");
    const void* values[]{j.input,j.memory,j.projection,j.output};
    const uint64_t sizes[]{sizeof(working_tree),sizeof(memory_budget),j.projection?sizeof(graph):0,j.output?sizeof(graph):0};
    for(size_t a=0;a<4;++a) {
      if(overlap(values[a],sizes[a],jobs,span)||overlap(values[a],sizes[a],options.memory,sizeof(memory_budget)))
        return fail(err,errc::invalid_graph,i,"working Fitch owners overlap records or controller");
      for(size_t k=0;k<count;++k) {
        const auto& other=jobs[k];
        const void* other_values[]{other.input,other.memory,other.projection,other.output};
        const uint64_t other_sizes[]{sizeof(working_tree),sizeof(memory_budget),other.projection?sizeof(graph):0,other.output?sizeof(graph):0};
        for(size_t b=0;b<4;++b)if((i!=k||a!=b)&&overlap(values[a],sizes[a],other_values[b],other_sizes[b]))
          return fail(err,errc::invalid_graph,i,"working Fitch jobs share or overlap owners");
      }
    }
    for(size_t k=0;k<i;++k)if(j.id==jobs[k].id)
      return fail(err,errc::invalid_graph,i,"working Fitch logical identities repeat");
  }
  for(size_t i=0;i<count;++i) {
    const auto* source=jobs[i].input->source();
    if(!jobs[i].input->usable()||!source||!source->finalized||!source->memory||!jobs[i].input->memory())
      return fail(err,errc::invalid_graph,i,"working Fitch input is not usable");
  }
  admission=options.memory->current();
  for(size_t i=0;i<count;++i) {
    const auto& j=jobs[i];const auto* source=j.input->source();auto* working=j.input->memory();
    if(!j.input->usable()||!source||!source->finalized||!source->memory||!working||
        j.memory==source->memory||j.memory==working||working==source->memory||working==options.memory)
      return fail(err,errc::invalid_graph,i,"working Fitch input lacks exclusive private owners");
    if(j.input->live_node_count()>j.options.max_nodes||j.input->live_edge_count()>j.options.max_edges)
      return fail(err,errc::resource_limit,i,"working Fitch input exceeds explicit graph limits");
    const void* borrowed[]{source,source->memory,working};
    const uint64_t borrowed_sizes[]{sizeof(graph),sizeof(memory_budget),sizeof(memory_budget)};
    for(size_t a=0;a<3;++a) {
      if(overlap(jobs,span,borrowed[a],borrowed_sizes[a]))
        return fail(err,errc::invalid_graph,i,"working Fitch records overlap borrowed owners");
      for(size_t k=0;k<count;++k) {
        const auto& other=jobs[k];
        const void* outputs[]{other.input,other.memory,other.projection,other.output};
        const uint64_t sizes[]{sizeof(working_tree),sizeof(memory_budget),other.projection?sizeof(graph):0,other.output?sizeof(graph):0};
        for(size_t b=0;b<4;++b)if(overlap(borrowed[a],borrowed_sizes[a],outputs[b],sizes[b]))
          return fail(err,errc::invalid_graph,i,"working Fitch query overlaps borrowed owners");
        if(working==other.input->source()->memory||
            (k<i&&working==other.input->memory()))
          return fail(err,errc::invalid_graph,i,"working Fitch inputs share private memory");
      }
    }
    bool first_source=source->memory!=options.memory;
    for(size_t k=0;k<i;++k)if(jobs[k].input->source()->memory==source->memory)first_source=false;
    if((first_source&&!checked_add(admission,source->memory->current(),admission))||
        !checked_add(admission,working->limit(),admission)||!checked_add(admission,j.memory->limit(),admission))
      return fail(err,errc::overflow,i,"working Fitch aggregate reservation overflow");
  }
  for(size_t i=0;i<count;++i) {
    const auto& j=jobs[i];
    if((j.projection&&(j.projection->memory||j.projection->finalized||j.projection->nodes.size()||j.projection->edges.size()))||
        (j.output&&(j.output->memory||j.output->finalized||j.output->nodes.size()||j.output->edges.size())))
      return fail(err,errc::invalid_graph,i,"working Fitch control owners are not fresh");
  }
  return admission<=options.aggregate_owned_bytes||
    fail(err,errc::resource_limit,0,"working Fitch aggregate reservation exceeded");
}
bool check_retained_spr_jobs(const retained_spr_job* jobs,size_t count,
                             const sampling_batch_options& options,uint64_t& admission,error& err) noexcept {
  uint64_t span{};
  if(!jobs||!count||!options.memory||reinterpret_cast<uintptr_t>(jobs)%alignof(retained_spr_job))
    return fail(err,errc::invalid_graph,0,"invalid retained SPR records or controller");
  if(!checked_mul(count,sizeof(retained_spr_job),span)||span>__SIZE_MAX__||
      span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(jobs))
    return fail(err,errc::overflow,0,"retained SPR record span overflow");
  if(overlap(jobs,span,options.memory,sizeof(memory_budget)))
    return fail(err,errc::invalid_graph,0,"retained SPR records overlap controller");
  // Reject known aliases before dereferencing any retained mutable owner.
  for(size_t i=0;i<count;++i) {
    const auto& j=jobs[i];uint64_t trial_span{};
    if(!j.working||reinterpret_cast<uintptr_t>(j.working)%alignof(working_tree)||!j.memory||
        reinterpret_cast<uintptr_t>(j.memory)%alignof(memory_budget)||j.options.memory!=j.memory||
        j.memory==options.memory||j.status!=sampling_job_status::pending||!j.algorithm.tile_sites||
        !j.options.workers||j.options.workers>256||!j.operation.trials||j.operation.trials>64||!j.operation.attempts||
        (j.operation.rng_start!=retained_spr_rng_start::keyed&&j.operation.rng_start!=retained_spr_rng_start::continued)||
        !j.trials||reinterpret_cast<uintptr_t>(j.trials)%alignof(retained_spr_trial)||
        j.trial_capacity<j.operation.trials||
        (j.mode!=retained_spr_mode::direct&&j.mode!=retained_spr_mode::snapshot&&j.mode!=retained_spr_mode::compact_snapshot)||
        (j.leaf_access!=working_fitch_leaf_access::point&&j.leaf_access!=working_fitch_leaf_access::stream)||
        (j.mode!=retained_spr_mode::direct&&j.leaf_access!=working_fitch_leaf_access::point))
      return fail(err,errc::invalid_graph,i,"retained SPR needs pending bounded private trajectories");
    if(!checked_mul(j.trial_capacity,sizeof(retained_spr_trial),trial_span)||trial_span>__SIZE_MAX__||
        trial_span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(j.trials))
      return fail(err,errc::overflow,i,"retained SPR trial span overflow");
    const void* values[]{j.working,j.memory,j.trials};
    const uint64_t sizes[]{sizeof(working_tree),sizeof(memory_budget),trial_span};
    for(size_t a=0;a<3;++a) {
      if(overlap(values[a],sizes[a],jobs,span)||overlap(values[a],sizes[a],options.memory,sizeof(memory_budget)))
        return fail(err,errc::invalid_graph,i,"retained SPR owners overlap records/controller");
      for(size_t k=0;k<count;++k) {
        const auto& other=jobs[k];uint64_t other_span{};
        if(!checked_mul(other.trial_capacity,sizeof(retained_spr_trial),other_span)||other_span>__SIZE_MAX__)
          return fail(err,errc::overflow,k,"retained SPR trial span overflow");
        const void* other_values[]{other.working,other.memory,other.trials};
        const uint64_t other_sizes[]{sizeof(working_tree),sizeof(memory_budget),other_span};
        for(size_t b=0;b<3;++b)if((i!=k||a!=b)&&overlap(values[a],sizes[a],other_values[b],other_sizes[b]))
          return fail(err,errc::invalid_graph,i,"retained SPR jobs share or overlap writable owners");
      }
    }
    for(size_t k=0;k<i;++k)if(j.id==jobs[k].id)
      return fail(err,errc::invalid_graph,i,"retained SPR logical identities repeat");
  }
  for(size_t i=0;i<count;++i) {
    const auto& j=jobs[i];
    if(!j.working->usable()||j.working->trial_pending()||!j.working->source()||
        !j.working->source()->finalized||!j.working->source()->memory||!j.working->memory())
      return fail(err,errc::invalid_graph,i,"retained SPR input is unusable or already pending");
  }
  admission=options.memory->current();
  for(size_t i=0;i<count;++i) {
    const auto& j=jobs[i];const auto* source=j.working->source();auto* working=j.working->memory();
    if(j.memory==source->memory||j.memory==working||working==source->memory||working==options.memory)
      return fail(err,errc::invalid_graph,i,"retained SPR input lacks exclusive private budgets");
    if(j.working->live_node_count()>j.options.max_nodes||j.working->live_edge_count()>j.options.max_edges)
      return fail(err,errc::resource_limit,i,"retained SPR input exceeds graph limits");
    const void* borrowed[]{source,source->memory,working};
    const uint64_t borrowed_sizes[]{sizeof(graph),sizeof(memory_budget),sizeof(memory_budget)};
    for(size_t a=0;a<3;++a) {
      if(overlap(jobs,span,borrowed[a],borrowed_sizes[a])||
          overlap(options.memory,sizeof(memory_budget),borrowed[a],borrowed_sizes[a]))
        return fail(err,errc::invalid_graph,i,"retained SPR controller/records overlap input owners");
      for(size_t k=0;k<count;++k) {
        const auto& other=jobs[k];
        const void* writable[]{other.working,other.memory,other.trials};
        const uint64_t sizes[]{sizeof(working_tree),sizeof(memory_budget),uint64_t(other.trial_capacity)*sizeof(retained_spr_trial)};
        for(size_t b=0;b<3;++b)if(overlap(borrowed[a],borrowed_sizes[a],writable[b],sizes[b]))
          return fail(err,errc::invalid_graph,i,"retained SPR writable storage overlaps input owners");
        if(working==other.working->source()->memory||(k<i&&working==other.working->memory()))
          return fail(err,errc::invalid_graph,i,"retained SPR inputs share private memory");
      }
    }
    bool first_source=true;
    for(size_t k=0;k<i;++k)if(jobs[k].working->source()->memory==source->memory)first_source=false;
    if((first_source&&!checked_add(admission,source->memory->current(),admission))||
        !checked_add(admission,working->limit(),admission)||!checked_add(admission,j.memory->limit(),admission))
      return fail(err,errc::overflow,i,"retained SPR aggregate reservation overflow");
  }
  return admission<=options.aggregate_owned_bytes||
    fail(err,errc::resource_limit,0,"retained SPR aggregate reservation exceeded");
}
void account_owners(const tree_sampler& sampler, sampling_job* jobs, size_t count,
                     const sampling_batch_options& options, sampling_batch_metrics& metrics) noexcept {
  metrics.owned_live_bytes = metrics.owned_peak_upper_bound_bytes = metrics.scratch_peak_upper_bound_bytes = 0;
  metrics.allocation_count = metrics.tracked_copy_bytes = 0;
  account_budget(*options.memory, metrics);
  if (sampler.source()->memory != options.memory) account_budget(*sampler.source()->memory, metrics);
  for (size_t i = 0; i < count; ++i) account_budget(*jobs[i].options.memory, metrics);
}
}  // namespace

struct sampling_executor_impl {
  memory_budget& controller;
  sampling_batch_options options;
  size_t capacity;
  runtime_plan plan{};
  sampling_batch_metrics geometry{};
  ogi::owned_aligned_region pool_root{}, frame_root{}, scope_root{};
  ogi::frame_domain_ref domain{};
  alignas(pool_type) uint8_t pool_storage[sizeof(pool_type)]{};
  pool_type* pool{};
  bool ready{};
  sampling_executor_impl(memory_budget& memory, size_t count, const sampling_batch_options& requested) noexcept
      : controller{memory}, options{requested}, capacity{count} {}
  ~sampling_executor_impl() { if (pool) pool->~pool_type(); }
  bool prepare(error& err) noexcept {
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
};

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
bool sampling_executor::run_rs_chart_tiles(rs_chart_execution_detail::job* jobs,size_t count,
    rs_chart_execution_metrics& report,error& err) noexcept {
  if(!impl_||!impl_->ready||!jobs||!count||count>impl_->capacity||count>64)
    return fail(err,errc::invalid_graph,0,"RS chart executor is unprepared or lane capacity is exceeded");
  auto& s=*impl_;
  for(size_t i=0;i<count;++i){
    const auto* lane=jobs[i].input;
    if(!lane||!jobs[i].active||!jobs[i].peak||!lane->carrier||!lane->observed||!lane->grammar||
       !lane->count||lane->count>lane->stride||lane->status!=rs_chart_execution_detail::lane_status::pending)
      return fail(err,errc::invalid_graph,i,"RS chart lane is not a prepared private column span");
    for(size_t earlier=0;earlier<i;++earlier)if(jobs[earlier].input==lane)
      return fail(err,errc::invalid_graph,i,"RS chart lanes cannot share mutable scratch");
  }
  report.prepared=true;
  if(!report.workers_requested)report.workers_requested=s.options.workers;
  const auto used=count<s.options.workers?uint64_t(count):uint64_t(s.options.workers);
  if(used>report.workers_used)report.workers_used=used;
  report.runtime_stack_bytes=s.geometry.stack_bytes;
  if(!checked_add(sizeof(sampling_executor_impl)+16,s.geometry.control_bytes,report.runtime_control_bytes))
    return fail(err,errc::overflow,0,"RS chart executor ownership charge overflows");
  if(s.options.cancellation.stop_requested()){
    report.cancelled=true;return fail(err,errc::resource_limit,0,"RS chart executor cancelled before tile admission");
  }
  auto reservation=s.domain.try_reserve(count,size_t(s.options.maximum_frame_bytes));
  const auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
    s.scope_root.data(),s.plan.scope.backing_bytes,s.plan.scope.alignment);
  if(!reservation||!region)return fail(err,errc::resource_limit,0,"RS chart scope reservation failed");
  auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*s.pool},ogi::move(*reservation),count);
  if(!scope)return fail(err,errc::resource_limit,0,"RS chart scope preparation failed");
  error admission{};
  for(size_t i=0;i<count;++i){
    const auto accepted=scope->try_spawn([job=jobs+i](){return run_rs_chart_tile(job);});
    if(!accepted){admission={errc::resource_limit,i,"RS chart lane admission failed"};break;}
    if(!checked_add(report.submitted,1,report.submitted)){
      admission={errc::overflow,i,"RS chart submitted-lane counter overflows"};break;
    }
  }
  // No stop callback cancels accepted siblings. Every admitted synchronous
  // kernel completes its bounded tile before cancellation is observed again.
  scope->join();report.joined=true;
  const bool joined=checked_add(report.joins,1,report.joins);
  while(s.pool->drain_destroy(s.capacity)){}
  report.drained=true;const bool drained=checked_add(report.drains,1,report.drains);
  if(!joined||!drained)return fail(err,errc::overflow,0,"RS chart join/drain counter overflows");
  size_t earliest=count;
  for(size_t i=0;i<count;++i){
    const auto& lane=*jobs[i].input;
    if(lane.status==rs_chart_execution_detail::lane_status::succeeded){
      if(!checked_add(report.succeeded,1,report.succeeded))return fail(err,errc::overflow,i,"RS chart succeeded-lane counter overflows");
    }else if(lane.status==rs_chart_execution_detail::lane_status::failed){
      if(!checked_add(report.failed,1,report.failed))return fail(err,errc::overflow,i,"RS chart failed-lane counter overflows");
      if(earliest==count)earliest=i;
    }
  }
  if(earliest!=count){err=jobs[earliest].input->problem;return false;}
  if(admission.code!=errc::none){err=admission;return false;}
  if(s.options.cancellation.stop_requested())report.cancelled=true;
  return true;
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
bool sampling_executor::run_rs_spr_tiles(rs_spr_execution_detail::job* jobs,size_t count,
    rs_spr_execution_metrics& report,error& err) noexcept {
  if(!impl_||!impl_->ready||!jobs||!count||count>impl_->capacity||count>64)
    return fail(err,errc::invalid_graph,0,"RS SPR executor is unprepared or lane capacity is exceeded");
  auto& s=*impl_;
  for(size_t i=0;i<count;++i){
    const auto* lane=jobs[i].input;
    if(!lane||!jobs[i].active||!jobs[i].peak||!lane->plan||
       !lane->count||lane->count>lane->stride||lane->status!=rs_spr_execution_detail::lane_status::pending)
      return fail(err,errc::invalid_graph,i,"RS SPR lane is not a prepared private column span");
    for(size_t earlier=0;earlier<i;++earlier)if(jobs[earlier].input==lane)
      return fail(err,errc::invalid_graph,i,"RS SPR lanes cannot share mutable scratch");
  }
  report.prepared=true;
  if(!report.workers_requested)report.workers_requested=s.options.workers;
  report.runtime_stack_bytes=s.geometry.stack_bytes;
  if(!checked_add(sizeof(sampling_executor_impl)+16,s.geometry.control_bytes,report.runtime_control_bytes))
    return fail(err,errc::overflow,0,"RS SPR executor ownership charge overflows");
  if(s.options.cancellation.stop_requested()){
    report.cancelled=true;return fail(err,errc::resource_limit,0,"RS SPR executor cancelled before tile admission");
  }
  auto reservation=s.domain.try_reserve(count,size_t(s.options.maximum_frame_bytes));
  const auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
    s.scope_root.data(),s.plan.scope.backing_bytes,s.plan.scope.alignment);
  if(!reservation||!region)return fail(err,errc::resource_limit,0,"RS SPR scope reservation failed");
  auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*s.pool},ogi::move(*reservation),count);
  if(!scope)return fail(err,errc::resource_limit,0,"RS SPR scope preparation failed");
  error admission{};size_t accepted_count{};
  for(size_t i=0;i<count;++i){
    const auto accepted=scope->try_spawn([job=jobs+i](){return run_rs_spr_tile(job);});
    if(!accepted){admission={errc::resource_limit,i,"RS SPR lane admission failed"};break;}
    ++accepted_count;
    if(!checked_add(report.submitted,1,report.submitted)){
      admission={errc::overflow,i,"RS SPR submitted-lane counter overflows"};break;
    }
  }
  // No stop callback cancels accepted siblings. Every admitted synchronous
  // kernel completes its bounded tile before cancellation is observed again.
  scope->join();report.joined=true;
  const bool joined=checked_add(report.joins,1,report.joins);
  while(s.pool->drain_destroy(s.capacity)){}
  report.drained=true;const bool drained=checked_add(report.drains,1,report.drains);
  if(!joined||!drained)return fail(err,errc::overflow,0,"RS SPR join/drain counter overflows");
  if(accepted_count){
    if(!checked_add(report.parallel_tiles,1,report.parallel_tiles))
      return fail(err,errc::overflow,0,"RS SPR parallel-tile counter overflows");
    if(accepted_count>report.lanes_peak)report.lanes_peak=accepted_count;
    const auto used=accepted_count<s.options.workers?uint64_t(accepted_count):uint64_t(s.options.workers);
    if(used>report.workers_used)report.workers_used=used;
  }
  size_t earliest=count;
  for(size_t i=0;i<count;++i){
    const auto& lane=*jobs[i].input;
    if(lane.status==rs_spr_execution_detail::lane_status::succeeded){
      if(!checked_add(report.succeeded,1,report.succeeded))return fail(err,errc::overflow,i,"RS SPR succeeded-lane counter overflows");
    }else if(lane.status==rs_spr_execution_detail::lane_status::failed){
      if(!checked_add(report.failed,1,report.failed))return fail(err,errc::overflow,i,"RS SPR failed-lane counter overflows");
      if(earliest==count)earliest=i;
    }
  }
  if(admission.code!=errc::none){err=admission;return false;}
  if(earliest!=count){err=jobs[earliest].input->problem;return false;}
  if(s.options.cancellation.stop_requested())report.cancelled=true;
  return true;
}
bool sampling_executor::run_rs_local_spr_tiles(rs_local_spr_execution_detail::job* jobs,size_t count,
    rs_spr_execution_metrics& report,error& err) noexcept {
  if(!impl_||!impl_->ready||!jobs||!count||count>impl_->capacity||count>64)
    return fail(err,errc::invalid_graph,0,"RS local SPR executor is unprepared or lane capacity is exceeded");
  auto& s=*impl_;
  for(size_t i=0;i<count;++i){
    const auto* lane=jobs[i].input;
    if(!lane||!jobs[i].active||!jobs[i].peak||(bool(lane->plan)==bool(lane->batch))||
       !lane->count||lane->count>lane->stride||lane->status!=rs_local_spr_execution_detail::lane_status::pending)
      return fail(err,errc::invalid_graph,i,"RS local SPR lane is not a prepared private column span");
    for(size_t earlier=0;earlier<i;++earlier)if(jobs[earlier].input==lane)
      return fail(err,errc::invalid_graph,i,"RS local SPR lanes cannot share mutable scratch");
  }
  report.prepared=true;
  if(!report.workers_requested)report.workers_requested=s.options.workers;
  report.runtime_stack_bytes=s.geometry.stack_bytes;
  if(!checked_add(sizeof(sampling_executor_impl)+16,s.geometry.control_bytes,report.runtime_control_bytes))
    return fail(err,errc::overflow,0,"RS local SPR executor ownership charge overflows");
  if(s.options.cancellation.stop_requested()){
    report.cancelled=true;return fail(err,errc::resource_limit,0,"RS local SPR executor cancelled before tile admission");
  }
  auto reservation=s.domain.try_reserve(count,size_t(s.options.maximum_frame_bytes));
  const auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
    s.scope_root.data(),s.plan.scope.backing_bytes,s.plan.scope.alignment);
  if(!reservation||!region)return fail(err,errc::resource_limit,0,"RS local SPR scope reservation failed");
  auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*s.pool},ogi::move(*reservation),count);
  if(!scope)return fail(err,errc::resource_limit,0,"RS local SPR scope preparation failed");
  error admission{};size_t accepted_count{};
  for(size_t i=0;i<count;++i){
    const auto accepted=scope->try_spawn([job=jobs+i](){return run_rs_local_spr_tile(job);});
    if(!accepted){admission={errc::resource_limit,i,"RS local SPR lane admission failed"};break;}
    ++accepted_count;
    if(!checked_add(report.submitted,1,report.submitted)){
      admission={errc::overflow,i,"RS local SPR submitted-lane counter overflows"};break;
    }
  }
  // No stop callback cancels accepted siblings. Every admitted synchronous
  // kernel completes its bounded tile before cancellation is observed again.
  scope->join();report.joined=true;
  const bool joined=checked_add(report.joins,1,report.joins);
  while(s.pool->drain_destroy(s.capacity)){}
  report.drained=true;const bool drained=checked_add(report.drains,1,report.drains);
  if(!joined||!drained)return fail(err,errc::overflow,0,"RS local SPR join/drain counter overflows");
  if(accepted_count){
    if(!checked_add(report.parallel_tiles,1,report.parallel_tiles))
      return fail(err,errc::overflow,0,"RS local SPR parallel-tile counter overflows");
    if(accepted_count>report.lanes_peak)report.lanes_peak=accepted_count;
    const auto used=accepted_count<s.options.workers?uint64_t(accepted_count):uint64_t(s.options.workers);
    if(used>report.workers_used)report.workers_used=used;
  }
  size_t earliest=count;
  for(size_t i=0;i<count;++i){
    const auto& lane=*jobs[i].input;
    if(lane.status==rs_local_spr_execution_detail::lane_status::succeeded){
      if(!checked_add(report.succeeded,1,report.succeeded))return fail(err,errc::overflow,i,"RS local SPR succeeded-lane counter overflows");
    }else if(lane.status==rs_local_spr_execution_detail::lane_status::failed){
      if(!checked_add(report.failed,1,report.failed))return fail(err,errc::overflow,i,"RS local SPR failed-lane counter overflows");
      if(earliest==count)earliest=i;
    }
  }
  if(admission.code!=errc::none){err=admission;return false;}
  if(earliest!=count){err=jobs[earliest].input->problem;return false;}
  if(s.options.cancellation.stop_requested())report.cancelled=true;
  return true;
}

bool sampling_executor::run(const tree_sampler& sampler, uint64_t seed, sampling_job* jobs,
                             size_t count, sampling_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || !count || count > impl_->capacity)
    return fail(err, errc::invalid_graph, 0, "sampling executor unprepared or capacity exceeded");
  auto& s = *impl_; metrics = s.geometry;
  if (!check_jobs(sampler, jobs, count, s.options, 0, metrics.aggregate_reserved_bytes, err)) return false;
  auto reservation = s.domain.try_reserve(count, size_t(s.options.maximum_frame_bytes));
  const auto region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
      s.scope_root.data(), s.plan.scope.backing_bytes, s.plan.scope.alignment);
  if (!reservation || !region)
    return fail(err, errc::resource_limit, 0, "sampling reusable scope reservation failed");
  auto scope = scope_type::try_prepare(*region, ogi::executor_ref{*s.pool}, ogi::move(*reservation), count);
  if (!scope) return fail(err, errc::resource_limit, 0, "sampling task-scope preparation failed");
  const auto started = clock_ns(); error admission_problem{};
  {
    ogi::stop_callback cancel{s.options.cancellation, [owner = &*scope]() noexcept { (void)owner->request_cancel(); }};
    for (size_t i = 0; i < count; ++i) {
      jobs[i].sampling = {}; jobs[i].validation = {}; jobs[i].problem = {};
      jobs[i].consumer = {}; jobs[i].materialization = {}; jobs[i].projection_validation = {};
      jobs[i].view_stage = {}; jobs[i].materialization_stage = {};
      const auto submitted = scope->try_spawn([&sampler, seed, job = jobs + i]() { return run_job(&sampler, seed, job); });
      if (!submitted) {
        admission_problem = {errc::resource_limit, i, "sampling job admission failed or batch cancelled"};
        (void)scope->request_cancel(); break;
      }
      ++metrics.submitted;
    }
    scope->join();
  }
  // join observes ownership transfer, not necessarily destruction. Serialize
  // with worker destroy drains before reusing frame/output storage. The scope
  // destructor's records_lock then also fences completion callbacks (libogi's
  // callback performs its LAST state access before releasing that same lock).
  while (s.pool->drain_destroy(s.capacity)) {}
  metrics.batch_ns = clock_ns() - started;
  account_owners(sampler, jobs, count, s.options, metrics);
  account_graph(*sampler.source(), metrics);
  size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    if (job.output) account_graph(*job.output, metrics);
    if (job.view) account_view(*job.view, metrics);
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

bool sampling_executor::run_exports(const tree_sampler& sampler, uint64_t seed, const char* prefix,
                                     sampling_export_job* jobs, size_t count,
                                     sampling_export_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || !count || count > impl_->capacity)
    return fail(err, errc::invalid_graph, 0, "sampling export executor unprepared or capacity exceeded");
  auto& s = *impl_; metrics.workers_requested = s.options.workers;
  metrics.workers_used = count < s.options.workers ? uint32_t(count) : s.options.workers;
  if (!check_exports(sampler, prefix, jobs, count, s.options, metrics.aggregate_reserved_bytes, err)) return false;
  auto reservation = s.domain.try_reserve(count, size_t(s.options.maximum_frame_bytes));
  const auto region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
      s.scope_root.data(), s.plan.scope.backing_bytes, s.plan.scope.alignment);
  if (!reservation || !region)
    return fail(err, errc::resource_limit, 0, "sampling export reusable scope reservation failed");
  auto scope = scope_type::try_prepare(*region, ogi::executor_ref{*s.pool}, ogi::move(*reservation), count);
  if (!scope) return fail(err, errc::resource_limit, 0, "sampling export task-scope preparation failed");
  metrics.started = true;
  const auto started = clock_ns(); error admission_problem{};
  for (size_t i = 0; i < count; ++i) {
    const auto* sample = jobs[i].sample; jobs[i] = {.sample = sample};
  }
  {
    ogi::stop_callback cancel{s.options.cancellation, [owner = &*scope]() noexcept { (void)owner->request_cancel(); }};
    for (size_t i = 0; i < count; ++i) {
      const auto submitted = scope->try_spawn([seed, prefix, job = jobs + i]() { return run_export(seed, prefix, job); });
      if (!submitted) {
        admission_problem = {errc::resource_limit, i, "sampling export admission failed or batch cancelled"};
        (void)scope->request_cancel(); break;
      }
      ++metrics.submitted;
    }
    scope->join();
  }
  // Preserve the sampling phase's destruction/callback quiescence barrier:
  // drain deferred frames, then destroy this one-shot scope before reuse.
  while (s.pool->drain_destroy(s.capacity)) {}
  metrics.total_ns = clock_ns() - started;
  size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    if (job.status == sampling_job_status::pending) job.status = sampling_job_status::cancelled;
    if (job.status == sampling_job_status::succeeded) ++metrics.succeeded;
    else if (job.status == sampling_job_status::failed) {
      ++metrics.failed;
      if (earliest == count || job.sample->id < jobs[earliest].sample->id) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err, errc::unsupported, 0, "sampling export batch cancelled");
  return true;
}

bool sampling_executor::run_spr(const tree_sampler& sampler, const sampling_spr_options& requested,
                                sampling_spr_job* jobs, size_t count,
                                sampling_spr_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || !count || count > impl_->capacity)
    return fail(err, errc::invalid_graph, 0, "sampled SPR executor unprepared or capacity exceeded");
  auto& s = *impl_; metrics.workers_requested = s.options.workers;
  metrics.workers_used = count < s.options.workers ? uint32_t(count) : s.options.workers;
  if (!check_spr_jobs(sampler, requested, jobs, count, s.options, metrics.aggregate_reserved_bytes, err)) return false;
  auto reservation = s.domain.try_reserve(count, size_t(s.options.maximum_frame_bytes));
  const auto region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
      s.scope_root.data(), s.plan.scope.backing_bytes, s.plan.scope.alignment);
  if (!reservation || !region)
    return fail(err, errc::resource_limit, 0, "sampled SPR reusable scope reservation failed");
  auto scope = scope_type::try_prepare(*region, ogi::executor_ref{*s.pool}, ogi::move(*reservation), count);
  if (!scope) return fail(err, errc::resource_limit, 0, "sampled SPR task-scope preparation failed");
  metrics.started = true; const auto started = clock_ns(); error admission_problem{};
  for (size_t i = 0; i < count; ++i) {
    const auto* sample = jobs[i].sample; auto* snapshot = jobs[i].snapshot;
    auto* moves = jobs[i].moves; const auto capacity = jobs[i].move_capacity;
    jobs[i] = {.sample=sample, .snapshot=snapshot, .moves=moves, .move_capacity=capacity};
  }
  {
    ogi::stop_callback cancel{s.options.cancellation, [owner = &*scope]() noexcept { (void)owner->request_cancel(); }};
    for (size_t i = 0; i < count; ++i) {
      const auto submitted = scope->try_spawn([&requested, job = jobs + i]() { return run_spr_job(&requested, job); });
      if (!submitted) {
        admission_problem = {errc::resource_limit, i, "sampled SPR admission failed or cancelled"};
        (void)scope->request_cancel(); break;
      }
      ++metrics.submitted;
    }
    scope->join();
  }
  // Same C21 callback/destruction fence as sampling/export: scope destruction
  // takes the completion records lock before any subsequent root reuse.
  while (s.pool->drain_destroy(s.capacity)) {}
  metrics.total_ns = clock_ns() - started;
  size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    if (job.status == sampling_job_status::pending) job.status = sampling_job_status::cancelled;
    if (job.status == sampling_job_status::succeeded) ++metrics.succeeded;
    else if (job.status == sampling_job_status::failed) {
      ++metrics.failed;
      if (earliest == count || job.sample->id < jobs[earliest].sample->id) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err, errc::unsupported, 0, "sampled SPR batch cancelled");
  return true;
}

bool sampling_executor::run_spr_merge(const tree_sampler& sampler, const spr_merge_options& requested,
                                      spr_merge_job* jobs, size_t count,
                                      sampling_spr_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || !count || count > impl_->capacity)
    return fail(err, errc::invalid_graph, 0, "retained SPR executor unprepared or capacity exceeded");
  auto& s = *impl_; metrics.workers_requested = s.options.workers;
  metrics.workers_used = count < s.options.workers ? uint32_t(count) : s.options.workers;
  if (!check_spr_merge_jobs(sampler, requested, jobs, count, s.options, metrics.aggregate_reserved_bytes, err)) return false;
  auto reservation = s.domain.try_reserve(count, size_t(s.options.maximum_frame_bytes));
  const auto region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
      s.scope_root.data(), s.plan.scope.backing_bytes, s.plan.scope.alignment);
  if (!reservation || !region)
    return fail(err, errc::resource_limit, 0, "retained SPR scope reservation failed");
  auto scope = scope_type::try_prepare(*region, ogi::executor_ref{*s.pool}, ogi::move(*reservation), count);
  if (!scope) return fail(err, errc::resource_limit, 0, "retained SPR scope preparation failed");
  metrics.started = true; const auto started = clock_ns(); error admission_problem{};
  for (size_t i = 0; i < count; ++i) {
    const auto* sample = jobs[i].sample; auto* working = jobs[i].working;
    auto* projection = jobs[i].projection; auto* moves = jobs[i].moves;
    const auto capacity = jobs[i].move_capacity;
    jobs[i] = {.sample=sample, .working=working, .projection=projection, .moves=moves, .move_capacity=capacity};
  }
  {
    ogi::stop_callback cancel{s.options.cancellation, [owner = &*scope]() noexcept { (void)owner->request_cancel(); }};
    for (size_t i = 0; i < count; ++i) {
      const auto submitted = scope->try_spawn([&requested, job = jobs + i]() { return run_spr_merge_job(&requested, job); });
      if (!submitted) {
        admission_problem = {errc::resource_limit, i, "retained SPR admission failed or cancelled"};
        (void)scope->request_cancel(); break;
      }
      ++metrics.submitted;
    }
    scope->join();
  }
  // Deferred frame destruction and scope's completion-record lock fence all
  // callbacks before callers ingest or retire these retained private trees.
  while (s.pool->drain_destroy(s.capacity)) {}
  metrics.total_ns = clock_ns() - started;
  size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    if (job.status == sampling_job_status::pending) job.status = sampling_job_status::cancelled;
    if (job.status == sampling_job_status::succeeded) ++metrics.succeeded;
    else if (job.status == sampling_job_status::failed) {
      ++metrics.failed;
      if (earliest == count || job.sample->id < jobs[earliest].sample->id) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err, errc::unsupported, 0, "retained SPR batch cancelled");
  return true;
}

bool sampling_executor::run_fitch_verification(const tree_fitch& owner,const graph& candidate,
    const load_options& requested,const fitch_options& algorithm,fitch_verify_lane* lanes,size_t count,
    sampling_fitch_verification_metrics& metrics,error& err) noexcept {
  const auto copied=requested; const auto copied_algorithm=algorithm;
  if (!impl_ || !impl_->ready) return false;
  auto& s=*impl_; error problem{}; uint64_t admission{}; bool error_safe{};
  if (!check_fitch_verification(owner,candidate,copied,lanes,count,s.options,metrics,err,admission,error_safe,problem)) {
    if (error_safe) err=problem;
    return false;
  }
  if (count>s.capacity) return fail(err,errc::resource_limit,0,"parallel Fitch lane capacity exceeded");
  if (!copied.workers || copied.workers>256 || !copied_algorithm.tile_sites ||
      (copied_algorithm.genome_access!=fitch_genome_access::point && copied_algorithm.genome_access!=fitch_genome_access::stream &&
       copied_algorithm.genome_access!=fitch_genome_access::stream_events && copied_algorithm.genome_access!=fitch_genome_access::stream_bulk) ||
      (copied_algorithm.emission!=fitch_emission::two_pass && copied_algorithm.emission!=fitch_emission::transition_journal))
    return fail(err,errc::invalid_graph,0,"parallel Fitch verification policy is invalid");
  metrics={}; err={}; metrics.lanes=count; metrics.workers_requested=s.options.workers;
  metrics.aggregate_reserved_bytes=admission; metrics.source_current_bytes=owner.source()->memory->current();
  metrics.candidate_current_bytes=candidate.memory->current(); metrics.controller_current_bytes=s.controller.current();
  if (s.options.cancellation.stop_requested()) {
    metrics.cancelled=true; return fail(err,errc::unsupported,0,"parallel Fitch verification cancelled before preparation");
  }
  metrics.started=true; const auto started=clock_ns();
  fitch_verify_detail::prepared plan{s.controller};
  const auto finish=[&](bool succeeded) noexcept {
    plan.release(); metrics.completed=succeeded; metrics.total_ns=clock_ns()-started;
    metrics.validation.total_ns=metrics.total_ns;
    metrics.validation.policy_ns=metrics.total_ns>=metrics.validation.semantics_ns
      ? metrics.total_ns-metrics.validation.semantics_ns : 0;
    return succeeded;
  };
  for (size_t i=0;i<count;++i) { auto* memory=lanes[i].memory; lanes[i]={}; lanes[i].memory=memory; }
  auto phase=clock_ns();
  const bool prepared=fitch_verify_detail::prepare(owner,candidate,copied,copied_algorithm,plan,metrics.validation,err);
  metrics.prepare_ns=clock_ns()-phase; metrics.prepared=prepared;
  if (!prepared) return finish(false);
  // Shared sites remain live while lanes run: task admission observes that
  // additional CTRL CURRENT, even though no worker has entered yet.
  metrics.source_current_bytes=owner.source()->memory->current();
  metrics.candidate_current_bytes=candidate.memory->current(); metrics.controller_current_bytes=s.controller.current();
  if (!fitch_verification_admission(*owner.source(),candidate,s.options,lanes,count,
        metrics.aggregate_reserved_bytes,err)) return finish(false);
  if (s.options.cancellation.stop_requested()) {
    metrics.cancelled=true; fail(err,errc::unsupported,0,"parallel Fitch verification cancelled after preparation"); return finish(false);
  }
  const auto base=plan.tiles/count,remainder=plan.tiles%count; uint64_t first{};
  for (size_t i=0;i<count;++i) {
    lanes[i].first_tile=first; lanes[i].tile_count=base+uint64_t(i<remainder);
    first+=lanes[i].tile_count; if (lanes[i].tile_count) ++metrics.active_lanes;
  }
  metrics.workers_used=metrics.active_lanes<s.options.workers?uint32_t(metrics.active_lanes):s.options.workers;
  error admission_problem{}; phase=clock_ns();
  if (metrics.active_lanes) {
    auto reservation=s.domain.try_reserve(size_t(metrics.active_lanes),size_t(s.options.maximum_frame_bytes));
    const auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
      s.scope_root.data(),s.plan.scope.backing_bytes,s.plan.scope.alignment);
    if (!reservation || !region) {
      fail(err,errc::resource_limit,0,"parallel Fitch scope reservation failed"); return finish(false);
    }
    auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*s.pool},ogi::move(*reservation),size_t(metrics.active_lanes));
    if (!scope) { fail(err,errc::resource_limit,0,"parallel Fitch scope preparation failed"); return finish(false); }
    {
      ogi::stop_callback cancel{s.options.cancellation,[owner=&*scope]() noexcept {(void)owner->request_cancel();}};
      for (size_t i=0;i<count;++i) if (lanes[i].tile_count) {
        const auto submitted=scope->try_spawn([owner=&plan,i,lane=lanes+i,token=s.options.cancellation]() {
          return run_fitch_verification_lane(owner,i,lane,token);
        });
        if (!submitted) {
          admission_problem={errc::resource_limit,i,"parallel Fitch lane admission failed or cancelled"};
          (void)scope->request_cancel(); break;
        }
        ++metrics.submitted;
      }
      scope->join();
    }
    while (s.pool->drain_destroy(s.capacity)) {}
  }
  metrics.lane_ns=clock_ns()-phase; size_t earliest=count; error observation_problem{};
  for (size_t i=0;i<count;++i) if (lanes[i].tile_count) {
    auto& lane=lanes[i];
    if (lane.status==fitch_job_status::pending || lane.status==fitch_job_status::running) lane.status=fitch_job_status::cancelled;
    if (lane.status==fitch_job_status::succeeded) ++metrics.succeeded;
    else if (lane.status==fitch_job_status::failed) { ++metrics.failed; if (earliest==count) earliest=i; }
    else ++metrics.cancelled_lanes;
    if (observation_problem.code==errc::none) (void)add_fitch_lane(metrics.validation,lane.validation,observation_problem);
  }
  metrics.cancelled=metrics.cancelled_lanes!=0 || s.options.cancellation.stop_requested();
  if (earliest!=count) { err=lanes[earliest].problem; return finish(false); }
  if (observation_problem.code!=errc::none) { err=observation_problem; return finish(false); }
  if (admission_problem.code!=errc::none) { err=admission_problem; return finish(false); }
  if (metrics.cancelled) {
    fail(err,errc::unsupported,0,"parallel Fitch verification cancelled; no output verified"); return finish(false);
  }
  phase=clock_ns(); const bool checked=fitch_verify_detail::finish(plan,lanes,count,metrics.validation,err);
  metrics.finish_ns=clock_ns()-phase; return finish(checked);
}

bool sampling_executor::run_fitch_generation(const tree_fitch& owner,graph& output,
    const load_options& requested,const fitch_options& algorithm,fitch_generate_lane* lanes,size_t count,
    sampling_fitch_generation_metrics& metrics,error& err) noexcept {
  const auto copied=requested; const auto copied_algorithm=algorithm;
  if (!impl_ || !impl_->ready) return false;
  auto& s=*impl_; error problem{}; uint64_t admission{}; bool error_safe{};
  if (!check_fitch_generation(owner,output,copied,lanes,count,s.options,metrics,err,admission,error_safe,problem)) {
    if (error_safe) err=problem;
    return false;
  }
  if (count>s.capacity) return fail(err,errc::resource_limit,0,"parallel Fitch lane capacity exceeded");
  if (!copied.workers || copied.workers>256 || !copied_algorithm.tile_sites ||
      (copied_algorithm.genome_access!=fitch_genome_access::point && copied_algorithm.genome_access!=fitch_genome_access::stream &&
       copied_algorithm.genome_access!=fitch_genome_access::stream_events && copied_algorithm.genome_access!=fitch_genome_access::stream_bulk) ||
      copied_algorithm.emission!=fitch_emission::transition_journal)
    return fail(err,errc::invalid_graph,0,"parallel Fitch generation policy is invalid");
  metrics={}; err={}; metrics.lanes=count; metrics.workers_requested=s.options.workers;
  metrics.aggregate_reserved_bytes=admission; metrics.source_current_bytes=owner.source()->memory->current();
  metrics.output_limit_bytes=copied.memory->limit(); metrics.controller_current_bytes=s.controller.current();
  if (s.options.cancellation.stop_requested()) {
    metrics.cancelled=true; return fail(err,errc::unsupported,0,"parallel Fitch generation cancelled before preparation");
  }
  metrics.started=true; const auto started=clock_ns();
  fitch_generate_detail::prepared plan{s.controller};
  const auto finish=[&](bool succeeded) noexcept {
    plan.release(); metrics.completed=succeeded; metrics.total_ns=clock_ns()-started;
    metrics.generation.total_ns=metrics.total_ns;
    return succeeded;
  };
  for (size_t i=0;i<count;++i) { auto* memory=lanes[i].memory; lanes[i]={}; lanes[i].memory=memory; }
  auto phase=clock_ns();
  const bool prepared=fitch_generate_detail::prepare(owner,copied,copied_algorithm,count,plan,metrics.generation,err);
  metrics.prepare_ns=clock_ns()-phase; metrics.prepared=prepared;
  if (!prepared) return finish(false);
  // Shared sites remain live while lanes run: task admission observes that
  // additional CTRL CURRENT, even though no worker has entered yet.
  metrics.source_current_bytes=owner.source()->memory->current();
  metrics.output_limit_bytes=copied.memory->limit(); metrics.controller_current_bytes=s.controller.current();
  if (!fitch_generation_admission(*owner.source(),*copied.memory,s.options,lanes,count,
        metrics.aggregate_reserved_bytes,err)) return finish(false);
  if (s.options.cancellation.stop_requested()) {
    metrics.cancelled=true; fail(err,errc::unsupported,0,"parallel Fitch generation cancelled after preparation"); return finish(false);
  }
  for (size_t i=0;i<count;++i) {
    lanes[i].first_tile=plan.first_tiles[i]; lanes[i].tile_count=plan.tile_counts[i];
    if (lanes[i].tile_count) ++metrics.active_lanes;
  }
  metrics.workers_used=metrics.active_lanes<s.options.workers?uint32_t(metrics.active_lanes):s.options.workers;
  error admission_problem{}; phase=clock_ns();
  if (metrics.active_lanes) {
    auto reservation=s.domain.try_reserve(size_t(metrics.active_lanes),size_t(s.options.maximum_frame_bytes));
    const auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
      s.scope_root.data(),s.plan.scope.backing_bytes,s.plan.scope.alignment);
    if (!reservation || !region) {
      fail(err,errc::resource_limit,0,"parallel Fitch scope reservation failed"); return finish(false);
    }
    auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*s.pool},ogi::move(*reservation),size_t(metrics.active_lanes));
    if (!scope) { fail(err,errc::resource_limit,0,"parallel Fitch scope preparation failed"); return finish(false); }
    {
      ogi::stop_callback cancel{s.options.cancellation,[owner=&*scope]() noexcept {(void)owner->request_cancel();}};
      for (size_t i=0;i<count;++i) if (lanes[i].tile_count) {
        const auto submitted=scope->try_spawn([owner=&plan,i,lane=lanes+i,token=s.options.cancellation]() {
          return run_fitch_generation_lane(owner,i,lane,token);
        });
        if (!submitted) {
          admission_problem={errc::resource_limit,i,"parallel Fitch lane admission failed or cancelled"};
          (void)scope->request_cancel(); break;
        }
        ++metrics.submitted;
      }
      scope->join();
    }
    while (s.pool->drain_destroy(s.capacity)) {}
  }
  metrics.lane_ns=clock_ns()-phase; size_t earliest=count; error observation_problem{};
  for (size_t i=0;i<count;++i) if (lanes[i].tile_count) {
    auto& lane=lanes[i];
    if (lane.status==fitch_job_status::pending || lane.status==fitch_job_status::running) lane.status=fitch_job_status::cancelled;
    if (lane.status==fitch_job_status::succeeded) ++metrics.succeeded;
    else if (lane.status==fitch_job_status::failed) { ++metrics.failed; if (earliest==count) earliest=i; }
    else ++metrics.cancelled_lanes;
    if (observation_problem.code==errc::none) (void)add_fitch_generation_lane(metrics.generation,lane.generation,observation_problem);
  }
  metrics.cancelled=metrics.cancelled_lanes!=0 || s.options.cancellation.stop_requested();
  if (earliest!=count) { err=lanes[earliest].problem; return finish(false); }
  if (observation_problem.code!=errc::none) { err=observation_problem; return finish(false); }
  if (admission_problem.code!=errc::none) { err=admission_problem; return finish(false); }
  if (metrics.cancelled) {
    fail(err,errc::unsupported,0,"parallel Fitch generation cancelled; no output generated"); return finish(false);
  }
  metrics.lanes_completed=true; phase=clock_ns();
  const bool checked=fitch_generate_detail::materialize(plan,lanes,count,output,metrics.generation,err,s.options.cancellation);
  metrics.materialize_ns=clock_ns()-phase;
  if (!checked && s.options.cancellation.stop_requested()) metrics.cancelled=true;
  return finish(checked);
}

bool sampling_executor::run_working_fitch(working_fitch_job* jobs,size_t count,
    sampling_spr_batch_metrics& metrics,error& err) noexcept {
  return run_working_fitch_stage(jobs,count,nullptr,metrics,err);
}
bool sampling_executor::run_working_fitch(working_fitch_job* jobs,size_t count,
    fitch_verify_lane* lanes,size_t lane_count,sampling_spr_batch_metrics& metrics,error& err) noexcept {
  if (!impl_ || !impl_->ready || !jobs || !count || count>64 || count>impl_->capacity ||
      !lanes || !lane_count || lane_count>64 || lane_count>impl_->capacity ||
      reinterpret_cast<uintptr_t>(jobs)%alignof(working_fitch_job) ||
      reinterpret_cast<uintptr_t>(lanes)%alignof(fitch_verify_lane)) return false;
  auto& s=*impl_; const uint64_t job_span=count*sizeof(*jobs),lane_span=lane_count*sizeof(*lanes);
  if (job_span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(jobs) ||
      lane_span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(lanes)) return false;
  const void* known[]{jobs,lanes,&metrics,&err,s.options.memory};
  const uint64_t sizes[]{job_span,lane_span,sizeof(metrics),sizeof(err),sizeof(memory_budget)};
  for (size_t i=0;i<5;++i) for (size_t j=0;j<i;++j)
    if (overlap(known[i],sizes[i],known[j],sizes[j])) return false;
  for (size_t i=0;i<lane_count;++i) {
    auto* memory=lanes[i].memory;
    if (!memory || reinterpret_cast<uintptr_t>(memory)%alignof(memory_budget)) return false;
    for (size_t k=0;k<5;++k) if (overlap(memory,sizeof(memory_budget),known[k],sizes[k])) return false;
    for (size_t j=0;j<i;++j) if (overlap(memory,sizeof(memory_budget),lanes[j].memory,sizeof(memory_budget))) return false;
    for (size_t j=0;j<count;++j) {
      const void* values[]{jobs[j].input,jobs[j].memory,jobs[j].projection,jobs[j].output};
      const uint64_t value_sizes[]{sizeof(working_tree),sizeof(memory_budget),sizeof(graph),sizeof(graph)};
      for (size_t k=0;k<4;++k) if (values[k] && overlap(memory,sizeof(memory_budget),values[k],value_sizes[k])) return false;
    }
  }
  for (size_t i=0;i<count;++i) {
    const void* values[]{jobs[i].input,jobs[i].memory,jobs[i].projection,jobs[i].output};
    const uint64_t value_sizes[]{sizeof(working_tree),sizeof(memory_budget),sizeof(graph),sizeof(graph)};
    for (size_t k=0;k<4;++k) if (values[k]) {
      for (size_t j=0;j<5;++j) if (overlap(values[k],value_sizes[k],known[j],sizes[j])) return false;
      for (size_t j=0;j<count;++j) {
        const void* other[]{jobs[j].input,jobs[j].memory,jobs[j].projection,jobs[j].output};
        const uint64_t other_sizes[]{sizeof(working_tree),sizeof(memory_budget),sizeof(graph),sizeof(graph)};
        for (size_t q=0;q<4;++q) if ((i!=j || k!=q) && other[q] &&
            overlap(values[k],value_sizes[k],other[q],other_sizes[q])) return false;
      }
    }
  }
  // Complete the derived-role proof before publishing an ordinary diagnostic.
  for (size_t i=0;i<count;++i) {
    if (!jobs[i].input || reinterpret_cast<uintptr_t>(jobs[i].input)%alignof(working_tree) ||
        !jobs[i].memory || reinterpret_cast<uintptr_t>(jobs[i].memory)%alignof(memory_budget)) return false;
    const auto* source=jobs[i].input->source(); auto* work=jobs[i].input->memory();
    if (source) {
      if (reinterpret_cast<uintptr_t>(source)%alignof(graph)) return false;
      for (size_t j=0;j<5;++j) if (overlap(source,sizeof(graph),known[j],sizes[j])) return false;
      for (size_t j=0;j<lane_count;++j) if (overlap(source,sizeof(graph),lanes[j].memory,sizeof(memory_budget))) return false;
      for (size_t j=0;j<count;++j) {
        const void* values[]{jobs[j].input,jobs[j].memory,jobs[j].projection,jobs[j].output};
        const uint64_t value_sizes[]{sizeof(working_tree),sizeof(memory_budget),sizeof(graph),sizeof(graph)};
        for (size_t k=0;k<4;++k) if (values[k] && overlap(source,sizeof(graph),values[k],value_sizes[k])) return false;
      }
    }
    const memory_budget* borrowed[]{source?source->memory:nullptr,work};
    for (const auto* memory:borrowed) if (memory) {
      if (reinterpret_cast<uintptr_t>(memory)%alignof(memory_budget)) return false;
      for (size_t j=0;j<5;++j) if (!(j==4 && memory==s.options.memory) && overlap(memory,sizeof(memory_budget),known[j],sizes[j])) return false;
      if (source && overlap(memory,sizeof(memory_budget),source,sizeof(graph))) return false;
      for (size_t j=0;j<lane_count;++j) if (overlap(memory,sizeof(memory_budget),lanes[j].memory,sizeof(memory_budget))) return false;
      for (size_t j=0;j<count;++j) {
        const void* values[]{jobs[j].input,jobs[j].memory,jobs[j].projection,jobs[j].output};
        const uint64_t value_sizes[]{sizeof(working_tree),sizeof(memory_budget),sizeof(graph),sizeof(graph)};
        for (size_t k=0;k<4;++k) if (values[k] && overlap(memory,sizeof(memory_budget),values[k],value_sizes[k])) return false;
      }
    }
  }
  error problem{}; uint64_t admission{};
  if (!check_working_fitch_jobs(jobs,count,s.options,admission,problem)) { err=problem; return false; }
  for (size_t i=0;i<count;++i) if (jobs[i].mode==working_fitch_mode::direct)
    return fail(err,errc::invalid_graph,i,"parallel verification requires snapshot controls");
  for (size_t i=0;i<lane_count;++i) {
    if (lanes[i].status==fitch_job_status::running || lanes[i].memory->current() || !lanes[i].memory->limit())
      return fail(err,errc::invalid_graph,i,"working Fitch verification needs empty idle lane budgets");
    if (!checked_add(admission,lanes[i].memory->limit(),admission))
      return fail(err,errc::overflow,i,"working Fitch verification admission overflows");
  }
  if (admission>s.options.aggregate_owned_bytes)
    return fail(err,errc::resource_limit,0,"working Fitch verification aggregate admission exceeded");
  const auto started=clock_ns(); tree_fitch retained[64]{};
  const bool prepared=run_working_fitch_stage(jobs,count,retained,metrics,err);
  if (!metrics.started) return false;
  const auto preparation_problem=err;
  metrics.aggregate_reserved_bytes=admission;
  for (size_t i=0;i<count;++i) if (jobs[i].status==sampling_job_status::running) {
    auto& job=jobs[i];
    if (s.options.cancellation.stop_requested()) {
      job.status=sampling_job_status::cancelled;
      job.problem={errc::unsupported,i,"working Fitch cancelled before exact verification"}; continue;
    }
    for (size_t j=0;j<lane_count;++j) { auto* memory=lanes[j].memory; lanes[j]={}; lanes[j].memory=memory; }
    auto options=job.options; options.memory=s.options.memory; error query_problem{};
    const auto began=clock_ns();
    const bool verified=run_fitch_verification(retained[i],*job.output,options,job.algorithm,
      lanes,lane_count,job.parallel_verification,query_problem);
    const auto elapsed=clock_ns()-began;
    job.validation=job.parallel_verification.validation;
    job.verification_ns+=elapsed; job.total_ns+=elapsed;
    if (verified) job.status=sampling_job_status::succeeded;
    else {
      if (query_problem.code==errc::none)
        fail(query_problem,errc::invalid_graph,i,"prepared Fitch verification rejected its private query");
      job.problem=query_problem;
      job.status=job.parallel_verification.cancelled?sampling_job_status::cancelled:sampling_job_status::failed;
    }
    if (job.parallel_verification.workers_used>metrics.workers_used)
      metrics.workers_used=job.parallel_verification.workers_used;
  }
  metrics.succeeded=metrics.failed=metrics.cancelled=0; size_t earliest=count;
  for (size_t i=0;i<count;++i) {
    auto& job=jobs[i];
    if (job.status==sampling_job_status::pending || job.status==sampling_job_status::running)
      job.status=sampling_job_status::cancelled;
    if (job.status==sampling_job_status::succeeded) ++metrics.succeeded;
    else if (job.status==sampling_job_status::failed) {
      ++metrics.failed; if (earliest==count || job.id<jobs[earliest].id) earliest=i;
    } else ++metrics.cancelled;
  }
  metrics.total_ns=clock_ns()-started;
  if (earliest!=count) { err=jobs[earliest].problem; return false; }
  if (!prepared) { err=preparation_problem; return false; }
  if (metrics.cancelled) return fail(err,errc::unsupported,0,"working Fitch verification batch cancelled");
  err={}; return true;
}

bool sampling_executor::run_working_fitch(working_fitch_job* jobs,size_t count,
    fitch_generate_lane* generation,size_t generation_count,
    fitch_verify_lane* verification,size_t verification_count,sampling_spr_batch_metrics& metrics,error& err) noexcept {
  if (generation_count==1) return verification_count==1 ? run_working_fitch(jobs,count,metrics,err)
    : run_working_fitch(jobs,count,verification,verification_count,metrics,err);
  if (!impl_ || !impl_->ready || !jobs || !count || count>64 || count>impl_->capacity ||
      !generation || !generation_count || generation_count>64 || generation_count>impl_->capacity ||
      reinterpret_cast<uintptr_t>(jobs)%alignof(working_fitch_job) ||
      reinterpret_cast<uintptr_t>(generation)%alignof(fitch_generate_lane)) return false;
  if (!verification_count || verification_count>64 || verification_count>impl_->capacity ||
      (verification_count>1 && (!verification || reinterpret_cast<uintptr_t>(verification)%alignof(fitch_verify_lane)))) return false;
  auto& s=*impl_; const size_t vcount=verification_count>1?verification_count:0;
  const uint64_t vspan=vcount*sizeof(*verification);
  const uint64_t job_span=count*sizeof(*jobs),lane_span=generation_count*sizeof(*generation);
  if (job_span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(jobs) ||
      lane_span>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(generation) ||
      (vspan && vspan>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(verification))) return false;
  const void* known[]{jobs,generation,&metrics,&err,s.options.memory,vcount?verification:nullptr};
  const uint64_t sizes[]{job_span,lane_span,sizeof(metrics),sizeof(err),sizeof(memory_budget),vspan};
  for (size_t i=0;i<6;++i) for (size_t j=0;j<i;++j)
    if (overlap(known[i],sizes[i],known[j],sizes[j])) return false;
  for (size_t i=0;i<vcount;++i) {
    auto* memory=verification[i].memory;
    if (!memory || reinterpret_cast<uintptr_t>(memory)%alignof(memory_budget)) return false;
    for (size_t j=0;j<6;++j) if (overlap(memory,sizeof(memory_budget),known[j],sizes[j])) return false;
    for (size_t j=0;j<i;++j) if (overlap(memory,sizeof(memory_budget),verification[j].memory,sizeof(memory_budget))) return false;
    for (size_t j=0;j<generation_count;++j) if (memory!=generation[j].memory &&
        overlap(memory,sizeof(memory_budget),generation[j].memory,sizeof(memory_budget))) return false;
    for (size_t j=0;j<count;++j) {
      const void* values[]{jobs[j].input,jobs[j].memory,jobs[j].projection,jobs[j].output};
      const uint64_t lengths[]{sizeof(working_tree),sizeof(memory_budget),sizeof(graph),sizeof(graph)};
      for (size_t k=0;k<4;++k) if (values[k] && overlap(memory,sizeof(memory_budget),values[k],lengths[k])) return false;
    }
  }
  for (size_t i=0;i<generation_count;++i) {
    auto* memory=generation[i].memory;
    if (!memory || reinterpret_cast<uintptr_t>(memory)%alignof(memory_budget)) return false;
    for (size_t k=0;k<6;++k) if (overlap(memory,sizeof(memory_budget),known[k],sizes[k])) return false;
    for (size_t j=0;j<i;++j) if (overlap(memory,sizeof(memory_budget),generation[j].memory,sizeof(memory_budget))) return false;
    for (size_t j=0;j<count;++j) {
      const void* values[]{jobs[j].input,jobs[j].memory,jobs[j].projection,jobs[j].output};
      const uint64_t value_sizes[]{sizeof(working_tree),sizeof(memory_budget),sizeof(graph),sizeof(graph)};
      for (size_t k=0;k<4;++k) if (values[k] && overlap(memory,sizeof(memory_budget),values[k],value_sizes[k])) return false;
    }
  }
  for (size_t i=0;i<count;++i) {
    const void* values[]{jobs[i].input,jobs[i].memory,jobs[i].projection,jobs[i].output};
    const uint64_t value_sizes[]{sizeof(working_tree),sizeof(memory_budget),sizeof(graph),sizeof(graph)};
    for (size_t k=0;k<4;++k) if (values[k]) {
      for (size_t j=0;j<6;++j) if (overlap(values[k],value_sizes[k],known[j],sizes[j])) return false;
      for (size_t j=0;j<count;++j) {
        const void* other[]{jobs[j].input,jobs[j].memory,jobs[j].projection,jobs[j].output};
        const uint64_t other_sizes[]{sizeof(working_tree),sizeof(memory_budget),sizeof(graph),sizeof(graph)};
        for (size_t q=0;q<4;++q) if ((i!=j || k!=q) && other[q] &&
            overlap(values[k],value_sizes[k],other[q],other_sizes[q])) return false;
      }
    }
  }
  // Complete the derived-role proof before publishing an ordinary diagnostic.
  for (size_t i=0;i<count;++i) {
    if (!jobs[i].input || reinterpret_cast<uintptr_t>(jobs[i].input)%alignof(working_tree) ||
        !jobs[i].memory || reinterpret_cast<uintptr_t>(jobs[i].memory)%alignof(memory_budget)) return false;
    const auto* source=jobs[i].input->source(); auto* work=jobs[i].input->memory();
    if (source) {
      if (reinterpret_cast<uintptr_t>(source)%alignof(graph)) return false;
      for (size_t j=0;j<6;++j) if (overlap(source,sizeof(graph),known[j],sizes[j])) return false;
      for (size_t j=0;j<generation_count;++j) if (overlap(source,sizeof(graph),generation[j].memory,sizeof(memory_budget))) return false;
      for (size_t j=0;j<vcount;++j) if (overlap(source,sizeof(graph),verification[j].memory,sizeof(memory_budget))) return false;
      for (size_t j=0;j<count;++j) {
        const void* values[]{jobs[j].input,jobs[j].memory,jobs[j].projection,jobs[j].output};
        const uint64_t value_sizes[]{sizeof(working_tree),sizeof(memory_budget),sizeof(graph),sizeof(graph)};
        for (size_t k=0;k<4;++k) if (values[k] && overlap(source,sizeof(graph),values[k],value_sizes[k])) return false;
      }
    }
    const memory_budget* borrowed[]{source?source->memory:nullptr,work};
    for (const auto* memory:borrowed) if (memory) {
      if (reinterpret_cast<uintptr_t>(memory)%alignof(memory_budget)) return false;
      for (size_t j=0;j<6;++j) if (!(j==4 && memory==s.options.memory) && overlap(memory,sizeof(memory_budget),known[j],sizes[j])) return false;
      if (source && overlap(memory,sizeof(memory_budget),source,sizeof(graph))) return false;
      for (size_t j=0;j<generation_count;++j) if (overlap(memory,sizeof(memory_budget),generation[j].memory,sizeof(memory_budget))) return false;
      for (size_t j=0;j<vcount;++j) if (overlap(memory,sizeof(memory_budget),verification[j].memory,sizeof(memory_budget))) return false;
      for (size_t j=0;j<count;++j) {
        const void* values[]{jobs[j].input,jobs[j].memory,jobs[j].projection,jobs[j].output};
        const uint64_t value_sizes[]{sizeof(working_tree),sizeof(memory_budget),sizeof(graph),sizeof(graph)};
        for (size_t k=0;k<4;++k) if (values[k] && overlap(memory,sizeof(memory_budget),values[k],value_sizes[k])) return false;
      }
    }
  }
  error problem{}; uint64_t admission{};
  if (!check_working_fitch_jobs(jobs,count,s.options,admission,problem)) { err=problem; return false; }
  for (size_t i=0;i<count;++i) if (jobs[i].mode==working_fitch_mode::direct)
    return fail(err,errc::invalid_graph,i,"parallel generation requires snapshot controls");
  for (size_t i=0;i<generation_count;++i) {
    if (generation[i].status==fitch_job_status::running || generation[i].memory->current() || !generation[i].memory->limit())
      return fail(err,errc::invalid_graph,i,"working Fitch generation needs empty idle lane budgets");
    if (!checked_add(admission,generation[i].memory->limit(),admission))
      return fail(err,errc::overflow,i,"working Fitch generation admission overflows");
  }
  for (size_t i=0;i<count;++i) if (jobs[i].algorithm.emission!=fitch_emission::transition_journal)
    return fail(err,errc::invalid_graph,i,"parallel generation requires transition_journal");
  for (size_t i=0;i<vcount;++i) {
    auto* memory=verification[i].memory;
    if (verification[i].status==fitch_job_status::running || memory->current() || !memory->limit())
      return fail(err,errc::invalid_graph,i,"parallel generation needs empty idle verification budgets");
    bool repeated{};
    for (size_t j=0;j<generation_count;++j) repeated=repeated || generation[j].memory==memory;
    if (!repeated && !checked_add(admission,memory->limit(),admission))
      return fail(err,errc::overflow,i,"combined generation/verification admission overflows");
  }
  if (admission>s.options.aggregate_owned_bytes)
    return fail(err,errc::resource_limit,0,"working Fitch generation aggregate admission exceeded");
  const auto started=clock_ns(); tree_fitch retained[64]{};
  const bool prepared=run_working_fitch_stage(jobs,count,retained,metrics,err,true);
  if (!metrics.started) return false;
  const auto preparation_problem=err; metrics.aggregate_reserved_bytes=admission;
  for (size_t i=0;i<count;++i) if (jobs[i].status==sampling_job_status::running) {
    auto& job=jobs[i];
    if (s.options.cancellation.stop_requested()) {
      job.status=sampling_job_status::cancelled;
      job.problem={errc::unsupported,i,"working Fitch cancelled before parallel generation"}; continue;
    }
    struct row_account {
      working_fitch_job& job; uint64_t allocations,copies;
      explicit row_account(working_fitch_job& j) noexcept : job{j},
        allocations{j.memory->allocation_count()+j.input->memory()->allocation_count()},
        copies{j.memory->tracked_copy_bytes()+j.input->memory()->tracked_copy_bytes()} {}
      ~row_account() {
        job.allocation_delta+=job.memory->allocation_count()+job.input->memory()->allocation_count()-allocations;
        job.copy_delta+=job.memory->tracked_copy_bytes()+job.input->memory()->tracked_copy_bytes()-copies;
      }
    } account{job};
    for (size_t j=0;j<generation_count;++j) { auto* memory=generation[j].memory; generation[j]={}; generation[j].memory=memory; }
    error query_problem{}; auto began=clock_ns();
    const bool generated=run_fitch_generation(retained[i],*job.output,job.options,job.algorithm,
      generation,generation_count,job.parallel_generation,query_problem);
    auto elapsed=clock_ns()-began; job.score_ns+=elapsed; job.total_ns+=elapsed;
    job.reassignment=job.parallel_generation.generation;
    job.score=job.reassignment.score; job.ua_score=job.reassignment.ua_score;
    if (job.parallel_generation.workers_used>metrics.workers_used) metrics.workers_used=job.parallel_generation.workers_used;
    if (!generated) {
      if (query_problem.code==errc::none) fail(query_problem,errc::invalid_graph,i,"prepared generation rejected its private query");
      job.problem=query_problem;
      job.status=job.parallel_generation.cancelled?sampling_job_status::cancelled:sampling_job_status::failed;
      continue;
    }
    // The generation query releases all G roots before V can reuse them.
    if (s.options.cancellation.stop_requested()) {
      job.status=sampling_job_status::cancelled;
      job.problem={errc::unsupported,i,"working Fitch cancelled before output verification"};
      continue;
    }
    began=clock_ns(); bool verified{};
    if (verification_count==1) {
      verified=retained[i].verify(*job.output,job.options,job.algorithm,query_problem,&job.validation);
    } else {
      for (size_t j=0;j<verification_count;++j) { auto* memory=verification[j].memory; verification[j]={}; verification[j].memory=memory; }
      auto options=job.options; options.memory=s.options.memory;
      verified=run_fitch_verification(retained[i],*job.output,options,job.algorithm,
        verification,verification_count,job.parallel_verification,query_problem);
      job.validation=job.parallel_verification.validation;
      if (job.parallel_verification.workers_used>metrics.workers_used) metrics.workers_used=job.parallel_verification.workers_used;
    }
    elapsed=clock_ns()-began; job.verification_ns+=elapsed; job.total_ns+=elapsed;
    if (verified) job.status=sampling_job_status::succeeded;
    else {
      if (query_problem.code==errc::none) fail(query_problem,errc::invalid_graph,i,"generated output verification rejected its private query");
      job.problem=query_problem;
      job.status=job.parallel_verification.cancelled?sampling_job_status::cancelled:sampling_job_status::failed;
    }
  }
  metrics.succeeded=metrics.failed=metrics.cancelled=0; size_t earliest=count;
  for (size_t i=0;i<count;++i) {
    auto& job=jobs[i];
    if (job.status==sampling_job_status::pending || job.status==sampling_job_status::running) job.status=sampling_job_status::cancelled;
    if (job.status==sampling_job_status::succeeded) ++metrics.succeeded;
    else if (job.status==sampling_job_status::failed) {
      ++metrics.failed; if (earliest==count || job.id<jobs[earliest].id) earliest=i;
    } else ++metrics.cancelled;
  }
  metrics.total_ns=clock_ns()-started;
  if (earliest!=count) { err=jobs[earliest].problem; return false; }
  if (!prepared) { err=preparation_problem; return false; }
  if (metrics.cancelled) return fail(err,errc::unsupported,0,"working Fitch generation batch cancelled");
  err={}; return true;
}

bool sampling_executor::run_working_fitch_stage(working_fitch_job* jobs,size_t count,tree_fitch* retained,
    sampling_spr_batch_metrics& metrics,error& err,bool source_only) noexcept {
  err={};metrics={};
  if(!impl_||!impl_->ready||!count||count>impl_->capacity)
    return fail(err,errc::invalid_graph,0,"working Fitch executor unprepared or capacity exceeded");
  auto& s=*impl_;metrics.workers_requested=s.options.workers;
  metrics.workers_used=count<s.options.workers?uint32_t(count):s.options.workers;
  if(!check_working_fitch_jobs(jobs,count,s.options,metrics.aggregate_reserved_bytes,err))return false;
  auto reservation=s.domain.try_reserve(count,size_t(s.options.maximum_frame_bytes));
  const auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
    s.scope_root.data(),s.plan.scope.backing_bytes,s.plan.scope.alignment);
  if(!reservation||!region)return fail(err,errc::resource_limit,0,"working Fitch scope reservation failed");
  auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*s.pool},ogi::move(*reservation),count);
  if(!scope)return fail(err,errc::resource_limit,0,"working Fitch scope preparation failed");
  metrics.started=true;const auto started=clock_ns();error admission_problem{};
  for(size_t i=0;i<count;++i) {
    const auto old=jobs[i];
    jobs[i]={.id=old.id,.input=old.input,.memory=old.memory,.options=old.options,.algorithm=old.algorithm,
      .mode=old.mode,.leaf_access=old.leaf_access,.projection=old.projection,.output=old.output};
  }
  {
    ogi::stop_callback cancel{s.options.cancellation,[owner=&*scope]() noexcept {(void)owner->request_cancel();}};
    for(size_t i=0;i<count;++i) {
      const bool submitted=retained
        ? (source_only
          ? bool(scope->try_spawn([job=jobs+i,owner=retained+i](){return run_working_fitch_source_job(job,owner);}))
          : bool(scope->try_spawn([job=jobs+i,owner=retained+i](){return run_working_fitch_prepare_job(job,owner);})))
        : bool(scope->try_spawn([job=jobs+i](){return run_working_fitch_job(job);}));
      if(!submitted) {
        admission_problem={errc::resource_limit,i,"working Fitch admission failed or cancelled"};
        (void)scope->request_cancel();break;
      }
      ++metrics.submitted;
    }
    scope->join();
  }
  // Drain deferred frames before scope destruction's completion-record lock
  // fences callbacks and permits the same backing to serve another phase.
  while(s.pool->drain_destroy(s.capacity)){}
  metrics.total_ns=clock_ns()-started;size_t earliest=count;
  for(size_t i=0;i<count;++i) {
    auto& j=jobs[i];if(j.status==sampling_job_status::pending)j.status=sampling_job_status::cancelled;
    if(j.status==sampling_job_status::succeeded || (retained && j.status==sampling_job_status::running))++metrics.succeeded;
    else if(j.status==sampling_job_status::failed) {
      ++metrics.failed;if(earliest==count||j.id<jobs[earliest].id)earliest=i;
    } else ++metrics.cancelled;
  }
  if(earliest!=count){err=jobs[earliest].problem;return false;}
  if(admission_problem.code!=errc::none){err=admission_problem;return false;}
  if(metrics.cancelled)return fail(err,errc::unsupported,0,"working Fitch batch cancelled");
  return true;
}

bool sampling_executor::run_retained_spr(retained_spr_job* jobs,size_t count,
                                         sampling_spr_batch_metrics& metrics,error& err) noexcept {
  err={};metrics={};
  if(!impl_||!impl_->ready||!count||count>impl_->capacity)
    return fail(err,errc::invalid_graph,0,"retained SPR executor unprepared or capacity exceeded");
  auto& s=*impl_;metrics.workers_requested=s.options.workers;
  metrics.workers_used=count<s.options.workers?uint32_t(count):s.options.workers;
  if(!check_retained_spr_jobs(jobs,count,s.options,metrics.aggregate_reserved_bytes,err))return false;
  auto reservation=s.domain.try_reserve(count,size_t(s.options.maximum_frame_bytes));
  const auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
    s.scope_root.data(),s.plan.scope.backing_bytes,s.plan.scope.alignment);
  if(!reservation||!region)return fail(err,errc::resource_limit,0,"retained SPR scope reservation failed");
  auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*s.pool},ogi::move(*reservation),count);
  if(!scope)return fail(err,errc::resource_limit,0,"retained SPR scope preparation failed");
  metrics.started=true;const auto started=clock_ns();error admission_problem{};
  for(size_t i=0;i<count;++i) {
    const auto old=jobs[i];
    jobs[i]={.id=old.id,.working=old.working,.memory=old.memory,.options=old.options,.algorithm=old.algorithm,
      .operation=old.operation,.mode=old.mode,.leaf_access=old.leaf_access,.trials=old.trials,.trial_capacity=old.trial_capacity};
  }
  {
    ogi::stop_callback cancel{s.options.cancellation,[owner=&*scope]() noexcept {(void)owner->request_cancel();}};
    for(size_t i=0;i<count;++i) {
      const auto submitted=scope->try_spawn([job=jobs+i,token=s.options.cancellation](){return run_retained_spr_job(job,token);});
      if(!submitted){admission_problem={errc::resource_limit,i,"retained SPR admission failed or cancelled"};
        (void)scope->request_cancel();break;}
      ++metrics.submitted;
    }
    scope->join();
  }
  // Scope destruction's callback/completion fence follows this full drain;
  // no publication or reuse of these private owners precedes the join.
  while(s.pool->drain_destroy(s.capacity)){}
  metrics.total_ns=clock_ns()-started;size_t earliest=count;
  for(size_t i=0;i<count;++i) {
    auto& j=jobs[i];if(j.status==sampling_job_status::pending)j.status=sampling_job_status::cancelled;
    if(j.status==sampling_job_status::succeeded)++metrics.succeeded;
    else if(j.status==sampling_job_status::failed){++metrics.failed;if(earliest==count||j.id<jobs[earliest].id)earliest=i;}
    else ++metrics.cancelled;
  }
  if(earliest!=count){err=jobs[earliest].problem;return false;}
  if(admission_problem.code!=errc::none){err=admission_problem;return false;}
  if(metrics.cancelled)return fail(err,errc::unsupported,0,"retained SPR batch cancelled");
  return true;
}

bool sampling_executor::run_radius_spr(radius_spr_job* jobs, size_t count,
                                      sampling_spr_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || !count || count > impl_->capacity)
    return fail(err, errc::invalid_graph, 0, "radius SPR executor unprepared or capacity exceeded");
  auto& state = *impl_; metrics.workers_requested = state.options.workers;
  metrics.workers_used = count < state.options.workers ? uint32_t(count) : state.options.workers;
  if (!radius_spr_detail::check_jobs(jobs, count, state.options.memory, state.options.aggregate_owned_bytes,
                                     metrics.aggregate_reserved_bytes, err)) return false;
  auto reservation = state.domain.try_reserve(count, size_t(state.options.maximum_frame_bytes));
  const auto region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
      state.scope_root.data(), state.plan.scope.backing_bytes, state.plan.scope.alignment);
  if (!reservation || !region) return fail(err, errc::resource_limit, 0, "radius SPR scope reservation failed");
  auto scope = scope_type::try_prepare(*region, ogi::executor_ref{*state.pool}, ogi::move(*reservation), count);
  if (!scope) return fail(err, errc::resource_limit, 0, "radius SPR scope preparation failed");
  metrics.started = true; const auto started = clock_ns(); error admission_problem{};
  for (size_t i = 0; i < count; ++i) { jobs[i].report = {}; jobs[i].problem = {}; }
  {
    ogi::stop_callback cancel{state.options.cancellation, [owner = &*scope]() noexcept { (void)owner->request_cancel(); }};
    for (size_t i = 0; i < count; ++i) {
      const auto submitted = scope->try_spawn([job = jobs + i, token = state.options.cancellation]() {
        return run_radius_spr_job(job, token);
      });
      if (!submitted) {
        admission_problem = {errc::resource_limit, i, "radius SPR admission failed or cancelled"};
        (void)scope->request_cancel(); break;
      }
      ++metrics.submitted;
    }
    scope->join();
  }
  // Match the existing typed phases: reclaim every deferred frame before the
  // one-shot scope's completion fence permits reuse of the same backing.
  while (state.pool->drain_destroy(state.capacity)) {}
  metrics.total_ns = clock_ns() - started; size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    if (job.status == sampling_job_status::pending) {
      job.status = sampling_job_status::cancelled; job.report.cancelled = true;
    }
    if (job.status == sampling_job_status::succeeded) ++metrics.succeeded;
    else if (job.status == sampling_job_status::failed) {
      ++metrics.failed; if (earliest == count || job.id < jobs[earliest].id) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err, errc::unsupported, 0, "radius SPR batch cancelled");
  return true;
}

bool sampling_executor::run_radius_spr_descent(radius_spr_descent_job* jobs, size_t count,
                                              sampling_spr_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || !count || count > impl_->capacity)
    return fail(err, errc::invalid_graph, 0, "radius descent executor unprepared or capacity exceeded");
  auto& state = *impl_; metrics.workers_requested = state.options.workers;
  metrics.workers_used = count < state.options.workers ? uint32_t(count) : state.options.workers;
  if (!radius_spr_descent_detail::check_jobs(jobs, count, state.options.memory, state.options.aggregate_owned_bytes,
                                             metrics.aggregate_reserved_bytes, err)) return false;
  auto reservation = state.domain.try_reserve(count, size_t(state.options.maximum_frame_bytes));
  const auto region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
      state.scope_root.data(), state.plan.scope.backing_bytes, state.plan.scope.alignment);
  if (!reservation || !region) return fail(err, errc::resource_limit, 0, "radius descent scope reservation failed");
  auto scope = scope_type::try_prepare(*region, ogi::executor_ref{*state.pool}, ogi::move(*reservation), count);
  if (!scope) return fail(err, errc::resource_limit, 0, "radius descent scope preparation failed");
  metrics.started = true; const auto started = clock_ns(); error admission_problem{};
  for (size_t i = 0; i < count; ++i) { jobs[i].report = {}; jobs[i].problem = {}; }
  {
    ogi::stop_callback cancel{state.options.cancellation, [owner = &*scope]() noexcept { (void)owner->request_cancel(); }};
    for (size_t i = 0; i < count; ++i) {
      const auto submitted = scope->try_spawn([job = jobs + i, token = state.options.cancellation]() {
        return run_radius_spr_descent_job(job, token);
      });
      if (!submitted) {
        admission_problem = {errc::resource_limit, i, "radius descent admission failed or cancelled"};
        (void)scope->request_cancel(); break;
      }
      ++metrics.submitted;
    }
    scope->join();
  }
  while (state.pool->drain_destroy(state.capacity)) {}
  metrics.total_ns = clock_ns() - started; size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    if (job.status == sampling_job_status::pending) {
      job.status = sampling_job_status::cancelled; job.report.cancelled = true;
    }
    if (job.status == sampling_job_status::succeeded) ++metrics.succeeded;
    else if (job.status == sampling_job_status::failed) {
      ++metrics.failed; if (earliest == count || job.id < jobs[earliest].id) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err, errc::unsupported, 0, "radius descent batch cancelled");
  return true;
}

bool sampling_executor::run_radius_spr_collect(radius_spr_collect_job* jobs, size_t count,
                                              sampling_spr_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || !count || count > impl_->capacity)
    return fail(err, errc::invalid_graph, 0, "radius collect executor unprepared or capacity exceeded");
  auto& state = *impl_; metrics.workers_requested = state.options.workers;
  metrics.workers_used = count < state.options.workers ? uint32_t(count) : state.options.workers;
  if (!radius_spr_collect_detail::check_jobs(jobs, count, state.options.memory, state.options.aggregate_owned_bytes,
                                             metrics.aggregate_reserved_bytes, err)) return false;
  auto reservation = state.domain.try_reserve(count, size_t(state.options.maximum_frame_bytes));
  const auto region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
      state.scope_root.data(), state.plan.scope.backing_bytes, state.plan.scope.alignment);
  if (!reservation || !region) return fail(err, errc::resource_limit, 0, "radius collect scope reservation failed");
  auto scope = scope_type::try_prepare(*region, ogi::executor_ref{*state.pool}, ogi::move(*reservation), count);
  if (!scope) return fail(err, errc::resource_limit, 0, "radius collect scope preparation failed");
  metrics.started = true; const auto started = clock_ns(); error admission_problem{};
  for (size_t i = 0; i < count; ++i) { jobs[i].report = {}; jobs[i].problem = {}; }
  {
    ogi::stop_callback cancel{state.options.cancellation, [owner = &*scope]() noexcept { (void)owner->request_cancel(); }};
    for (size_t i = 0; i < count; ++i) {
      const auto submitted = scope->try_spawn([job = jobs + i, token = state.options.cancellation]() {
        return run_radius_spr_collect_job(job, token);
      });
      if (!submitted) {
        admission_problem = {errc::resource_limit, i, "radius collect admission failed or cancelled"};
        (void)scope->request_cancel(); break;
      }
      ++metrics.submitted;
    }
    scope->join();
  }
  while (state.pool->drain_destroy(state.capacity)) {}
  metrics.total_ns = clock_ns() - started; size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    if (job.status == sampling_job_status::pending) {
      job.status = sampling_job_status::cancelled; job.report.cancelled = true;
    }
    if (job.status == sampling_job_status::succeeded) ++metrics.succeeded;
    else if (job.status == sampling_job_status::failed) {
      ++metrics.failed; if (earliest == count || job.id < jobs[earliest].id) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err, errc::unsupported, 0, "radius collect batch cancelled");
  return true;
}

bool sampling_executor::run_radius_spr_parallel(radius_spr_parallel_job& job,
    sampling_spr_batch_metrics& metrics, error& err) noexcept {
  error problem{};
  if (!impl_ || !impl_->ready)
    return false; // No safe output-role proof exists for an unprepared call.
  auto& state = *impl_; uint64_t admission{}; bool error_safe{};
  if (!radius_spr_collect_detail::check_parallel(job,metrics,err,error_safe,state.options.memory,
        state.options.aggregate_owned_bytes,admission,problem)) {
    if (error_safe) err = problem;
    return false;
  }
  if (job.lane_count > state.capacity)
    return fail(err,errc::invalid_graph,job.id,"parallel radius SPR executor capacity exceeded");
  err = {};
  const auto started = clock_ns();
  uint64_t allocations[64]{}, copies[64]{};
  for (size_t i = 0; i < job.lane_count; ++i) {
    auto& lane = job.lanes[i];
    allocations[i] = lane.working_memory->allocation_count()+lane.memory->allocation_count();
    copies[i] = lane.working_memory->tracked_copy_bytes()+lane.memory->tracked_copy_bytes();
    lane.begin = lane.end = lane.initialize_ns = lane.allocation_delta = lane.copy_delta = 0;
    lane.initialized = false; lane.status = sampling_job_status::pending; lane.problem = {}; lane.report = {};
  }
  metrics = {}; metrics.workers_requested = state.options.workers;
  metrics.aggregate_reserved_bytes = admission;
  job.report = {}; job.problem = {}; job.status = sampling_job_status::running;
  auto& report = job.report; auto& scan = report.scan;
  report.trial_history=job.trial_history;
  report.source_policy=job.source_policy;
  const bool indexed = job.operation.scoring == working_fitch_scoring::affected_ancestors;
  working_fitch_detail::scan_index shared_index{*job.lanes[0].memory};
  radius_spr_detail::source_filter sources{*job.lanes[0].memory};
  working_fitch_detail::scan_index::query_lane bindings[64]{};
  report.reserved_bytes = admission; report.source_current_bytes = job.source->memory->current();
  report.controller_current_bytes = state.options.memory->current();
  scan.attempted = true;
  for (size_t i = 0; i < job.operation.pair_cap; ++i) job.candidates[i] = {};
  for (size_t i = 0; i < job.max_moves; ++i) job.ranks[i] = {};
  const auto stopped = [&]() noexcept {
    if (!state.options.cancellation.stop_requested()) return false;
    scan.cancelled = true;
    fail(err,errc::unsupported,job.id,"parallel radius SPR cancelled at a coordinator boundary");
    return true;
  };
  const bool succeeded = [&]() noexcept {
    if (stopped() || !radius_spr_collect_detail::initialize_parallel_lane(job,0,err) || stopped() ||
        !radius_spr_collect_detail::prepare_parallel(job,state.options.cancellation,err,
          indexed?&shared_index:nullptr,&sources)) return false;
    // The baseline fence and original logical enumeration (when prescribed)
    // are complete before other lane owners or asynchronous tasks are touched.
    // Workers never borrow mutable logical WORK; they consume only its journal.
    // Empty neighborhoods need no task scope.
    const auto count = size_t(report.active_lanes);
    for (size_t i = 1; i < count; ++i)
      if (stopped() || !radius_spr_collect_detail::initialize_parallel_lane(job,i,err)) return false;
    // All baseline comparisons finish while EVERY lane is restored. Workers
    // retain only their own bound WORK/SCORE and immutable index arrays.
    if (indexed) for (size_t i = 0; i < count; ++i) {
      if (stopped()) return false;
      auto& lane = job.lanes[i];
      if (!shared_index.bind_lane(*lane.working,*lane.memory,bindings[i],err)) {
        lane.problem = err; lane.status = sampling_job_status::failed; return false;
      }
    }
    if (stopped()) return false;
    if (!count) return true;
    metrics.workers_used = count < state.options.workers ? uint32_t(count) : state.options.workers;
    auto reservation = state.domain.try_reserve(count,size_t(state.options.maximum_frame_bytes));
    const auto region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
        state.scope_root.data(),state.plan.scope.backing_bytes,state.plan.scope.alignment);
    if (!reservation || !region)
      return fail(err,errc::resource_limit,job.id,"parallel radius SPR scope reservation failed");
    auto scope = scope_type::try_prepare(*region,ogi::executor_ref{*state.pool},ogi::move(*reservation),count);
    if (!scope) return fail(err,errc::resource_limit,job.id,"parallel radius SPR scope preparation failed");
    metrics.started = true; const auto began = clock_ns(); error admission_problem{};
    {
      ogi::stop_callback cancel{state.options.cancellation,[owner=&*scope]() noexcept { (void)owner->request_cancel(); }};
      for (size_t i = 0; i < count; ++i) {
        const auto* binding = indexed?bindings+i:nullptr;
        const auto submitted = scope->try_spawn([owner=&job,i,binding,token=state.options.cancellation]() {
          return run_radius_spr_parallel_job(owner,i,binding,token);
        });
        if (!submitted) {
          admission_problem = {errc::resource_limit,i,"parallel radius SPR admission failed or cancelled"};
          (void)scope->request_cancel(); break;
        }
        ++metrics.submitted;
      }
      scope->join();
    }
    while (state.pool->drain_destroy(state.capacity)) {}
    metrics.total_ns = clock_ns()-began; scan.scan_ns = metrics.total_ns;
    size_t earliest = count;
    for (size_t i = 0; i < count; ++i) {
      auto& lane = job.lanes[i];
      if (lane.status == sampling_job_status::pending) lane.status = sampling_job_status::cancelled;
      if (lane.status == sampling_job_status::succeeded) ++metrics.succeeded;
      else if (lane.status == sampling_job_status::failed) {
        ++metrics.failed; if (earliest == count) earliest = i;
      } else { ++metrics.cancelled; scan.cancelled = true; }
    }
    if (earliest != count) { err = job.lanes[earliest].problem; return false; }
    if (admission_problem.code != errc::none) { err = admission_problem; return false; }
    if (metrics.cancelled)
      return fail(err,errc::unsupported,job.id,"parallel radius SPR batch cancelled");
    return true;
  }();
  if (indexed) {
    uint64_t query_workspace{};
    for (size_t i = 0; i < job.lane_count; ++i)
      query_workspace = add(query_workspace,job.lanes[i].report.index.query_workspace_bytes);
    scan.index.query_workspace_bytes = query_workspace;
    const auto envelope = add(shared_index.retained_payload_bytes(),query_workspace);
    if (envelope > scan.index.workspace_bytes) scan.index.workspace_bytes = envelope;
  }
  // No rank publication or later source work can overlap a retained cache.
  // All spawned callbacks and deferred task frames have joined/drained above.
  for (size_t i = 0; i < job.lane_count; ++i) bindings[i] = {};
  shared_index.release();
  sources.release();
  const bool completed = radius_spr_collect_detail::finish_parallel(job,succeeded,state.options.cancellation,err);
  for (size_t i = 0; i < job.lane_count; ++i) {
    auto& lane = job.lanes[i];
    lane.allocation_delta = lane.working_memory->allocation_count()+lane.memory->allocation_count()-allocations[i];
    lane.copy_delta = lane.working_memory->tracked_copy_bytes()+lane.memory->tracked_copy_bytes()-copies[i];
    scan.allocation_delta += lane.allocation_delta; scan.copy_delta += lane.copy_delta;
  }
  scan.total_ns = clock_ns()-started;
  if (completed) job.status = sampling_job_status::succeeded;
  else {
    job.problem = err;
    job.status = scan.cancelled && !metrics.failed ? sampling_job_status::cancelled : sampling_job_status::failed;
  }
  return completed;
}

namespace {
enum class packet_reduction : uint8_t { ranked,count_eligible,find_eligible };
void cache_preparation_metrics(working_fitch_index_metrics& a,const working_fitch_index_metrics& b) noexcept {
  const auto maximum=[](uint64_t& x,uint64_t y){if(y>x)x=y;};
  a.prepared=a.prepared||b.prepared;
  maximum(a.active_nodes,b.active_nodes);maximum(a.active_sites,b.active_sites);maximum(a.mask_cells,b.mask_cells);
  maximum(a.mask_bytes,b.mask_bytes);maximum(a.workspace_bytes,b.workspace_bytes);maximum(a.query_workspace_bytes,b.query_workspace_bytes);
  maximum(a.support_cache_rows,b.support_cache_rows);maximum(a.support_cache_bytes,b.support_cache_bytes);
  a.support_cache_build_cells=add(a.support_cache_build_cells,b.support_cache_build_cells);
  a.support_cache_request_planned=a.support_cache_request_planned||b.support_cache_request_planned;
  maximum(a.support_cache_plan_bytes,b.support_cache_plan_bytes);maximum(a.support_cache_plan_weight,b.support_cache_plan_weight);
  a.support_cache_plan_pairs=add(a.support_cache_plan_pairs,b.support_cache_plan_pairs);
  a.support_cache_plan_entries=add(a.support_cache_plan_entries,b.support_cache_plan_entries);
  a.support_cache_plan_ancestor_visits=add(a.support_cache_plan_ancestor_visits,b.support_cache_plan_ancestor_visits);
  a.support_cache_plan_ns=add(a.support_cache_plan_ns,b.support_cache_plan_ns);
  a.baseline_node_site_cells=add(a.baseline_node_site_cells,b.baseline_node_site_cells);
  a.baseline_edge_site_cells=add(a.baseline_edge_site_cells,b.baseline_edge_site_cells);a.prepare_ns=add(a.prepare_ns,b.prepare_ns);
  // These counters are bounded actual preparation work; overflow saturation is
  // diagnostic here, matching the existing cache-preparation accumulation.
  a.sparse_prepared|=b.sparse_prepared;maximum(a.baseline_mask_bytes,b.baseline_mask_bytes);
  maximum(a.sparse_records,b.sparse_records);maximum(a.sparse_bytes,b.sparse_bytes);
  a.sparse_capture_cells=add(a.sparse_capture_cells,b.sparse_capture_cells);
  a.sparse_capture_ns=add(a.sparse_capture_ns,b.sparse_capture_ns);
  a.baseline_topology_ns=add(a.baseline_topology_ns,b.baseline_topology_ns);
  a.baseline_discovery_ns=add(a.baseline_discovery_ns,b.baseline_discovery_ns);
  a.baseline_dp_lane_ns=add(a.baseline_dp_lane_ns,b.baseline_dp_lane_ns);
}
bool plan_support_rows(const working_tree& tree,uint64_t radius,uint64_t limit,uint64_t requested,
    memory_budget& memory,ogi::stop_token stop,uint64_t* ids,working_fitch_detail::support_row_plan& plan,
    working_fitch_index_metrics& observed,error& err) noexcept {
  observed={};observed.support_cache_request_planned=true;plan={ids,0};
  buffer<uint64_t> frequency{memory,true};
  struct account {buffer<uint64_t>& frequency;working_fitch_index_metrics& out;memory_budget& memory;uint64_t start{clock_ns()};
    ~account(){out.support_cache_plan_entries=frequency.size();out.support_cache_plan_bytes=frequency.capacity()*sizeof(uint64_t);
      frequency=buffer<uint64_t>{memory,true};out.support_cache_plan_ns=clock_ns()-start;}
  } accounting{frequency,observed,memory};
  if(requested>fitch_support_cache_capacity||tree.node_slots()>__SIZE_MAX__/sizeof(uint64_t))
    return fail(err,errc::invalid_graph,0,"request-aware support cache plan exceeds its row or node bound");
  if(!frequency.resize(size_t(tree.node_slots()),err))return false;
  const auto cancelled=[&]() noexcept {
    return stop.stop_requested()&&!fail(err,errc::unsupported,0,"support cache request planning cancelled");
  };
  const auto parent=[&](uint64_t id,uint64_t& result) noexcept {
    if(id>=tree.node_slots()||!tree.node_at(id).active)
      return fail(err,errc::invalid_graph,id,"support cache preview contains an inactive node");
    if(id==tree.root()){result=spr_no_id;return true;}
    const auto edge=tree.node_at(id).parent_edge;
    if(edge>=tree.edge_slots()||!tree.edge_at(edge).active||tree.edge_at(edge).child!=id)
      return fail(err,errc::invalid_graph,id,"support cache preview parent edge is invalid");
    result=tree.edge_at(edge).parent;return true;
  };
  const auto path=[&](uint64_t id,uint64_t end) noexcept {
    uint64_t steps{};
    while(id!=end){
      if(cancelled())return false;
      if(id==spr_no_id||steps++>=tree.live_node_count()||id>=tree.node_slots()||!tree.node_at(id).active)
        return fail(err,errc::invalid_graph,id,"support cache preview ancestor path is invalid");
      if(!checked_add(observed.support_cache_plan_ancestor_visits,1,observed.support_cache_plan_ancestor_visits))
        return fail(err,errc::overflow,id,"support cache ancestor visit count overflows");
      if(tree.node_at(id).child_count>=4&&!checked_add(frequency[size_t(id)],1,frequency[size_t(id)]))
        return fail(err,errc::overflow,id,"support cache request frequency overflows");
      if(!parent(id,id))return false;
    }
    return true;
  };
  radius_spr_detail::lateral_cursor cursor{tree,radius};radius_spr_detail::lateral_pair pair{};
  while(observed.support_cache_plan_pairs<limit){
    if(cancelled())return false;
    if(!cursor.next(pair))break;
    ++observed.support_cache_plan_pairs;uint64_t source_parent{},destination_parent{};
    if(!parent(pair.src,source_parent)||!parent(pair.dst,destination_parent))return false;
    if(tree.node_at(source_parent).child_count==2&&(pair.dst==source_parent||source_parent==destination_parent))continue;
    // The cursor's LCA separates both original paths; count the common suffix once.
    if(!path(source_parent,pair.lca)||!path(destination_parent,pair.lca)||!path(pair.lca,spr_no_id))return false;
  }
  uint64_t weights[fitch_support_cache_capacity]{};
  for(uint64_t id=0;id<tree.node_slots();++id){
    if(cancelled())return false;
    if(!frequency[size_t(id)])continue;
    uint64_t weight{};
    if(!checked_mul(frequency[size_t(id)],tree.node_at(id).child_count,weight))
      return fail(err,errc::overflow,id,"support cache frequency-degree weight overflows");
    size_t at{};while(at<plan.count&&(weights[at]>weight||(weights[at]==weight&&ids[at]<id)))++at;
    if(at>=requested)continue;
    if(plan.count<requested)++plan.count;
    for(auto i=plan.count-1;i>at;--i){ids[i]=ids[i-1];weights[i]=weights[i-1];}
    ids[at]=id;weights[at]=weight;
  }
  for(size_t i=0;i<plan.count;++i)if(!checked_add(observed.support_cache_plan_weight,weights[i],observed.support_cache_plan_weight))
    return fail(err,errc::overflow,0,"support cache selected weight overflows");
  // Keep every preview-selected row in place. Spare capacity covers expensive
  // ancestors outside the first packet without displacing its weighted picks.
  const auto preview_count=plan.count;
  if(preview_count<requested)for(uint64_t id=0;id<tree.node_slots();++id){
    if(cancelled())return false;
    const auto& node=tree.node_at(id);const auto degree=node.child_count;
    if(frequency[size_t(id)]||!node.active||node.kind==node_kind::leaf||degree<4)continue;
    size_t at=preview_count;
    while(at<plan.count&&(weights[at]>degree||(weights[at]==degree&&ids[at]<id)))++at;
    if(at>=requested)continue;
    if(plan.count<requested)++plan.count;
    for(auto i=plan.count-1;i>at;--i){ids[i]=ids[i-1];weights[i]=weights[i-1];}
    ids[at]=id;weights[at]=degree;
  }
  return true;
}
// One concrete epoch engine for ranked collection and uniform count/lookup.
bool prepare_packet_index(sampling_executor_impl& state,radius_spr_parallel_job& job,
    working_fitch_detail::scan_index& index,const working_fitch_detail::support_row_plan* plan,
    working_fitch_index_metrics& observed,error& err) noexcept {
  if(!index.prepare_begin(*job.lanes[0].working,job.algorithm,job.leaf_access,observed,err,plan,state.options.cancellation))return false;
  using preparation_lane=working_fitch_detail::scan_index::preparation_lane;
  preparation_lane lanes[64]{};const auto sites=index.preparation_sites();
  const size_t active=sites?(sites<job.lane_count?size_t(sites):job.lane_count):1;
  uint64_t begin{};
  for(size_t i=0;i<active;++i){auto& lane=lanes[i];lane.memory=job.lanes[i].memory;lane.begin=begin;
    begin+=sites/active+uint64_t(i<sites%active);lane.end=begin;
  }
  error admission_problem{};
  if(active==1)(void)index.prepare_range(lanes[0],lanes[0].problem,state.options.cancellation);
  else{
    auto reservation=state.domain.try_reserve(active,size_t(state.options.maximum_frame_bytes));
    const auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
      state.scope_root.data(),state.plan.scope.backing_bytes,state.plan.scope.alignment);
    if(!reservation||!region)admission_problem={errc::resource_limit,0,"scan Fitch preparation scope reservation failed"};
    else{
      auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*state.pool},ogi::move(*reservation),active);
      if(!scope)admission_problem={errc::resource_limit,0,"scan Fitch preparation scope creation failed"};
      else{
        ogi::stop_callback cancel{state.options.cancellation,[owner=&*scope]() noexcept {(void)owner->request_cancel();}};
        for(size_t i=0;i<active;++i){
          const auto submitted=scope->try_spawn([owner=&index,lane=lanes+i,token=state.options.cancellation](){
            return run_index_preparation_lane(owner,lane,token);
          });
          if(!submitted){admission_problem={errc::resource_limit,i,"scan Fitch preparation task admission failed"};
            (void)scope->request_cancel();break;}
        }
        scope->join();
      }
    }
    while(state.pool->drain_destroy(state.capacity)){}
  }
  const bool complete=index.prepare_finish(lanes,active,observed,err,state.options.cancellation);
  if(admission_problem.code!=errc::none){index.release();err=admission_problem;return false;}
  if(!complete){index.release();return false;}
  if(state.options.cancellation.stop_requested()){
    index.release();return fail(err,errc::unsupported,0,"scan Fitch preparation cancelled after joined ranges");
  }
  return true;
}

// Tasks/queries retire before overwrite; an explicit outer cohort index may
// survive close(), with every query binding and source filter already retired.
class packet_execution {
  sampling_executor_impl& state;
  radius_spr_ranked_packet_job& packet_job;
  radius_spr_parallel_job& job;
  sampling_spr_batch_metrics& metrics;
  error& err;
  radius_spr_parallel_report& report;
  radius_spr_collect_report& scan;
  radius_spr_ranked_packet_report& packets;
  const uint64_t started{clock_ns()};
  const bool indexed;
  radius_spr_walk_retained_packet_metrics* retained_{};
  uint64_t fork_slots_{};
  uint64_t allocations[64]{},copies[64]{},query_peaks[64]{};
  working_fitch_detail::scan_index owned_index_;
  working_fitch_detail::scan_index& shared_index;
  const bool borrowed_index_;
  radius_spr_detail::source_filter sources;
  working_fitch_detail::scan_index::query_lane local_bindings[64]{};
  working_fitch_detail::scan_index::query_lane* bindings;
  const bool borrowed_bindings_;
  const uint64_t completed_packet_limit_;
  const uint64_t max_scan_ns_;
  const bool seed_initial_score_;
  radius_spr_collect_report baseline{};
  uint64_t passes{};
  bool closed{};
 public:
  radius_spr_rank chosen[radius_spr_rank_capacity]{};
  uint64_t selected{},eligible{},witness_index{spr_no_id},processed_pairs{};
  radius_spr_candidate witness{};
  bool found{},prefix_limited{},budget_exhausted{};
  packet_execution(sampling_executor_impl& owner,radius_spr_ranked_packet_job& value,
      sampling_spr_batch_metrics& batch,error& problem,uint64_t admission,
      radius_spr_walk_retained_packet_metrics* retained=nullptr,uint64_t fork_slots=0,
      working_fitch_detail::scan_index* persistent=nullptr,
      working_fitch_detail::scan_index::query_lane* cohort=nullptr,uint64_t completed_limit=0,uint64_t max_scan_ns=0,
      bool seed_initial_score=false) noexcept
    :state{owner},packet_job{value},job{value.scan},metrics{batch},err{problem},report{job.report},
     scan{report.scan},packets{value.packets},indexed{job.operation.scoring==working_fitch_scoring::affected_ancestors},
     retained_{retained},fork_slots_{fork_slots},
     owned_index_{*job.lanes[0].memory},shared_index{persistent?*persistent:owned_index_},
     borrowed_index_{persistent!=nullptr},sources{*job.lanes[0].memory},
     bindings{cohort?cohort:local_bindings},borrowed_bindings_{cohort!=nullptr},completed_packet_limit_{completed_limit},max_scan_ns_{max_scan_ns},
     seed_initial_score_{seed_initial_score} {
    err={};metrics={};
    metrics.workers_requested=state.options.workers;metrics.aggregate_reserved_bytes=admission;
    for(size_t i=0;i<job.lane_count;++i){auto& lane=job.lanes[i];
      allocations[i]=lane.working_memory->allocation_count()+lane.memory->allocation_count();
      copies[i]=lane.working_memory->tracked_copy_bytes()+lane.memory->tracked_copy_bytes();
      lane.begin=lane.end=lane.initialize_ns=lane.allocation_delta=lane.copy_delta=0;
      lane.initialized=false;lane.status=sampling_job_status::pending;lane.problem={};lane.report={};
    }
    job.report={};job.problem={};job.status=sampling_job_status::running;packet_job.packets={};packet_job.checkpoint={};
    if(completed_limit||max_scan_ns){packet_job.checkpoint.attempted=true;packet_job.checkpoint.max_completed_packets=completed_limit;
      packet_job.checkpoint.max_scan_ns=max_scan_ns;}
    for(uint64_t i=0;i<job.max_moves;++i)job.ranks[i]={};
    report.trial_history=job.trial_history;report.source_policy=job.source_policy;report.reserved_bytes=admission;
    report.source_current_bytes=job.source->memory->current();
    report.controller_current_bytes=state.options.memory->current();scan.attempted=true;
  }
  ~packet_execution(){close();}
  bool stopped() noexcept {
    if(!state.options.cancellation.stop_requested())return false;
    scan.cancelled=true;
    fail(err,errc::unsupported,job.id,"ranked packet scan cancelled at a coordinator boundary");
    return true;
  }
  bool budget_boundary() noexcept {
    if(!max_scan_ns_||clock_ns()-started<max_scan_ns_)return false;
    budget_exhausted=true;prefix_limited=true;scan.incomplete=true;return true;
  }
  bool initialize_lane(size_t i) noexcept {
    if(!retained_)return radius_spr_collect_detail::initialize_parallel_lane(job,i,err);
    auto& lane=job.lanes[i];
    if(!lane.working->usable()){
      ++retained_->forks_attempted;auto options=job.options;options.memory=lane.working_memory;
      const auto began=clock_ns();lane.initialized=lane.working->initialize(*job.logical_work,options,err,{fork_slots_});
      lane.initialize_ns=clock_ns()-began;retained_->fork_ns=add(retained_->fork_ns,lane.initialize_ns);
      report.initialize_ns=add(report.initialize_ns,lane.initialize_ns);
      if(!lane.initialized){lane.status=sampling_job_status::failed;lane.problem=err;return false;}
      ++retained_->forks_completed;
    }else lane.initialized=true;
    ++report.initialized_lanes;return true;
  }
  bool prepare() noexcept {
    if(stopped()||!initialize_lane(0)||stopped())return false;
    uint64_t ids[fitch_support_cache_capacity]{};working_fitch_detail::support_row_plan row_plan{};
    working_fitch_index_metrics planning{};
    const bool prefix_plan=(completed_packet_limit_||max_scan_ns_)&&!retained_&&!job.logical_work;
    // Retained lanes fork the same runtime IDs before this first preview.
    // Later steps keep their selected rows and promoted counts, not a new plan.
    const bool retained_plan=retained_&&borrowed_index_&&!shared_index.prepared();
    const bool request_plan=(prefix_plan||retained_plan)&&indexed&&job.algorithm.trial_scoring==fitch_trial_scoring::dense_control&&job.algorithm.support_cache_rows&&
      job.source_policy==radius_spr_source_policy::all_nodes;
    const auto observe_plan=[&]() noexcept {
      scan.index.support_cache_request_planned=planning.support_cache_request_planned;
      scan.index.support_cache_plan_pairs=planning.support_cache_plan_pairs;
      scan.index.support_cache_plan_entries=planning.support_cache_plan_entries;
      scan.index.support_cache_plan_ancestor_visits=planning.support_cache_plan_ancestor_visits;
      scan.index.support_cache_plan_bytes=planning.support_cache_plan_bytes;
      scan.index.support_cache_plan_weight=planning.support_cache_plan_weight;
      scan.index.support_cache_plan_ns=planning.support_cache_plan_ns;
    };
    const auto preview=job.operation.pair_cap<job.candidate_capacity?job.operation.pair_cap:uint64_t(job.candidate_capacity);
    if(request_plan&&!plan_support_rows(*job.lanes[0].working,job.operation.radius,preview,job.algorithm.support_cache_rows,
        *state.options.memory,state.options.cancellation,ids,row_plan,planning,err)){
      observe_plan();scan.cancelled=state.options.cancellation.stop_requested();return false;
    }
    const bool reused=indexed&&shared_index.prepared();
    if(retained_&&indexed&&!reused)++retained_->cache_build_attempts;
    // Capture cold/seed classification before ranged fill marks the index
    // ready. CAP and candidate writes still belong to the following phase.
    const bool ranged=indexed&&!reused&&job.lane_count>1;
    working_fitch_index_metrics preparation{};
    const bool filled=!ranged||prepare_packet_index(state,job,shared_index,request_plan?&row_plan:nullptr,preparation,err);
    const bool prepared=filled&&radius_spr_collect_detail::prepare_ranked_packets(packet_job,state.options.cancellation,err,
      indexed?&shared_index:nullptr,&sources,retained_!=nullptr,ranged?nullptr:request_plan?&row_plan:nullptr,
      seed_initial_score_&&!reused);
    if(ranged){scan.index=preparation;scan.baseline_ns=add(scan.baseline_ns,preparation.prepare_ns);
      scan.query_ns=add(scan.query_ns,preparation.prepare_ns);}
    observe_plan();
    if(retained_&&indexed){
      if(reused){if(scan.baseline_scored)++retained_->cache_reuses;}
      else{cache_preparation_metrics(retained_->cache_preparation,scan.index);
        if(shared_index.prepared())++retained_->cache_builds;}
    }
    if(!prepared){scan.cancelled=scan.cancelled||
      (err.code==errc::unsupported&&state.options.cancellation.stop_requested());return false;}
    const auto active=scan.pairs<job.lane_count?size_t(scan.pairs):job.lane_count;
    const auto width=job.candidate_capacity<active?job.candidate_capacity:active;
    for(size_t i=1;i<(retained_?job.lane_count:width);++i)
      if(stopped()||!initialize_lane(i))return false;
    if(indexed)for(size_t i=0;i<width;++i){
      if(stopped())return false;
      auto& lane=job.lanes[i];
      if(!shared_index.bind_lane(*lane.working,*lane.memory,bindings[i],err)){
        lane.status=sampling_job_status::failed;lane.problem=err;return false;
      }
    }
    baseline=scan;return true;
  }
  bool run(packet_reduction mode,uint64_t threshold=0,uint64_t target=0) noexcept {
    if(passes++){
      scan=baseline;scan.query_count=scan.baseline_ns=scan.query_ns=scan.total_ns=0;scan.index={};
      report.enumeration_ns=report.initialize_ns=0;
    }
    packets={};packets.enumeration_complete=true;selected=eligible=processed_pairs=0;found=false;witness={};witness_index=spr_no_id;
    for(auto& rank:chosen)rank={};
    radius_spr_detail::lateral_cursor cursor{job.logical_work?*job.logical_work:*job.lanes[0].working,
                                            job.operation.radius,&sources};
    uint64_t begin{};
    while(begin<scan.pairs){
      if(stopped())return false;
      if(budget_boundary())return true;
      ++packets.attempted_packets;packets.last_begin=packets.last_end=begin;packets.last_batch={};
      report.active_lanes=0;
      for(size_t i=0;i<job.lane_count;++i){auto& lane=job.lanes[i];
        lane.begin=lane.end=0;lane.status=sampling_job_status::pending;lane.problem={};lane.report={};
      }
      for(size_t i=0;i<job.candidate_capacity;++i)job.candidates[i]={};
      const uint64_t remaining=scan.pairs-begin;
      const uint64_t size=remaining<job.candidate_capacity?remaining:job.candidate_capacity;
      for(uint64_t i=0;i<size;++i){
        if(stopped())return false;
        radius_spr_detail::lateral_pair pair{};
        if(!cursor.next(pair))return fail(err,errc::invalid_graph,begin+i,"ranked packet cursor ended before counted neighborhood");
        auto& candidate=job.candidates[size_t(i)];candidate.src=pair.src;candidate.dst=pair.dst;candidate.lca=pair.lca;
        ++packets.last_end;
        if(i+1>packets.peak_packet_pairs)packets.peak_packet_pairs=i+1;
      }
      const auto count=size<job.lane_count?size_t(size):job.lane_count;
      report.active_lanes=count;uint64_t offset{};
      for(size_t i=0;i<count;++i){auto& lane=job.lanes[i];lane.begin=begin+offset;
        offset+=size/count+uint64_t(i<size%count);lane.end=begin+offset;
      }
      if(stopped())return false;
      auto reservation=state.domain.try_reserve(count,size_t(state.options.maximum_frame_bytes));
      const auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
        state.scope_root.data(),state.plan.scope.backing_bytes,state.plan.scope.alignment);
      if(!reservation||!region)return fail(err,errc::resource_limit,job.id,"ranked packet scope reservation failed");
      auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*state.pool},ogi::move(*reservation),count);
      if(!scope)return fail(err,errc::resource_limit,job.id,"ranked packet scope preparation failed");
      auto& batch=packets.last_batch;batch.workers_requested=state.options.workers;
      batch.workers_used=count<state.options.workers?uint32_t(count):state.options.workers;
      batch.aggregate_reserved_bytes=report.reserved_bytes;batch.started=metrics.started=true;
      if(batch.workers_used>metrics.workers_used)metrics.workers_used=batch.workers_used;
      const auto began=clock_ns();error admission_problem{};
      {
        ogi::stop_callback cancel{state.options.cancellation,[owner=&*scope]() noexcept{(void)owner->request_cancel();}};
        for(size_t i=0;i<count;++i){const auto* binding=indexed?bindings+i:nullptr;
          const auto submitted=scope->try_spawn([owner=&job,i,binding,base=begin,token=state.options.cancellation,direct=retained_!=nullptr](){
            return run_radius_spr_parallel_job(owner,i,binding,token,base,direct);
          });
          if(!submitted){admission_problem={errc::resource_limit,begin,"ranked packet admission failed or cancelled"};
            (void)scope->request_cancel();break;}
          ++batch.submitted;
        }
        scope->join();
      }
      while(state.pool->drain_destroy(state.capacity)){}
      batch.total_ns=clock_ns()-began;metrics.total_ns=add(metrics.total_ns,batch.total_ns);
      scan.scan_ns=add(scan.scan_ns,batch.total_ns);size_t earliest=count;
      for(size_t i=0;i<count;++i){auto& lane=job.lanes[i];
        if(lane.status==sampling_job_status::pending)lane.status=sampling_job_status::cancelled;
        if(lane.status==sampling_job_status::succeeded)++batch.succeeded;
        else if(lane.status==sampling_job_status::failed){++batch.failed;if(earliest==count)earliest=i;}
        else{++batch.cancelled;scan.cancelled=true;}
        if(lane.report.index.query_workspace_bytes>query_peaks[i])query_peaks[i]=lane.report.index.query_workspace_bytes;
      }
      metrics.submitted=add(metrics.submitted,batch.submitted);metrics.succeeded=add(metrics.succeeded,batch.succeeded);
      metrics.failed=add(metrics.failed,batch.failed);metrics.cancelled=add(metrics.cancelled,batch.cancelled);
      if(!radius_spr_collect_detail::accumulate_parallel(job,err))return false;
      for(size_t i=0;i<count;++i)processed_pairs=add(processed_pairs,job.lanes[i].report.pairs);
      if(earliest!=count){err=job.lanes[earliest].problem;return false;}
      if(admission_problem.code!=errc::none){err=admission_problem;return false;}
      if(batch.cancelled)return fail(err,errc::unsupported,job.id,"ranked packet batch cancelled");
      const auto ranking=clock_ns();
      for(uint64_t i=0;i<size;++i){
        if(stopped()){scan.rank_ns=add(scan.rank_ns,clock_ns()-ranking);return false;}
        const auto& candidate=job.candidates[size_t(i)];
        if(mode==packet_reduction::ranked) {
          if(!radius_spr_collect_detail::rank_candidate(candidate,begin+i,scan.baseline_score,job.max_moves,chosen,selected,err)) {
            scan.rank_ns=add(scan.rank_ns,clock_ns()-ranking);return false;
          }
        } else if(radius_spr_collect_detail::uniform_eligible(candidate,scan.baseline_score,threshold)){
          if(mode==packet_reduction::count_eligible){
            ++eligible;
            if(!radius_spr_collect_detail::rank_candidate(candidate,begin+i,scan.baseline_score,1,chosen,selected,err)) {
              scan.rank_ns=add(scan.rank_ns,clock_ns()-ranking);return false;
            }
          }else if(eligible++==target){witness=candidate;witness_index=begin+i;found=true;}
        }
      }
      scan.rank_ns=add(scan.rank_ns,clock_ns()-ranking);++packets.completed_packets;begin+=size;
      // The final packet completes the neighborhood even if it overran time.
      if(begin<scan.pairs&&budget_boundary())return true;
      if(completed_packet_limit_&&packets.completed_packets==completed_packet_limit_&&begin<scan.pairs){
        // A fully joined/reduced scientific prefix, separate from full ranks.
        // Cancellation/publication gating remains with the outer request.
        prefix_limited=true;scan.incomplete=true;return true;
      }
      if(mode==packet_reduction::find_eligible&&found){scan.complete=begin==scan.pairs;return true;}
    }
    radius_spr_detail::lateral_pair extra{};
    if(cursor.next(extra))return fail(err,errc::invalid_graph,scan.pairs,"ranked packet cursor exceeded counted neighborhood");
    if(mode==packet_reduction::find_eligible)
      return fail(err,errc::invalid_graph,job.id,"bounded uniform eligible choice disappeared");
    scan.complete=true;return true;
  }
  void observe() noexcept {
    if(indexed){uint64_t workspace{};for(size_t i=0;i<job.lane_count;++i)workspace=add(workspace,query_peaks[i]);
      scan.index.query_workspace_bytes=workspace;const auto envelope=add(shared_index.retained_payload_bytes(),workspace);
      if(envelope>scan.index.workspace_bytes)scan.index.workspace_bytes=envelope;
    }
  }
  void close() noexcept {
    if(closed)return;
    observe();
    for(size_t i=0;i<job.lane_count;++i){
      if(borrowed_bindings_)bindings[i].retire_binding();else bindings[i]={};
    }
    if(!borrowed_index_)shared_index.release();
    sources.release();
    for(size_t i=0;i<job.lane_count;++i){auto& lane=job.lanes[i];
      lane.allocation_delta=lane.working_memory->allocation_count()+lane.memory->allocation_count()-allocations[i];
      lane.copy_delta=lane.working_memory->tracked_copy_bytes()+lane.memory->tracked_copy_bytes()-copies[i];
      scan.allocation_delta=add(scan.allocation_delta,lane.allocation_delta);scan.copy_delta=add(scan.copy_delta,lane.copy_delta);
    }
    scan.total_ns=clock_ns()-started;closed=true;
  }
};
} // namespace

static void observe_prefix_checkpoint(radius_spr_ranked_packet_job& packet_job,
    const packet_execution& execution,bool accepted) noexcept {
  const auto& scan=packet_job.scan.report.scan;auto& checkpoint=packet_job.checkpoint;
  checkpoint.completed_packets=packet_job.packets.completed_packets;checkpoint.counted_pairs=scan.pairs;
  checkpoint.scored_pairs=scan.scored_pairs;checkpoint.baseline_score=scan.baseline_score;
  checkpoint.baseline_ua_score=scan.baseline_ua_score;checkpoint.cancelled=scan.cancelled;
  checkpoint.scan_elapsed_ns=scan.total_ns;checkpoint.budget_exhausted=execution.budget_exhausted;
  if(accepted){checkpoint.prefix_limited=execution.prefix_limited;checkpoint.neighborhood_complete=!execution.prefix_limited;
    checkpoint.available=execution.selected!=0;if(checkpoint.available)checkpoint.best=execution.chosen[0];}
}

static bool run_ranked_packet_request(sampling_executor_impl& state,radius_spr_ranked_packet_job& packet_job,
    bool prefix,uint64_t max_completed_packets,sampling_spr_batch_metrics& metrics,error& err,uint64_t max_scan_ns=0) noexcept {
  auto& job=packet_job.scan;uint64_t admission{};bool error_safe{};error problem{};
  if(!radius_spr_collect_detail::check_ranked_packets(packet_job,metrics,err,error_safe,
      state.options.memory,state.options.aggregate_owned_bytes,admission,problem)){
    if(error_safe)err=problem;
    return false;
  }
  if(job.lane_count>state.capacity)
    return fail(err,errc::invalid_graph,job.id,"ranked packet executor capacity exceeded");
  if(prefix&&((!max_completed_packets&&!max_scan_ns)||job.max_moves!=1))
    return fail(err,errc::invalid_graph,job.id,"ranked prefix needs a positive packet limit or soft budget and strict K1");
  packet_execution execution{state,packet_job,metrics,err,admission,nullptr,0,nullptr,nullptr,
    prefix?max_completed_packets:0,prefix?max_scan_ns:0};
  const bool succeeded=execution.prepare()&&execution.run(packet_reduction::ranked);
  execution.close();const bool accepted=succeeded&&!execution.stopped();auto& scan=job.report.scan;
  if(prefix)observe_prefix_checkpoint(packet_job,execution,accepted);
  if(accepted){
    if(!execution.prefix_limited){for(uint64_t i=0;i<execution.selected;++i)job.ranks[i]=execution.chosen[i];scan.ranked_moves=execution.selected;}
    scan.complete=!execution.prefix_limited;job.status=sampling_job_status::succeeded;
  }else{scan.complete=false;job.problem=err;job.status=scan.cancelled&&!metrics.failed?sampling_job_status::cancelled:sampling_job_status::failed;}
  return accepted;
}
bool sampling_executor::run_radius_spr_ranked_packets(radius_spr_ranked_packet_job& packet_job,
    sampling_spr_batch_metrics& metrics,error& err) noexcept {
  return impl_&&impl_->ready&&run_ranked_packet_request(*impl_,packet_job,false,0,metrics,err);
}
bool sampling_executor::run_radius_spr_ranked_prefix(radius_spr_ranked_packet_job& packet_job,uint64_t max_completed_packets,
    sampling_spr_batch_metrics& metrics,error& err,uint64_t max_scan_ns) noexcept {
  return impl_&&impl_->ready&&run_ranked_packet_request(*impl_,packet_job,true,max_completed_packets,metrics,err,max_scan_ns);
}

namespace {
bool check_parallel_walk(radius_spr_walk_job& walk,radius_spr_parallel_job& parallel,
    sampling_spr_batch_metrics& metrics,error& err,const sampling_batch_options& options,
    size_t capacity,uint64_t& admission,const graph* current=nullptr,
    const load_options* refresh=nullptr,radius_spr_walk_trajectory_metrics* trajectory=nullptr,
    radius_spr_ranked_packet_job* packet=nullptr,radius_spr_walk_uniform_packet_metrics* uniform=nullptr,
    radius_spr_walk_retained_packet_metrics* retained=nullptr) noexcept {
  // Reject raw role collisions before either family's validator interprets owners.
  struct region{const void* data;uint64_t bytes;};
  const auto fits=[](region r){const auto p=reinterpret_cast<uintptr_t>(r.data);return r.data&&r.bytes<=__UINTPTR_MAX__-p;};
  const auto intersects=[](region a,region b){return overlap(a.data,a.bytes,b.data,b.bytes);};
  const region error_region{&err,sizeof(err)},metric_region{&metrics,sizeof(metrics)};
  if(current && current!=parallel.source)return false;
  if(packet&&(&packet->scan!=&parallel||!uniform))return false;
  // This is a coordinate binding, never another owner to interpret. Prove it
  // before either subordinate validator can dereference a supplied pointer.
  if(parallel.logical_work!=walk.working)return false;
  const region extra[]{{retained?static_cast<void*>(retained):uniform?static_cast<void*>(uniform):static_cast<void*>(trajectory),
    retained?sizeof(*retained):uniform?sizeof(*uniform):trajectory?sizeof(*trajectory):0},{refresh,refresh?sizeof(*refresh):0},
    {packet?&packet->packets:nullptr,packet?sizeof(packet->packets):0}};
  uint64_t wc{},ws{},pc{},pl{},pr{};
  if(!walk.working||!walk.memory||!walk.candidates||!walk.steps||!parallel.source||!parallel.lanes||!parallel.candidates||!parallel.ranks||
     !parallel.lane_count||parallel.lane_count>64||parallel.lane_count>capacity||
     !checked_mul(walk.candidate_capacity,sizeof(radius_spr_candidate),wc)||
     !checked_mul(walk.step_capacity,sizeof(radius_spr_walk_step),ws)||
     !checked_mul(parallel.candidate_capacity,sizeof(radius_spr_candidate),pc)||
     !checked_mul(parallel.lane_count,sizeof(radius_spr_parallel_lane),pl)||
     !checked_mul(parallel.rank_capacity,sizeof(radius_spr_rank),pr))return false;
  region a[]{{&walk,sizeof(walk)},{walk.working,sizeof(working_tree)},{walk.memory,sizeof(memory_budget)},
    {walk.candidates,wc},{walk.steps,ws}};
  region b[]{{&parallel,sizeof(parallel)},{parallel.source,sizeof(graph)},{parallel.lanes,pl},{parallel.candidates,pc},
    {parallel.ranks,pr},metric_region,{options.memory,sizeof(memory_budget)}};
  for(size_t i=0;i<5;++i){if(!fits(a[i])||intersects(error_region,a[i]))return false;
    for(size_t k=0;k<i;++k)if(intersects(a[i],a[k]))return false;
    for(size_t k=0;k<7;++k)if(!(i==3&&k==3&&a[i].data==b[k].data&&a[i].bytes==b[k].bytes)&&intersects(a[i],b[k]))return false;}
  for(size_t i=0;i<7;++i){if(!fits(b[i])||intersects(error_region,b[i]))return false;
    for(size_t k=0;k<i;++k)if(intersects(b[i],b[k]))return false;}
  for(size_t i=0;i<sizeof(extra)/sizeof(*extra);++i)if(extra[i].bytes){const auto r=extra[i];
    if(!fits(r)||intersects(error_region,r))return false;
    for(const auto& q:a)if(intersects(r,q))return false;
    for(const auto& q:b)if(intersects(r,q))return false;
    for(size_t k=0;k<i;++k)if(intersects(r,extra[k]))return false;
  }
  if(current&&(reinterpret_cast<uintptr_t>(refresh)%alignof(load_options)||
      reinterpret_cast<uintptr_t>(trajectory)%alignof(radius_spr_walk_trajectory_metrics)))return false;
  if(uniform&&reinterpret_cast<uintptr_t>(uniform)%alignof(radius_spr_walk_uniform_packet_metrics))return false;
  if(retained&&reinterpret_cast<uintptr_t>(retained)%alignof(radius_spr_walk_retained_packet_metrics))return false;
  if(reinterpret_cast<uintptr_t>(walk.working)%alignof(working_tree)||reinterpret_cast<uintptr_t>(walk.memory)%alignof(memory_budget)||
     reinterpret_cast<uintptr_t>(parallel.source)%alignof(graph)||reinterpret_cast<uintptr_t>(parallel.lanes)%alignof(radius_spr_parallel_lane))return false;
  // Prove cross-family raw worker roles before interpreting the MAIN owner.
  for(size_t i=0;i<parallel.lane_count;++i){const auto& l=parallel.lanes[i];
    region owned[]{{l.working,sizeof(working_tree)},{l.working_memory,sizeof(memory_budget)},{l.memory,sizeof(memory_budget)}};
    for(size_t k=0;k<3;++k){const auto& r=owned[k];if(!fits(r)||intersects(error_region,r))return false;
      for(size_t j=0;j<5;++j)if(!(k==2&&j==2&&r.data==walk.memory)&&intersects(r,a[j]))return false;
      for(const auto& q:b)if(intersects(r,q))return false;
      for(const auto& q:extra)if(intersects(r,q))return false;
    }
  }
  const graph* original=walk.working->source();
  auto* main_memory=walk.working->memory();
  region derived[3]{{original,original?sizeof(graph):0},{main_memory,main_memory?sizeof(memory_budget):0},{nullptr,0}};
  const auto derived_safe=[&](region r){
    if(!fits(r)||intersects(error_region,r))return false;
    for(const auto& q:extra)if(intersects(r,q))return false;
    for(const auto& q:a)if(intersects(r,q))return false;
    for(size_t k=0;k<7;++k)if(!(k==1&&r.data==parallel.source&&r.bytes==sizeof(graph))&&intersects(r,b[k]))return false;
    return true;
  };
  for(size_t i=0;i<2;++i)if(derived[i].data&&!derived_safe(derived[i]))return false;
  if(original){derived[2]={original->memory,original->memory?sizeof(memory_budget):0};
    if(derived[2].data&&!derived_safe(derived[2]))return false;}
  for(size_t i=0;i<parallel.lane_count;++i){const auto& l=parallel.lanes[i];
    region owned[]{{l.working,sizeof(working_tree)},{l.working_memory,sizeof(memory_budget)},{l.memory,sizeof(memory_budget)}};
    for(const auto& r:owned)for(const auto& q:derived)if(q.data&&intersects(r,q))return false;
  }
  // Source budget is still raw until its aliases with WALK storage are ruled out.
  if(parallel.source->memory){region r{parallel.source->memory,sizeof(memory_budget)};
    if(!fits(r)||intersects(error_region,r))return false;
    for(const auto& q:extra)if(intersects(r,q))return false;
    for(const auto& q:a)if(intersects(r,q))return false;
    if(original&&intersects(r,{original,sizeof(graph)}))return false;
    for(size_t k=0;k<7;++k)if(!(k==6&&r.data==b[k].data)&&intersects(r,b[k]))return false;
    for(size_t i=0;i<parallel.lane_count;++i){const auto& l=parallel.lanes[i];
      if(intersects(r,{l.working,sizeof(working_tree)})||intersects(r,{l.working_memory,sizeof(memory_budget)})||
         intersects(r,{l.memory,sizeof(memory_budget)}))return false;}
  }
  error problem{};uint64_t walk_admission{},parallel_admission{};bool output_safe{};
  if(!radius_spr_walk_detail::check_jobs(&walk,1,options.memory,options.aggregate_owned_bytes,walk_admission,problem,true,packet!=nullptr)){
    err=problem;return false;}
  const bool parallel_valid=packet
    ?radius_spr_collect_detail::check_ranked_packets(*packet,metrics,err,output_safe,options.memory,
       options.aggregate_owned_bytes,parallel_admission,problem,retained!=nullptr)
    :radius_spr_collect_detail::check_parallel(parallel,metrics,err,output_safe,options.memory,
       options.aggregate_owned_bytes,parallel_admission,problem);
  if(!parallel_valid){if(output_safe)err=problem;return false;}
  if(walk.continuation.enabled&&walk.continuation.initialized&&
     walk.continuation.source_policy!=parallel.source_policy)
    return fail(err,errc::invalid_graph,walk.id,"parallel WALK source policy differs from its continuation");
  if((!current&&!retained&&walk.operation.max_steps!=1)||parallel.status!=sampling_job_status::pending||
     parallel.logical_work!=walk.working||parallel.id!=walk.id||parallel.candidates!=walk.candidates||
     parallel.candidate_capacity!=walk.candidate_capacity||parallel.operation.radius!=walk.operation.radius||
     parallel.operation.pair_cap!=walk.operation.pair_cap||parallel.operation.scoring!=walk.scoring||
     parallel.leaf_access!=walk.leaf_access||parallel.max_moves!=1||parallel.mode!=radius_spr_collect_mode::ranked||
     parallel.algorithm.tile_sites!=walk.algorithm.tile_sites||parallel.algorithm.max_active_sites!=walk.algorithm.max_active_sites||
     parallel.algorithm.max_node_site_work!=walk.algorithm.max_node_site_work||parallel.algorithm.genome_access!=walk.algorithm.genome_access||
     parallel.algorithm.emission!=walk.algorithm.emission||parallel.algorithm.max_journal_entries!=walk.algorithm.max_journal_entries||
     parallel.algorithm.trial_scoring!=walk.algorithm.trial_scoring||
     parallel.algorithm.numeric_source_removal!=walk.algorithm.numeric_source_removal||
     (walk.algorithm.numeric_source_removal&&
       (parallel.algorithm.source_removal_reuse!=walk.algorithm.source_removal_reuse||
        parallel.algorithm.numeric_source_records!=walk.algorithm.numeric_source_records||
        parallel.algorithm.numeric_source_bytes!=walk.algorithm.numeric_source_bytes||
        parallel.algorithm.numeric_source_work!=walk.algorithm.numeric_source_work)))
    return fail(err,errc::invalid_graph,walk.id,current?
      "parallel WALK needs matching complete CURRENT scans":"parallel WALK needs one matching complete CURRENT scan");
  if(retained){uint64_t slots{},nodes{},edges{},tail{};
    if(current||refresh||!packet||!uniform||uniform!=&retained->execution||parallel.source!=walk.working->source())
      return fail(err,errc::invalid_graph,walk.id,"retained WALK needs its original source and packet output");
    if(!checked_add(walk.operation.max_steps,1,slots)||!checked_mul(slots,4,tail)||
       !checked_add(walk.working->node_slots(),slots,nodes)||!checked_add(walk.working->edge_slots(),tail,edges)||
       nodes>uint64_t(__INT64_MAX__)||edges>uint64_t(__INT64_MAX__)||
       nodes>__SIZE_MAX__/sizeof(spr_node)||nodes>__SIZE_MAX__/(2*sizeof(uint64_t))||edges>__SIZE_MAX__/sizeof(spr_edge))
      return fail(err,errc::overflow,walk.id,"retained WALK cohort stable history overflows");
  }
  if(walk.continuation.enabled&&walk.continuation.initialized&&walk.continuation.score_known&&
     (parallel.logical_score!=walk.continuation.score||parallel.logical_ua_score!=walk.continuation.ua_score))
    return fail(err,errc::invalid_graph,walk.id,"parallel WALK baseline differs from its continuation");
  memory_budget* writable[130]{walk.working->memory(),walk.memory};size_t writable_count=2;
  for(size_t i=0;i<parallel.lane_count;++i){writable[writable_count++]=parallel.lanes[i].working_memory;writable[writable_count++]=parallel.lanes[i].memory;}
  admission=0;
  for(size_t i=0;i<writable_count;++i){bool first=true;for(size_t k=0;k<i;++k)first=first&&writable[k]!=writable[i];
    if(first&&!checked_add(admission,writable[i]->limit(),admission))return fail(err,errc::overflow,i,"parallel WALK private limits overflow");}
  const memory_budget* borrowed[]{options.memory,walk.working->source()->memory,parallel.source->memory};
  for(size_t i=0;i<3;++i){bool first=true;for(size_t k=0;k<i;++k)first=first&&borrowed[k]!=borrowed[i];
    for(size_t k=0;k<writable_count;++k)first=first&&borrowed[i]!=writable[k];
    if(first&&!checked_add(admission,borrowed[i]->current(),admission))return fail(err,errc::overflow,i,"parallel WALK source limits overflow");}
  if(current){
    auto* scratch=current->memory;
    if(current==original||scratch==original->memory||scratch==options.memory||refresh->memory!=scratch||
       !refresh->workers||refresh->workers>256||
       (refresh->storage!=storage_backend::chain&&refresh->storage!=storage_backend::cdra)||
       (refresh->genomes!=genome_mode::shared&&refresh->genomes!=genome_mode::copied))
      return fail(err,errc::invalid_graph,walk.id,"parallel WALK needs independent mutable CURRENT scratch");
    for(size_t i=0;i<writable_count;++i)if(scratch==writable[i])
      return fail(err,errc::invalid_graph,walk.id,"parallel WALK CURRENT budget overlaps a writable owner");
    if(current->nodes.size()>refresh->max_nodes||current->edges.size()>refresh->max_edges)
      return fail(err,errc::resource_limit,walk.id,"parallel WALK FIRST CURRENT exceeds refresh limits");
    if(!checked_add(admission,scratch->limit()-scratch->current(),admission))
      return fail(err,errc::overflow,walk.id,"parallel WALK CURRENT limit overflows admission");
  }
  if(admission>options.aggregate_owned_bytes)return fail(err,errc::resource_limit,walk.id,"parallel WALK combined admission exceeded");

  return true;
}

void copy_walk_scan(radius_spr_report& logical,const radius_spr_collect_report& physical) noexcept {
  logical.attempted=physical.attempted;logical.baseline_scored=physical.baseline_scored;logical.complete=physical.complete;
  logical.incomplete=physical.incomplete;logical.cancelled=physical.cancelled;logical.baseline_score=logical.score=physical.baseline_score;
  logical.baseline_ua_score=logical.ua_score=physical.baseline_ua_score;
  logical.best_score=physical.baseline_score;logical.best_ua_score=physical.baseline_ua_score;
  logical.pairs=physical.pairs;logical.invalid_pairs=physical.invalid_pairs;logical.scored_pairs=physical.scored_pairs;
  logical.improving=physical.profitable_pairs;logical.ties=physical.ties;logical.worse=physical.worse;logical.query_count=physical.query_count;
  logical.baseline_ns=physical.baseline_ns;logical.query_ns=physical.query_ns;logical.total_ns=physical.total_ns;logical.index=physical.index;
}

bool parallel_walk_step(sampling_executor& executor,radius_spr_walk_job& walk,
    radius_spr_parallel_job& parallel,radius_spr_walk_step& step,
    sampling_spr_batch_metrics& metrics,uint64_t admission,error& err,ogi::stop_token stop) noexcept {
  const auto scan_started=clock_ns();const auto allocations=walk.memory->allocation_count()+walk.working->memory()->allocation_count();
  const auto copies=walk.memory->tracked_copy_bytes()+walk.working->memory()->tracked_copy_bytes();
  error problem{};
  const auto initial_nodes=walk.working->live_node_count(),initial_edges=walk.working->live_edge_count();
  const auto initial_node_slots=walk.working->node_slots(),initial_edge_slots=walk.working->edge_slots();
  const bool scanned=executor.run_radius_spr_parallel(parallel,metrics,problem);
  const auto& physical=parallel.report.scan;auto& logical=step.scan;
  copy_walk_scan(logical,physical);
  for(uint64_t i=0;i<logical.pairs;++i){const auto& candidate=walk.candidates[i];
    if(candidate.valid&&candidate.scored&&(candidate.score<logical.best_score||
       (logical.best_index!=spr_no_id&&candidate.score==logical.best_score&&
        (candidate.src<logical.src||(candidate.src==logical.src&&candidate.dst<logical.dst))))){
      logical.best_index=i;logical.best_score=candidate.score;logical.best_ua_score=candidate.ua_score;
      logical.src=candidate.src;logical.dst=candidate.dst;logical.lca=candidate.lca;
    }
  }
  step.scan.initial_nodes=initial_nodes;step.scan.initial_edges=initial_edges;
  step.scan.initial_node_slots=initial_node_slots;step.scan.initial_edge_slots=initial_edge_slots;
  bool complete=scanned;
  if(!scanned){walk.problem=problem;walk.status=parallel.status;}
  else if(walk.main_history==radius_spr_walk_main_history::all_trials)
    complete=radius_spr_walk_detail::history_trials(walk,step,stop);
  step.scan.live_nodes=walk.working->live_node_count();step.scan.live_edges=walk.working->live_edge_count();
  step.scan.node_slots=walk.working->node_slots();step.scan.edge_slots=walk.working->edge_slots();
  step.scan.allocation_delta=walk.memory->allocation_count()+walk.working->memory()->allocation_count()-allocations;
  step.scan.copy_delta=walk.memory->tracked_copy_bytes()+walk.working->memory()->tracked_copy_bytes()-copies;
  step.scan.scan_ns=clock_ns()-scan_started;
  metrics.aggregate_reserved_bytes=parallel.report.reserved_bytes=admission;
  if(!radius_spr_walk_detail::consume_scan(walk,step,complete,scan_started,stop)){err=walk.problem;return false;}
  return true;
}
void retire_walk_lanes(radius_spr_parallel_job& parallel) noexcept {
  for(size_t i=0;i<parallel.lane_count;++i){auto* work=parallel.lanes[i].working;
    work->~working_tree();::new(static_cast<void*>(work))working_tree{};
  }
}
bool refresh_walk_current(radius_spr_walk_job& walk,radius_spr_parallel_job& parallel,
    graph& current,const load_options& refresh,radius_spr_walk_trajectory_metrics& summary,
    radius_spr_walk_step& step,uint64_t step_started,ogi::stop_token stop,error& err) noexcept {
  // No scope/cache survives the preceding complete scan. Drop its WORK
  // borrowers before replacing their SOURCE in the same graph object.
  retire_walk_lanes(parallel);
  if(stop.stop_requested()){
    walk.status=sampling_job_status::cancelled;step.scan.cancelled=true;
    fail(walk.problem,errc::unsupported,walk.id,"parallel WALK cancelled before CURRENT refresh");
    (void)radius_spr_walk_detail::consume_scan(walk,step,false,step_started,stop);
    err=walk.problem;return false;
  }
  ++summary.refresh_attempted;
  const auto allocations=refresh.memory->allocation_count(),copies=refresh.memory->tracked_copy_bytes();
  const auto refreshed=clock_ns();compact_snapshot_metrics compact{};
  current.~graph();::new(static_cast<void*>(&current))graph{};
  const bool ready=snapshot_working_tree_compact(*walk.working,current,refresh,compact,walk.problem);
  summary.refresh_ns=add(summary.refresh_ns,clock_ns()-refreshed);
  summary.refresh_allocations=add(summary.refresh_allocations,refresh.memory->allocation_count()-allocations);
  summary.refresh_copy_bytes=add(summary.refresh_copy_bytes,refresh.memory->tracked_copy_bytes()-copies);
  if(compact.remap_bytes>summary.refresh_remap_bytes)summary.refresh_remap_bytes=compact.remap_bytes;
  if(!ready){walk.status=sampling_job_status::failed;
    (void)radius_spr_walk_detail::consume_scan(walk,step,false,step_started,stop);
    err=walk.problem;return false;
  }
  ++summary.refresh_completed;
  // The store's address is unchanged, but its old handle is not a binding
  // into the rebuilt owner. Always latch the newly emitted UA handle.
  parallel.options.root_boundary={&current.genome_storage,current.nodes[current.root].genome};
  parallel.logical_score=walk.report.score;parallel.logical_ua_score=walk.report.ua_score;
  parallel.status=sampling_job_status::pending;
  for(size_t n=0;n<parallel.lane_count;++n){auto& lane=parallel.lanes[n];
    lane={.working=lane.working,.working_memory=lane.working_memory,.memory=lane.memory};
  }
  return true;
}

} // namespace

bool sampling_executor::run_radius_spr_walk_step(radius_spr_walk_job& walk,radius_spr_parallel_job& parallel,
    sampling_spr_batch_metrics& metrics,error& err) noexcept {
  if(!impl_||!impl_->ready)return false;
  auto& state=*impl_;uint64_t admission{};
  if(!check_parallel_walk(walk,parallel,metrics,err,state.options,state.capacity,admission))return false;
  const auto started=clock_ns();err={};
  radius_spr_walk_detail::begin_segment(walk);
  if(walk.continuation.enabled)walk.continuation.source_policy=parallel.source_policy;
  radius_spr_walk_detail::segment_observation observed{walk,started};
  auto& step=walk.steps[0];radius_spr_walk_detail::begin_step(walk,step);
  if(!parallel_walk_step(*this,walk,parallel,step,metrics,admission,err,state.options.cancellation))return false;
  if(!walk.report.no_eligible&&!walk.report.worsening_budget_exhausted)walk.report.step_limit_reached=true;
  walk.status=sampling_job_status::succeeded;return true;
}

bool sampling_executor::run_radius_spr_walk_trajectory(radius_spr_walk_job& walk,
    radius_spr_parallel_job& parallel,graph& current,const load_options& refresh_options,
    radius_spr_walk_trajectory_metrics& summary,error& err) noexcept {
  if(!impl_||!impl_->ready)return false;
  auto& state=*impl_;sampling_spr_batch_metrics batch{};uint64_t admission{};
  if(!check_parallel_walk(walk,parallel,batch,err,state.options,state.capacity,admission,
      &current,&refresh_options,&summary))return false;
  const auto refresh=refresh_options;const auto started=clock_ns();err={};summary={};
  summary.workers_requested=state.options.workers;summary.aggregate_reserved_bytes=admission;
  struct elapsed{radius_spr_walk_trajectory_metrics& value;uint64_t began;
    ~elapsed(){value.total_ns=clock_ns()-began;}} total{summary,started};
  radius_spr_walk_detail::begin_segment(walk);
  if(walk.continuation.enabled)walk.continuation.source_policy=parallel.source_policy;
  radius_spr_walk_detail::segment_observation observed{walk,started};
  // These caller owners contain only this accepted execution's private work.
  // Cleanup precedes CURRENT destruction on every refresh and every return;
  // copied lane/report scalars remain available after their WORK is empty.
  struct lanes{radius_spr_parallel_job& value;~lanes(){retire_walk_lanes(value);}} cleanup{parallel};
  for(uint64_t i=0;i<walk.operation.max_steps;++i){auto& step=walk.steps[i];
    radius_spr_walk_detail::begin_step(walk,step);const auto step_started=clock_ns();
    if(i){
      if(!refresh_walk_current(walk,parallel,current,refresh,summary,step,step_started,
          state.options.cancellation,err))return false;
    }
    batch={};parallel.report={};parallel.problem={};
    ++summary.scan_calls;
    const bool complete=parallel_walk_step(*this,walk,parallel,step,batch,admission,err,state.options.cancellation);
    if(batch.workers_used>summary.workers_used)summary.workers_used=batch.workers_used;
    summary.submitted=add(summary.submitted,batch.submitted);summary.succeeded=add(summary.succeeded,batch.succeeded);
    summary.failed=add(summary.failed,batch.failed);summary.cancelled=add(summary.cancelled,batch.cancelled);
    summary.scan_ns=add(summary.scan_ns,parallel.report.scan.total_ns);
    if(!complete)return false;
    if(walk.report.no_eligible||walk.report.worsening_budget_exhausted){walk.status=sampling_job_status::succeeded;return true;}
    if(i+1==walk.operation.max_steps){
      // The concrete selection/replay leaf already committed. No refresh,
      // fallible operation or stop fence follows this terminal publication.
      walk.report.step_limit_reached=true;walk.status=sampling_job_status::succeeded;return true;
    }
  }
  return true;
}

namespace {
bool same_spr_move(const spr_result& a,const spr_result& b) noexcept {
  if(a.src!=b.src||a.dst!=b.dst||a.old_parent!=b.old_parent||a.old_destination_parent!=b.old_destination_parent||
     a.new_parent!=b.new_parent||a.bridge_child!=b.bridge_child||a.suppressed!=b.suppressed||
     a.removed_count!=b.removed_count||a.new_count!=b.new_count)return false;
  for(uint32_t i=0;i<a.removed_count;++i)if(a.removed_edges[i]!=b.removed_edges[i])return false;
  for(uint32_t i=0;i<a.new_count;++i)if(a.new_edges[i]!=b.new_edges[i])return false;
  return true;
}
bool promote_walk_cohort(radius_spr_parallel_job& parallel,const spr_result& prior,
    radius_spr_walk_retained_packet_metrics& metrics,ogi::stop_token stop,error& err,
    working_fitch_detail::scan_index* index=nullptr,uint64_t expected_score=0,uint64_t expected_ua=0,
    working_fitch_detail::scan_index::query_lane* scratch=nullptr) noexcept {
  ++metrics.promotions_attempted;const auto began=clock_ns();
  struct elapsed{radius_spr_walk_retained_packet_metrics& m;uint64_t began;
    ~elapsed(){m.promotion_ns=add(m.promotion_ns,clock_ns()-began);}} timed{metrics,began};
  for(size_t i=0;i<parallel.lane_count;++i){auto& work=*parallel.lanes[i].working;metrics.last_promotion_lane=i;
    const auto failed=[&]() noexcept {
      if(index)index->release();
      metrics.promotion_failed=true;metrics.failure_live_nodes=work.live_node_count();metrics.failure_live_edges=work.live_edge_count();
      metrics.failure_node_slots=work.node_slots();metrics.failure_edge_slots=work.edge_slots();return false;
    };
    if(stop.stop_requested()){fail(err,errc::unsupported,i,"retained WALK cancelled before cohort promotion");return failed();}
    spr_result move{};spr_trial_token token{};
    if(!work.begin_trial(prior.src,prior.dst,move,token,err))return failed();
    if(!same_spr_move(move,prior)){error unused{};(void)work.rollback_scratch_trial(token,unused);
      fail(err,errc::invalid_graph,i,"retained WALK cohort replay differs from MAIN");return failed();}
    if(!i&&index){
      ++metrics.cache_promotion_attempts;
      if(!index->promote_trial(work,move,parallel.algorithm,expected_score,expected_ua,metrics.cache_maintenance,err,scratch,stop)){
        const auto original=err;error unused{};(void)work.rollback_scratch_trial(token,unused);err=original;return failed();}
    }
    if(!work.commit_trial(token,err)){const auto original=err;error unused{};
      (void)work.rollback_trial(token,unused);err=original;return failed();}
    ++metrics.promoted_lanes;
    if(!i&&index)++metrics.cache_promotions;
  }
  ++metrics.promotions_completed;return true;
}
bool check_retained_prefix(sampling_executor_impl& state,working_tree& main,
    radius_spr_ranked_packet_job& packet,const radius_spr_retained_prefix_options& operation,
    radius_spr_retained_prefix_report& report,sampling_spr_batch_metrics& batch,uint64_t& admission,
    uint64_t& slots,error& err) noexcept {
  auto& job=packet.scan;
  if(job.logical_work!=&main||!job.lanes||!job.lane_count||job.lane_count>64)return false;
  const auto safe=[&](const void* at,uint64_t bytes) noexcept {
    const auto begin=reinterpret_cast<uintptr_t>(at);
    return at&&bytes<=__UINTPTR_MAX__-begin&&!overlap(&report,sizeof(report),at,bytes);
  };
  uint64_t pairs{},ranks{},lanes{};
  if(!checked_mul(job.candidate_capacity,sizeof(radius_spr_candidate),pairs)||
     !checked_mul(job.rank_capacity,sizeof(radius_spr_rank),ranks)||
     !checked_mul(job.lane_count,sizeof(radius_spr_parallel_lane),lanes)||
     !safe(&packet,sizeof(packet))||!safe(&main,sizeof(main))||!safe(&err,sizeof(err))||
     !safe(job.source,sizeof(graph))||!safe(state.options.memory,sizeof(memory_budget))||
     !safe(job.candidates,pairs)||!safe(job.ranks,ranks)||!safe(job.lanes,lanes)||
     reinterpret_cast<uintptr_t>(job.lanes)%alignof(radius_spr_parallel_lane))return false;
  for(size_t i=0;i<job.lane_count;++i){const auto& lane=job.lanes[i];
    if(!safe(lane.working,sizeof(working_tree))||!safe(lane.working_memory,sizeof(memory_budget))||
       !safe(lane.memory,sizeof(memory_budget)))return false;
  }
  bool error_safe{};error problem{};
  if(!radius_spr_collect_detail::check_ranked_packets(packet,batch,err,error_safe,state.options.memory,
      state.options.aggregate_owned_bytes,admission,problem,true)){
    if(error_safe)err=problem;
    return false;
  }
  auto* memory=main.memory();const auto* source=main.source();
  if(!safe(memory,sizeof(memory_budget))||!safe(source->memory,sizeof(memory_budget)))return false;
  if(!operation.max_commits||(!operation.packets_per_scan&&!operation.max_scan_ns)||job.max_moves!=1||
     job.operation.scoring!=working_fitch_scoring::affected_ancestors||job.lane_count>state.capacity)
    return fail(err,errc::invalid_graph,job.id,"retained prefix needs a positive commit limit, packets or a soft budget, indexed strict K1 and prepared lanes");
  if(memory==state.options.memory||memory==source->memory)
    return fail(err,errc::invalid_graph,job.id,"retained prefix MAIN needs a distinct private budget");
  uint64_t nodes{},edges{},tail{};
  if(!checked_add(operation.max_commits,1,slots)||!checked_mul(slots,4,tail)||
     !checked_add(main.node_slots(),slots,nodes)||!checked_add(main.edge_slots(),tail,edges)||
     nodes>uint64_t(__INT64_MAX__)||edges>uint64_t(__INT64_MAX__)||nodes>__SIZE_MAX__/sizeof(spr_node)||
     nodes>__SIZE_MAX__/(2*sizeof(uint64_t))||edges>__SIZE_MAX__/sizeof(spr_edge))
    return fail(err,errc::overflow,job.id,"retained prefix growth plan overflows");
  // The subordinate checker charged MAIN CURRENT as a logical input. It is
  // mutable here, so replace that charge with its full explicit private LIMIT.
  if(!checked_add(admission,memory->limit()-memory->current(),admission))
    return fail(err,errc::overflow,job.id,"retained prefix MAIN reservation overflows");
  if(admission>state.options.aggregate_owned_bytes)
    return fail(err,errc::resource_limit,job.id,"retained prefix combined private limits exceed admission");
  return true;
}

bool retained_prefix(sampling_executor_impl& state,working_tree& main,radius_spr_ranked_packet_job& packet,
    const radius_spr_retained_prefix_options& requested,radius_spr_retained_prefix_report& report,error& err) noexcept {
  const auto operation=requested;sampling_spr_batch_metrics batch{};uint64_t admission{},slots{};
  if(!check_retained_prefix(state,main,packet,operation,report,batch,admission,slots,err))return false;
  report={};report.attempted=true;report.reserved_bytes=admission;report.max_scan_ns=operation.max_scan_ns;
  packet.checkpoint={};err={};const auto began=clock_ns();
  auto& parallel=packet.scan;auto& cohort=report.cohort;auto& execution=cohort.execution.trajectory;
  parallel.report={};parallel.problem={};packet.packets={};
  cohort.cache_policy=radius_spr_walk_cache_policy::incremental;
  execution.workers_requested=state.options.workers;execution.aggregate_reserved_bytes=admission;
  struct total{radius_spr_retained_prefix_report& report;uint64_t began;
    ~total(){report.total_ns=clock_ns()-began;report.scan_elapsed_ns=report.total_ns;
      report.cohort.execution.trajectory.total_ns=report.total_ns;
      const auto& c=report.cohort;uint64_t cells=add(c.cache_preparation.support_cache_build_cells,report.support_cache_query_cells);
      cells=add(cells,c.cache_maintenance.work.support_cache_query_cells);cells=add(cells,c.cache_maintenance.support_cache_write_cells);
      report.support_cache_copy_bytes=cells>__UINT64_MAX__/(4*sizeof(uint64_t))?__UINT64_MAX__:cells*(4*sizeof(uint64_t));}
  } timed{report,began};
  struct lanes{radius_spr_parallel_job& job;~lanes(){retire_walk_lanes(job);}} cleanup{parallel};
  working_fitch_detail::scan_index persistent{*parallel.lanes[0].memory,operation.max_commits};
  working_fitch_detail::scan_index::query_lane scratch[64]{};
  bool promote{};
  const auto failed=[&]() noexcept {
    report.cancelled=report.cancelled||parallel.report.scan.cancelled||
      (err.code==errc::unsupported&&state.options.cancellation.stop_requested());
    packet.checkpoint.available=false;report.last_checkpoint.available=false;
    parallel.status=report.cancelled&&!batch.failed?sampling_job_status::cancelled:sampling_job_status::failed;
    parallel.problem=err;return false;
  };
  const auto budget_expired=[&]() noexcept {
    return operation.max_scan_ns&&clock_ns()-began>=operation.max_scan_ns;
  };
  const auto budget_stop=[&]() noexcept {
    if(state.options.cancellation.stop_requested()){
      report.cancelled=true;fail(err,errc::unsupported,parallel.id,"retained prefix cancelled at a soft-budget boundary");return failed();
    }
    report.budget_exhausted=true;parallel.status=sampling_job_status::succeeded;parallel.problem={};return true;
  };
  for(uint64_t scan_number=0;scan_number<operation.max_commits;++scan_number){
    if(operation.max_scan_ns&&state.options.cancellation.stop_requested()){
      report.cancelled=true;fail(err,errc::unsupported,parallel.id,"retained prefix cancelled at a coordinator boundary");return failed();
    }
    if(budget_expired())return budget_stop();
    if(promote&&!promote_walk_cohort(parallel,report.last_move,cohort,state.options.cancellation,err,
        &persistent,report.score,report.ua_score,scratch))return failed();
    // A zero phase allowance disables its timer, so never pass an exhausted
    // trajectory's remaining allowance down as zero.
    uint64_t remaining{};
    if(operation.max_scan_ns){
      const auto elapsed=clock_ns()-began;
      if(elapsed>=operation.max_scan_ns)return budget_stop();
      remaining=operation.max_scan_ns-elapsed;
    }
    ++report.attempted_scans;++execution.scan_calls;
    bool accepted{};
    {
      packet_execution phase{state,packet,batch,err,admission,&cohort,slots,&persistent,scratch,
        operation.packets_per_scan,remaining,!report.score_known};
      const bool prepared=phase.prepare();
      if(prepared&&!report.score_known){
        const auto& scan=parallel.report.scan;
        report.score_known=true;report.initial_score=report.score=scan.baseline_score;
        report.initial_ua_score=report.ua_score=scan.baseline_ua_score;
        parallel.logical_score=report.score;parallel.logical_ua_score=report.ua_score;
      }
      const bool scanned=prepared&&phase.run(packet_reduction::ranked);
      phase.close();accepted=scanned&&!phase.stopped();
      observe_prefix_checkpoint(packet,phase,accepted);report.last_checkpoint=packet.checkpoint;
    }
    // Aggregate only actual scan work; maintenance remains in cohort.
    auto& scan=parallel.report.scan;
    report.counted_pairs=add(report.counted_pairs,scan.pairs);report.scored_pairs=add(report.scored_pairs,scan.scored_pairs);
    report.invalid_pairs=add(report.invalid_pairs,scan.invalid_pairs);report.profitable_pairs=add(report.profitable_pairs,scan.profitable_pairs);
    report.ties=add(report.ties,scan.ties);report.worse=add(report.worse,scan.worse);
    report.index_node_site_cells=add(report.index_node_site_cells,scan.index.node_site_cells);
    report.index_edge_site_cells=add(report.index_edge_site_cells,scan.index.edge_site_cells);
    if(!working_fitch_detail::accumulate_sparse_metrics(report.sparse_queries,scan.index,err))return failed();
    report.support_cache_query_cells=add(report.support_cache_query_cells,scan.index.support_cache_query_cells);
    report.support_cache_delta_cells=add(report.support_cache_delta_cells,scan.index.support_cache_delta_cells);
    report.attempted_packets=add(report.attempted_packets,packet.packets.attempted_packets);
    report.completed_packets=add(report.completed_packets,packet.packets.completed_packets);
    cohort.execution.scan_packets=add(cohort.execution.scan_packets,packet.packets.attempted_packets);
    cohort.execution.physical_queries=add(cohort.execution.physical_queries,scan.query_count);
    execution.submitted=add(execution.submitted,batch.submitted);execution.succeeded=add(execution.succeeded,batch.succeeded);
    execution.failed=add(execution.failed,batch.failed);execution.cancelled=add(execution.cancelled,batch.cancelled);
    execution.scan_ns=add(execution.scan_ns,batch.total_ns);
    if(batch.workers_used>execution.workers_used)execution.workers_used=batch.workers_used;
    if(!accepted)return failed();
    ++report.completed_scans;parallel.status=sampling_job_status::succeeded;
    scan.complete=!packet.checkpoint.prefix_limited;
    if(!packet.checkpoint.available){
      report.converged=packet.checkpoint.neighborhood_complete;
      if(!report.converged&&(packet.checkpoint.budget_exhausted||budget_expired()))return budget_stop();
      report.prefix_no_improvement=packet.checkpoint.prefix_limited;return true;
    }
    const auto best=packet.checkpoint.best;radius_spr_detail::replay_result replay{};
    if(!radius_spr_detail::replay(main,best.src,best.dst,parallel.id,replay,err,state.options.cancellation)){
      report.cancelled=replay.cancelled;return failed();
    }
    report.last_move=replay.move;report.score=best.score;report.ua_score=best.ua_score;
    ++report.committed_moves;parallel.logical_score=report.score;parallel.logical_ua_score=report.ua_score;promote=true;
    if(packet.checkpoint.budget_exhausted||budget_expired())report.budget_exhausted=true;
    if(report.committed_moves==operation.max_commits){report.commit_limit_reached=true;return true;}
    if(report.budget_exhausted)return budget_stop();
  }
  return true;
}

bool uniform_packet_walk(sampling_executor_impl& state,radius_spr_walk_job& walk,
    radius_spr_ranked_packet_job& packets,graph* current,const load_options* refresh_options,
    radius_spr_walk_uniform_packet_metrics& summary,error& err,
    radius_spr_walk_retained_packet_metrics* retained=nullptr,
    radius_spr_walk_cache_policy cache_policy=radius_spr_walk_cache_policy::rebuild) noexcept {
  auto& parallel=packets.scan;sampling_spr_batch_metrics batch{};uint64_t admission{};
  if(!check_parallel_walk(walk,parallel,batch,err,state.options,state.capacity,admission,
      current,refresh_options,&summary.trajectory,&packets,&summary,retained))return false;
  if((cache_policy!=radius_spr_walk_cache_policy::rebuild&&cache_policy!=radius_spr_walk_cache_policy::incremental)||
     (cache_policy==radius_spr_walk_cache_policy::incremental&&(!retained||walk.scoring!=working_fitch_scoring::affected_ancestors)))
    return fail(err,errc::invalid_graph,walk.id,"incremental retained cache requires affected_ancestors scoring");
  const auto refresh=refresh_options?*refresh_options:load_options{};const auto started=clock_ns();err={};
  if(retained){*retained={};retained->cache_policy=cache_policy;}
  summary={};
  auto& execution=summary.trajectory;execution.workers_requested=state.options.workers;
  execution.aggregate_reserved_bytes=admission;
  struct elapsed{radius_spr_walk_uniform_packet_metrics& out;radius_spr_walk_job& job;uint64_t began;
    ~elapsed(){out.trajectory.total_ns=clock_ns()-began;out.physical_queries=add(job.report.query_count,out.lookup_queries);}
  } total{summary,walk,started};
  radius_spr_walk_detail::begin_segment(walk);
  if(walk.continuation.enabled)walk.continuation.source_policy=parallel.source_policy;
  radius_spr_walk_detail::segment_observation observed{walk,started};
  struct lanes{radius_spr_parallel_job& job;~lanes(){retire_walk_lanes(job);}} cleanup{parallel};
  // Declared after WORK cleanup: cache storage retires before its WORK owner.
  working_fitch_detail::scan_index persistent{*parallel.lanes[0].memory,
    cache_policy==radius_spr_walk_cache_policy::incremental?walk.operation.max_steps:0};
  auto* retained_index=cache_policy==radius_spr_walk_cache_policy::incremental?&persistent:nullptr;
  // Private capacity survives step boundaries, while every index/WORK borrow
  // retires after task joins. Destruction precedes both index and WORK cleanup.
  working_fitch_detail::scan_index::query_lane cohort_scratch[64]{};
  for(uint64_t i=0;i<walk.operation.max_steps;++i){auto& step=walk.steps[i];
    radius_spr_walk_detail::begin_step(walk,step);const auto step_started=clock_ns();
    if(i){
      if(retained){
        if(!promote_walk_cohort(parallel,walk.steps[i-1].move,*retained,state.options.cancellation,err,
            retained_index,walk.report.score,walk.report.ua_score,cohort_scratch)){
          walk.problem=err;walk.status=state.options.cancellation.stop_requested()?sampling_job_status::cancelled:sampling_job_status::failed;
          step.cancelled=walk.status==sampling_job_status::cancelled;
          (void)radius_spr_walk_detail::consume_choice(walk,step,false,step_started,state.options.cancellation);return false;
        }
        parallel.logical_score=walk.report.score;parallel.logical_ua_score=walk.report.ua_score;
      }else if(!refresh_walk_current(walk,parallel,*current,refresh,execution,step,step_started,
          state.options.cancellation,err))return false;
    }
    ++execution.scan_calls;summary.last_lookup=false;const auto scan_started=clock_ns();
    const auto allocations=walk.memory->allocation_count()+walk.working->memory()->allocation_count();
    const auto copies=walk.memory->tracked_copy_bytes()+walk.working->memory()->tracked_copy_bytes();
    bool ready{};
    {
      packet_execution phase{state,packets,batch,err,admission,retained,retained?walk.operation.max_steps+1:0,
        retained_index,retained?cohort_scratch:nullptr};
      ready=phase.prepare()&&phase.run(packet_reduction::count_eligible,walk.operation.accept_threshold);
      phase.observe();copy_walk_scan(step.scan,parallel.report.scan);
      step.scan.initial_nodes=step.scan.live_nodes=walk.working->live_node_count();
      step.scan.initial_edges=step.scan.live_edges=walk.working->live_edge_count();
      step.scan.initial_node_slots=step.scan.node_slots=walk.working->node_slots();
      step.scan.initial_edge_slots=step.scan.edge_slots=walk.working->edge_slots();
      step.scan.allocation_delta=walk.memory->allocation_count()+walk.working->memory()->allocation_count()-allocations;
      step.scan.copy_delta=walk.memory->tracked_copy_bytes()+walk.working->memory()->tracked_copy_bytes()-copies;
      step.scan.scan_ns=clock_ns()-scan_started;
      if(phase.selected){const auto& best=phase.chosen[0];step.scan.best_index=best.candidate_index;
        step.scan.best_score=best.score;step.scan.best_ua_score=best.ua_score;
        step.scan.src=best.src;step.scan.dst=best.dst;step.scan.lca=best.lca;}
      summary.scan_packets=add(summary.scan_packets,packets.packets.attempted_packets);
      if(ready){step.eligible=phase.eligible;const auto selection_started=clock_ns();
        if(step.eligible){
          ready=!phase.stopped()&&radius_spr_walk_detail::select(walk,step,state.options.cancellation);
          if(ready){
            ++summary.lookup_attempted;summary.last_lookup=true;const auto lookup_started=clock_ns();
            ready=phase.run(packet_reduction::find_eligible,walk.operation.accept_threshold,step.chosen_ordinal);
            summary.lookup_ns=add(summary.lookup_ns,clock_ns()-lookup_started);
            summary.lookup_packets=add(summary.lookup_packets,packets.packets.attempted_packets);
            summary.lookup_pairs=add(summary.lookup_pairs,phase.processed_pairs);
            summary.lookup_scored_pairs=add(summary.lookup_scored_pairs,parallel.report.scan.scored_pairs);
            summary.lookup_queries=add(summary.lookup_queries,parallel.report.scan.query_count);
            if(ready){++summary.lookup_completed;const auto& chosen=phase.witness;
              step.chosen_index=phase.witness_index;step.src=chosen.src;step.dst=chosen.dst;step.lca=chosen.lca;
              step.chosen_score=chosen.score;step.chosen_ua_score=chosen.ua_score;step.selected=true;
              if(chosen.score>step.scan.baseline_score)step.worsening_delta=chosen.score-step.scan.baseline_score;
            }
          }
        }
        step.selection_ns=clock_ns()-selection_started;
      }
      phase.close();
    }
    // Cache/filter/query borrows ended. Compact mode also drops CURRENT's
    // WORK borrowers; retained forks borrow only the immutable original base.
    if(!retained)retire_walk_lanes(parallel);
    if(!ready&&err.code==errc::none)err=walk.problem;
    parallel.status=ready?sampling_job_status::succeeded:
      (parallel.report.scan.cancelled||step.cancelled)&&!batch.failed?sampling_job_status::cancelled:sampling_job_status::failed;
    parallel.problem=ready?error{}:err;
    if(batch.workers_used>execution.workers_used)execution.workers_used=batch.workers_used;
    execution.submitted=add(execution.submitted,batch.submitted);execution.succeeded=add(execution.succeeded,batch.succeeded);
    execution.failed=add(execution.failed,batch.failed);execution.cancelled=add(execution.cancelled,batch.cancelled);
    execution.scan_ns=add(execution.scan_ns,batch.total_ns);
    if(!ready){
      walk.problem=err;walk.status=parallel.status;step.cancelled=step.cancelled||parallel.report.scan.cancelled;
    }
    if(!radius_spr_walk_detail::consume_choice(walk,step,ready,scan_started,state.options.cancellation)){
      err=walk.problem;return false;
    }
    if(walk.report.no_eligible||walk.report.worsening_budget_exhausted){walk.status=sampling_job_status::succeeded;return true;}
    if(i+1==walk.operation.max_steps){walk.report.step_limit_reached=true;walk.status=sampling_job_status::succeeded;return true;}
  }
  return true;
}
} // namespace
bool sampling_executor::run_radius_spr_retained_prefix(working_tree& main,radius_spr_ranked_packet_job& packet,
    const radius_spr_retained_prefix_options& operation,radius_spr_retained_prefix_report& report,error& err) noexcept {
  return impl_&&impl_->ready&&retained_prefix(*impl_,main,packet,operation,report,err);
}
bool sampling_executor::run_radius_spr_walk_uniform_packets(radius_spr_walk_job& walk,
    radius_spr_ranked_packet_job& packets,graph& current,const load_options& refresh,
    radius_spr_walk_uniform_packet_metrics& summary,error& err) noexcept {
  return impl_&&impl_->ready&&uniform_packet_walk(*impl_,walk,packets,&current,&refresh,summary,err);
}
bool sampling_executor::run_radius_spr_walk_retained_uniform_packets(radius_spr_walk_job& walk,
    radius_spr_ranked_packet_job& packets,radius_spr_walk_retained_packet_metrics& summary,error& err) noexcept {
  return impl_&&impl_->ready&&uniform_packet_walk(*impl_,walk,packets,nullptr,nullptr,summary.execution,err,&summary);
}
bool sampling_executor::run_radius_spr_walk_retained_uniform_packets(radius_spr_walk_job& walk,
    radius_spr_ranked_packet_job& packets,radius_spr_walk_cache_policy policy,
    radius_spr_walk_retained_packet_metrics& summary,error& err) noexcept {
  return impl_&&impl_->ready&&uniform_packet_walk(*impl_,walk,packets,nullptr,nullptr,summary.execution,err,&summary,policy);
}

bool sampling_executor::run_radius_spr_walk(radius_spr_walk_job* jobs, size_t count,
                                              sampling_spr_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || !count || count > impl_->capacity)
    return fail(err, errc::invalid_graph, 0, "radius walk executor unprepared or capacity exceeded");
  auto& state = *impl_; metrics.workers_requested = state.options.workers;
  metrics.workers_used = count < state.options.workers ? uint32_t(count) : state.options.workers;
  if (!radius_spr_walk_detail::check_jobs(jobs, count, state.options.memory, state.options.aggregate_owned_bytes,
                                             metrics.aggregate_reserved_bytes, err)) return false;
  auto reservation = state.domain.try_reserve(count, size_t(state.options.maximum_frame_bytes));
  const auto region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
      state.scope_root.data(), state.plan.scope.backing_bytes, state.plan.scope.alignment);
  if (!reservation || !region) return fail(err, errc::resource_limit, 0, "radius walk scope reservation failed");
  auto scope = scope_type::try_prepare(*region, ogi::executor_ref{*state.pool}, ogi::move(*reservation), count);
  if (!scope) return fail(err, errc::resource_limit, 0, "radius walk scope preparation failed");
  metrics.started = true; const auto started = clock_ns(); error admission_problem{};
  for (size_t i = 0; i < count; ++i) { jobs[i].report = {}; jobs[i].problem = {}; }
  {
    ogi::stop_callback cancel{state.options.cancellation, [owner = &*scope]() noexcept { (void)owner->request_cancel(); }};
    for (size_t i = 0; i < count; ++i) {
      const auto submitted = scope->try_spawn([job = jobs + i, token = state.options.cancellation]() {
        return run_radius_spr_walk_job(job, token);
      });
      if (!submitted) {
        admission_problem = {errc::resource_limit, i, "radius walk admission failed or cancelled"};
        (void)scope->request_cancel(); break;
      }
      ++metrics.submitted;
    }
    scope->join();
  }
  while (state.pool->drain_destroy(state.capacity)) {}
  metrics.total_ns = clock_ns() - started; size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    if (job.status == sampling_job_status::pending) {
      job.status = sampling_job_status::cancelled; job.report.cancelled = true;
    }
    if (job.status == sampling_job_status::succeeded) ++metrics.succeeded;
    else if (job.status == sampling_job_status::failed) {
      ++metrics.failed; if (earliest == count || job.id < jobs[earliest].id) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err, errc::unsupported, 0, "radius walk batch cancelled");
  return true;
}

bool sampling_executor::run_scored_spr(scored_spr_job* jobs,size_t count,
    scored_spr_batch_metrics& metrics,error& err) noexcept {
  err={};metrics={};
  if(!impl_||!impl_->ready||!count||count>impl_->capacity)
    return fail(err,errc::invalid_graph,0,"scored-SPR executor unprepared or capacity exceeded");
  auto& state=*impl_;metrics.workers_requested=state.options.workers;
  if(!scored_spr_detail::check_jobs(jobs,count,state.options.memory,state.options.aggregate_owned_bytes,
      metrics.aggregate_reserved_bytes,err))return false;
  auto reservation=state.domain.try_reserve(count,size_t(state.options.maximum_frame_bytes));
  auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
    state.scope_root.data(),state.plan.scope.backing_bytes,state.plan.scope.alignment);
  if(!reservation||!region)return fail(err,errc::resource_limit,0,"scored-SPR scope reservation failed");
  auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*state.pool},ogi::move(*reservation),count);
  if(!scope)return fail(err,errc::resource_limit,0,"scored-SPR scope preparation failed");
  metrics.workers_used=count<state.options.workers?uint32_t(count):state.options.workers;
  const auto began=clock_ns();error admission{};
  for(size_t i=0;i<count;++i){jobs[i].metrics={};jobs[i].problem={};}
  {
    ogi::stop_callback cancel{state.options.cancellation,[owner=&*scope]() noexcept{(void)owner->request_cancel();}};
    for(size_t i=0;i<count;++i){
      const auto submitted=scope->try_spawn([job=jobs+i,token=state.options.cancellation](){return run_scored_spr_job(job,token);});
      if(!submitted){admission={errc::resource_limit,i,"scored-SPR admission failed or cancelled"};(void)scope->request_cancel();break;}
      ++metrics.submitted;
    }
    scope->join();
  }
  while(state.pool->drain_destroy(state.capacity)){}
  metrics.batch_ns=clock_ns()-began;size_t earliest=count;
  const auto account=[&](const memory_budget& b){
    metrics.owned_live_bytes=add(metrics.owned_live_bytes,b.current());
    metrics.owned_peak_upper_bound_bytes=add(metrics.owned_peak_upper_bound_bytes,b.peak());
    metrics.scratch_peak_upper_bound_bytes=add(metrics.scratch_peak_upper_bound_bytes,b.scratch_peak());
    metrics.allocation_count=add(metrics.allocation_count,b.allocation_count());
    metrics.tracked_copy_bytes=add(metrics.tracked_copy_bytes,b.tracked_copy_bytes());
  };
  account(*state.options.memory);if(jobs[0].incumbent->memory!=state.options.memory)account(*jobs[0].incumbent->memory);
  for(size_t i=0;i<count;++i){auto& j=jobs[i];account(*j.options.snapshot.memory);account(*j.options.output.memory);
    if(j.status==scored_spr_status::pending){j.status=scored_spr_status::cancelled;
      j.problem=admission.code!=errc::none?admission:error{errc::unsupported,j.id,"scored-SPR candidate was not entered"};}
    if(j.status==scored_spr_status::scored){++metrics.scored;++metrics.succeeded;}
    else if(j.status==scored_spr_status::exhausted){++metrics.exhausted;++metrics.succeeded;}
    else if(j.status==scored_spr_status::failed){++metrics.failed;if(earliest==count)earliest=i;}
    else ++metrics.cancelled;
  }
  if(earliest!=count){err=jobs[earliest].problem;return false;}
  if(admission.code!=errc::none){err=admission;return false;}
  return !metrics.cancelled||fail(err,errc::unsupported,0,"scored-SPR batch cancelled");
}

bool sampling_executor::run_merge_preparation(merge_preparation_job* jobs, size_t count,
                                              merge_preparation_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || !count || count > impl_->capacity)
    return fail(err, errc::invalid_graph, 0, "merge preparation executor unprepared or capacity exceeded");
  auto& state = *impl_; metrics.workers_requested = state.options.workers;
  metrics.workers_used = count < state.options.workers ? uint32_t(count) : state.options.workers;
  if (!merge_preparation_detail::check_jobs(jobs, count, state.options.memory,
        state.options.aggregate_owned_bytes, metrics.aggregate_reserved_bytes, err)) return false;
  auto reservation = state.domain.try_reserve(count, size_t(state.options.maximum_frame_bytes));
  const auto region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
      state.scope_root.data(), state.plan.scope.backing_bytes, state.plan.scope.alignment);
  if (!reservation || !region) return fail(err, errc::resource_limit, 0, "merge preparation scope reservation failed");
  auto scope = scope_type::try_prepare(*region, ogi::executor_ref{*state.pool}, ogi::move(*reservation), count);
  if (!scope) return fail(err, errc::resource_limit, 0, "merge preparation scope preparation failed");
  metrics.started = true; const auto started = clock_ns(); error admission_problem{};
  for (size_t i = 0; i < count; ++i) { jobs[i].report = {}; jobs[i].problem = {}; jobs[i].status = merge_preparation_status::pending; }
  {
    ogi::stop_callback cancel{state.options.cancellation, [owner = &*scope]() noexcept { (void)owner->request_cancel(); }};
    for (size_t i = 0; i < count; ++i) {
      const auto submitted = scope->try_spawn([job = jobs + i, token = state.options.cancellation]() {
        return run_merge_preparation_job(job, token);
      });
      if (!submitted) {
        admission_problem = {errc::resource_limit, i, "merge preparation admission failed or cancelled"};
        (void)scope->request_cancel(); break;
      }
      ++metrics.submitted;
    }
    scope->join();
  }
  while (state.pool->drain_destroy(state.capacity)) {}
  metrics.total_ns = clock_ns() - started; size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    if (job.status == merge_preparation_status::pending) {
      job.status = merge_preparation_status::cancelled; job.report.cancelled = true;
    }
    if (job.status == merge_preparation_status::succeeded) ++metrics.succeeded;
    else if (job.status == merge_preparation_status::failed) {
      ++metrics.failed; if (earliest == count) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err, errc::unsupported, 0, "merge preparation batch cancelled");
  return true;
}

bool sampling_executor::run_anchored_extraction(anchored_extraction_job* jobs, size_t count,
    anchored_extraction_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || !count || count > impl_->capacity)
    return fail(err,errc::invalid_graph,0,"extraction executor unprepared or capacity exceeded");
  auto& state = *impl_; metrics.workers_requested = state.options.workers;
  metrics.workers_used = count < state.options.workers ? uint32_t(count) : state.options.workers;
  if (!anchored_extraction_detail::check_jobs(jobs,count,state.options.memory,state.options.aggregate_owned_bytes,
        metrics.aggregate_reserved_bytes,err)) return false;
  auto reservation = state.domain.try_reserve(count,size_t(state.options.maximum_frame_bytes));
  const auto region = ogi::borrowed_region<scope_type::storage_tag>::try_make(
    state.scope_root.data(),state.plan.scope.backing_bytes,state.plan.scope.alignment);
  if (!reservation || !region) return fail(err,errc::resource_limit,0,"extraction scope reservation failed");
  auto scope = scope_type::try_prepare(*region,ogi::executor_ref{*state.pool},ogi::move(*reservation),count);
  if (!scope) return fail(err,errc::resource_limit,0,"extraction scope preparation failed");
  metrics.started = true; const auto began = clock_ns(); error admission_problem{};
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i]; job.problem = {}; job.attempted = job.extracted = job.verified = false;
    job.extraction = {}; job.extract_ns = job.verification_ns = job.total_ns = 0;
  }
  {
    ogi::stop_callback cancel{state.options.cancellation,[owner=&*scope]() noexcept { (void)owner->request_cancel(); }};
    for (size_t i = 0; i < count; ++i) {
      const auto submitted = scope->try_spawn([job=jobs+i,token=state.options.cancellation]() {
        return run_anchored_extraction_job(job,token);
      });
      if (!submitted) {
        admission_problem = {errc::resource_limit,i,"extraction admission failed or cancelled"};
        (void)scope->request_cancel(); break;
      }
      ++metrics.submitted;
    }
    scope->join();
  }
  while (state.pool->drain_destroy(state.capacity)) {}
  metrics.total_ns = clock_ns()-began; size_t earliest = count;
  for (size_t i = 0; i < count; ++i) {
    auto& job = jobs[i];
    if (job.status == anchored_job_status::pending) job.status = anchored_job_status::cancelled;
    if (job.status == anchored_job_status::succeeded) ++metrics.succeeded;
    else if (job.status == anchored_job_status::failed) {
      ++metrics.failed; if (earliest == count) earliest = i;
    } else ++metrics.cancelled;
  }
  if (earliest != count) { err = jobs[earliest].problem; return false; }
  if (admission_problem.code != errc::none) { err = admission_problem; return false; }
  if (metrics.cancelled) return fail(err,errc::unsupported,0,"extraction batch cancelled");
  return true;
}
bool sampling_executor::run_anchored_retained(anchored_retained_job* jobs,size_t count,
                                              sampling_spr_batch_metrics& metrics,error& err) noexcept {
  err={};metrics={};
  if(!impl_||!impl_->ready||!count||count>impl_->capacity)
    return fail(err,errc::invalid_graph,0,"anchored retained executor unprepared or capacity exceeded");
  auto& s=*impl_;metrics.workers_requested=s.options.workers;
  metrics.workers_used=count<s.options.workers?uint32_t(count):s.options.workers;
  if(!anchored_retained_detail::check_jobs(jobs,count,s.options.memory,s.options.aggregate_owned_bytes,
                                          metrics.aggregate_reserved_bytes,err))return false;
  auto reservation=s.domain.try_reserve(count,size_t(s.options.maximum_frame_bytes));
  const auto region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
    s.scope_root.data(),s.plan.scope.backing_bytes,s.plan.scope.alignment);
  if(!reservation||!region)return fail(err,errc::resource_limit,0,"anchored retained scope reservation failed");
  auto scope=scope_type::try_prepare(*region,ogi::executor_ref{*s.pool},ogi::move(*reservation),count);
  if(!scope)return fail(err,errc::resource_limit,0,"anchored retained scope preparation failed");
  metrics.started=true;const auto started=clock_ns();error admission_problem{};
  for(size_t i=0;i<count;++i) {
    auto& j=jobs[i];j.problem={};j.extraction={};j.search={};j.publication={};
    j.original_score=j.original_ua_score=0;j.original_genome_work={};
    j.extraction_ns=j.initialization_ns=j.original_score_ns=j.trajectory_ns=j.publication_ns=j.total_ns=0;
  }
  {
    ogi::stop_callback cancel{s.options.cancellation,[owner=&*scope]() noexcept {(void)owner->request_cancel();}};
    for(size_t i=0;i<count;++i) {
      const auto submitted=scope->try_spawn([job=jobs+i,token=s.options.cancellation](){return run_anchored_retained_job(job,token);});
      if(!submitted){admission_problem={errc::resource_limit,i,"anchored retained admission failed or cancelled"};
        (void)scope->request_cancel();break;}
      ++metrics.submitted;
    }
    scope->join();
  }
  while(s.pool->drain_destroy(s.capacity)){}
  metrics.total_ns=clock_ns()-started;size_t earliest=count;
  for(size_t i=0;i<count;++i) {
    auto& j=jobs[i];if(j.status==sampling_job_status::pending)j.status=sampling_job_status::cancelled;
    if(j.status==sampling_job_status::succeeded)++metrics.succeeded;
    else if(j.status==sampling_job_status::failed) {
      ++metrics.failed;if(earliest==count||j.id<jobs[earliest].id)earliest=i;
    } else ++metrics.cancelled;
  }
  if(earliest!=count){err=jobs[earliest].problem;return false;}
  if(admission_problem.code!=errc::none){err=admission_problem;return false;}
  if(metrics.cancelled)return fail(err,errc::unsupported,0,"anchored retained batch cancelled");
  return true;
}

bool sample_batch(const tree_sampler& sampler, uint64_t seed, sampling_job* jobs,
                  size_t count, const sampling_batch_options& options,
                  sampling_batch_metrics& metrics, error& err) noexcept {
  metrics = {}; metrics.workers_requested = options.workers; const auto started = clock_ns();
  sampling_executor_plan plan{};
  if (!sampling_executor::requirements(count, options, plan, err)) return false;
  metrics = plan.runtime;
  if (!check_jobs(sampler, jobs, count, options, plan.owned_bytes, metrics.aggregate_reserved_bytes, err)) return false;
  bool success{};
  {
    sampling_executor executor{};
    if (!executor.initialize(count, options, err)) { metrics.prepare_ns = clock_ns() - started; return false; }
    success = executor.run(sampler, seed, jobs, count, metrics, err);
  }
  // Legacy observations describe POST-JOIN, POST-EXECUTOR destruction. Acquired
  // geometry and lifetime budget peaks/counters still include the runtime.
  account_owners(sampler, jobs, count, options, metrics);
  return success;
}
}  // namespace ogi_phylo
