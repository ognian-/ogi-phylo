#include <ogi_phylo/anchored.hpp>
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
struct timer {
  uint64_t& elapsed;
  uint64_t started{clock_ns()};
  ~timer() { elapsed = clock_ns() - started; }
};
bool control_root_charge(const ogi::resource_requirements& required,
                         uint64_t& payload,uint64_t& charge,error& err) noexcept {
  const auto plan=ogi::plan_aligned_region(required.backing_bytes,required.alignment);
  if(!plan)return fail(err,errc::overflow,0,"anchored control-root charge overflow");
  payload=plan->allocation_bytes;
  return checked_add(payload,16,charge)||
    fail(err,errc::overflow,0,"anchored control-root charge overflow");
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
  return fail(err,errc::resource_limit,0,"anchored runtime root binding failed");
}
struct address_span { uintptr_t begin{}, end{}; };
bool span(const void* pointer, uint64_t bytes, address_span& out) noexcept {
  const auto at = reinterpret_cast<uintptr_t>(pointer);
  if (!pointer || !bytes || bytes > __UINTPTR_MAX__ - at) return false;
  out = {at, at + uintptr_t(bytes)}; return true;
}
bool overlap(address_span a, address_span b) noexcept {
  return a.begin < b.end && b.begin < a.end;
}
graph* graph_at(const anchored_job& job, unsigned index) noexcept {
  switch (index) {
    case 0: return job.fragment;
    case 1: return job.normalized;
    case 2: return job.snapshot;
    default: return job.output;
  }
}
memory_budget* budget_at(const anchored_job& job, unsigned index) noexcept {
  switch (index) {
    case 0: return job.fragment_options.memory;
    case 1: return job.normalization_options.memory;
    case 2: return job.candidate_options.snapshot.memory;
    default: return job.candidate_options.output.memory;
  }
}
const load_options& graph_options(const anchored_job& job, unsigned index) noexcept {
  switch (index) {
    case 0: return job.fragment_options;
    case 1: return job.normalization_options;
    case 2: return job.candidate_options.snapshot;
    default: return job.candidate_options.output;
  }
}
bool fresh(const graph& value) noexcept {
  return !value.memory && !value.finalized && !value.nodes.size() && !value.edges.size() &&
    !value.mutations.size() && !value.alleles.size() && !value.strings.size() &&
    !value.samples.size() && !value.annotations.size() && !value.outgoing.size() &&
    !value.incoming.size() && !value.topological.size();
}
bool log_span(const anchored_job& job, address_span& out) noexcept {
  uint64_t bytes{};
  return checked_mul(job.proposal_capacity, sizeof(scored_spr_proposal), bytes) &&
    bytes <= __SIZE_MAX__ && !(reinterpret_cast<uintptr_t>(job.proposals) % alignof(scored_spr_proposal)) &&
    span(job.proposals, bytes, out);
}
bool pair_span(const anchored_job& job, address_span& out) noexcept {
  uint64_t bytes{};
  return checked_mul(job.candidate_options.prescribed_count, sizeof(scored_spr_pair), bytes) &&
    bytes <= __SIZE_MAX__ && !(reinterpret_cast<uintptr_t>(job.candidate_options.prescribed) % alignof(scored_spr_pair)) &&
    span(job.candidate_options.prescribed, bytes, out);
}
bool stopped(anchored_job& job, ogi::stop_token token) noexcept {
  if (!token.stop_requested()) return false;
  job.status = anchored_job_status::cancelled;
  fail(job.problem, errc::unsupported, job.id, "anchored job cancelled between phases");
  return true;
}
void evaluate(const anchored_source& source, anchored_job& job, ogi::stop_token token) noexcept {
  timer total{job.total_ns};
  auto failed = [&]() noexcept { job.status = anchored_job_status::failed; };
  if (stopped(job, token)) return;
  const auto boundary = source.boundary(*job.anchor);
  auto fragment_options = job.fragment_options;
  fragment_options.root_boundary = boundary;
  {
    timer extraction{job.extraction_ns};
    if (!source.extract(*job.anchor, *job.fragment, fragment_options, job.extraction, job.problem)) {
      failed(); return;
    }
    if (stopped(job, token)) return;
    if (!source.verify(*job.anchor, *job.fragment, fragment_options, job.problem)) { failed(); return; }
  }
  if (stopped(job, token)) return;
  {
    timer normalization{job.normalization_ns};
    tree_fitch normalizer{};
    if (!normalizer.initialize(*job.fragment, fragment_options, job.problem)) { failed(); return; }
    if (stopped(job, token)) return;
    if (!normalizer.reassign(*job.normalized, job.normalization_options,
                              job.candidate_options.algorithm, job.normalization, job.problem)) {
      failed(); return;
    }
    if (stopped(job, token)) return;
    if (!normalizer.verify(*job.normalized, job.normalization_options,
                            job.candidate_options.algorithm, job.problem, &job.normalization_validation)) {
      failed(); return;
    }
  }
  if (stopped(job, token)) return;
  job.original_score = job.normalization.source_score;
  job.normalized_score = job.normalization.score;
  auto candidate_options = job.candidate_options;
  candidate_options.snapshot.root_boundary = {&job.normalized->genome_storage,
    job.normalized->nodes[job.normalized->root].genome};
  // Both private outputs are rooted in this same immutable local boundary.
  candidate_options.output.root_boundary = candidate_options.snapshot.root_boundary;
  scored_spr_job candidate{.id = job.id, .incumbent = job.normalized,
    .snapshot = job.snapshot, .output = job.output, .options = candidate_options,
    .proposals = job.proposals, .proposal_capacity = job.proposal_capacity};
  const auto success = score_spr_candidate(candidate, job.problem, token);
  job.candidate = candidate.metrics;
  job.candidate_status = candidate.status;
  if (!success) {
    job.status = candidate.status == scored_spr_status::cancelled
      ? anchored_job_status::cancelled : anchored_job_status::failed;
    return;
  }
  if (stopped(job, token)) return;
  job.selected = job.normalized;
  job.selected_score = job.normalized_score;
  if (candidate.status == scored_spr_status::scored &&
      candidate.metrics.reassignment.score < job.selected_score) {
    job.selected = job.output;
    job.selected_score = candidate.metrics.reassignment.score;
    job.selected_candidate = true;
  }
  job.improved = job.selected_score < job.original_score;
  job.status = anchored_job_status::succeeded;
}
ogi::task<void, job_traits> run_job(const anchored_source* source,
                                  anchored_job* job, ogi::stop_token token) {
  job->status = anchored_job_status::running;
  if (co_await ogi::cancel_point{}) {
    job->status = anchored_job_status::cancelled;
    fail(job->problem, errc::unsupported, job->id, "anchored job cancelled before extraction");
    co_return;
  }
  evaluate(*source, *job, token);
}
void account_budget(const memory_budget& memory, anchored_batch_metrics& metrics) noexcept {
  metrics.owned_live_bytes = add(metrics.owned_live_bytes, memory.current());
  metrics.owned_peak_upper_bound_bytes = add(metrics.owned_peak_upper_bound_bytes, memory.peak());
  metrics.scratch_peak_upper_bound_bytes = add(metrics.scratch_peak_upper_bound_bytes, memory.scratch_peak());
  metrics.allocation_count = add(metrics.allocation_count, memory.allocation_count());
  metrics.tracked_copy_bytes = add(metrics.tracked_copy_bytes, memory.tracked_copy_bytes());
}
void account_graph(const graph& value, anchored_batch_metrics& metrics) noexcept {
  metrics.planned_bytes = add(metrics.planned_bytes, value.pool.metrics.planned_bytes);
  metrics.reserved_bytes = add(metrics.reserved_bytes, value.pool.metrics.reserved_bytes);
  metrics.metadata_bytes = add(metrics.metadata_bytes, value.pool.metrics.metadata_bytes);
  metrics.index_bytes = add(metrics.index_bytes, value.genome_storage.index_bytes());
  metrics.virtual_bytes = add(metrics.virtual_bytes, value.pool.metrics.virtual_bytes);
}
}  // namespace

bool anchored_batch(const anchored_source& source, anchored_job* jobs, size_t count,
                    const anchored_batch_options& options,
                    anchored_batch_metrics& metrics, error& err) noexcept {
  metrics = {}; metrics.workers_requested = options.workers; err = {};
  const auto started = clock_ns();
  const auto* original = source.source();
  if (!options.memory || !original || !original->finalized || !original->memory || !source.memory() ||
      !jobs || reinterpret_cast<uintptr_t>(jobs) % alignof(anchored_job) || !count ||
      !options.workers || options.workers > 64 || !options.worker_stack_bytes ||
      options.worker_stack_bytes > __SIZE_MAX__ || !options.maximum_frame_bytes ||
      options.maximum_frame_bytes > __SIZE_MAX__)
    return fail(err, errc::invalid_graph, 0, "invalid anchored batch plan or frozen atlas");
  uint64_t total_slots{}, record_bytes{};
  address_span records{}, source_object{}, atlas_object{};
  if (!checked_add(count, options.workers, total_slots) || total_slots > __SIZE_MAX__ ||
      !checked_mul(count, sizeof(anchored_job), record_bytes) || record_bytes > __SIZE_MAX__ ||
      !span(jobs, record_bytes, records) || !span(original, sizeof(graph), source_object) ||
      !span(&source, sizeof(source), atlas_object))
    return fail(err, errc::overflow, 0, "anchored queue or work-record span overflow");
  if (overlap(records, source_object) || overlap(records, atlas_object))
    return fail(err, errc::invalid_graph, 0, "anchored records alias frozen owners");
  const auto queue_required = ogi::queue<std::coroutine_handle<>, 14>::requirements(size_t(total_slots));
  if (!queue_required || queue_required->backing_bytes > pool_type::legacy_queue_capacity)
    return fail(err, errc::resource_limit, 0, "anchored queue exceeds executor bounds");
  memory_budget* common_budgets[]{options.memory, original->memory, source.memory()};
  uint64_t admission{};
  for (unsigned k=0;k<3;++k) {
    bool first=true;for(unsigned j=0;j<k;++j)if(common_budgets[j]==common_budgets[k])first=false;
    if (first && !checked_add(admission, common_budgets[k]->current(), admission))
      return fail(err, errc::overflow, 0, "anchored input/atlas/controller accounting overflow");
  }
  for (size_t i=0;i<count;++i) {
    const auto& job=jobs[i];
    if (!job.anchor || reinterpret_cast<uintptr_t>(job.anchor) % alignof(anchor_handle) ||
        job.status != anchored_job_status::pending || job.candidate_status != scored_spr_status::pending ||
        !job.candidate_options.max_attempts || !job.candidate_options.algorithm.tile_sites ||
        (job.candidate_options.prescribed ? (!job.candidate_options.prescribed_count ||
          job.candidate_options.prescribed_count > job.candidate_options.max_attempts)
          : job.candidate_options.prescribed_count != 0))
      return fail(err, errc::invalid_graph, i, "anchored jobs need pending records and bounded proposals");
    if (!source.validate_anchor(*job.anchor, err)) return false;
    const auto bound=job.candidate_options.prescribed
      ? uint64_t(job.candidate_options.prescribed_count) : job.candidate_options.max_attempts;
    address_span log{}, pairs{};
    if (bound > job.proposal_capacity || !log_span(job, log) ||
        (job.candidate_options.prescribed && !pair_span(job,pairs)))
      return fail(err, errc::overflow, i, "anchored proposal or prescribed-pair span is short or overflows");
    if (overlap(log, records) || overlap(log, source_object) || overlap(log, atlas_object) ||
        (job.candidate_options.prescribed && (overlap(pairs,records) ||
          overlap(pairs,source_object) || overlap(pairs,atlas_object))))
      return fail(err, errc::invalid_graph, i, "anchored proposal/pair span aliases records or frozen owners");
    for (size_t j=0;j<count;++j) {
      address_span anchor{};
      if (jobs[j].anchor && span(jobs[j].anchor,sizeof(anchor_handle),anchor) &&
          (overlap(log,anchor) || overlap(records,anchor) ||
            (job.candidate_options.prescribed && overlap(pairs,anchor))))
        return fail(err, errc::invalid_graph, i, "anchored work aliases an immutable anchor");
      if (jobs[j].candidate_options.prescribed) {
        address_span other_pairs{};
        if (!pair_span(jobs[j],other_pairs))
          return fail(err, errc::overflow, j, "anchored prescribed-pair span overflows");
        if (overlap(log,other_pairs))
          return fail(err, errc::invalid_graph, i, "anchored logs alias prescribed pairs");
      }
      for (unsigned k=0;k<4;++k) {
        address_span object{}, memory{};
        if (graph_at(jobs[j],k) && span(graph_at(jobs[j],k),sizeof(graph),object) &&
            (overlap(log,object) || (job.candidate_options.prescribed && overlap(pairs,object))))
          return fail(err, errc::invalid_graph, i, "anchored proposal/pair span aliases graph objects");
        if (budget_at(jobs[j],k) && span(budget_at(jobs[j],k),sizeof(memory_budget),memory) &&
            (overlap(log,memory) || (job.candidate_options.prescribed && overlap(pairs,memory))))
          return fail(err, errc::invalid_graph, i, "anchored proposal/pair span aliases private budgets");
      }
    }
    for (unsigned k=0;k<3;++k) {
      address_span memory{};(void)span(common_budgets[k],sizeof(memory_budget),memory);
      if (overlap(log,memory) || overlap(records,memory) ||
          (job.candidate_options.prescribed && overlap(pairs,memory)))
        return fail(err, errc::invalid_graph, i, "anchored work aliases an input/controller budget");
    }
    for (unsigned k=0;k<4;++k) {
      const auto* value=graph_at(job,k);const auto* memory=budget_at(job,k);
      address_span object{}, budget{};
      if (!value || !memory || reinterpret_cast<uintptr_t>(value)%alignof(graph) ||
          reinterpret_cast<uintptr_t>(memory)%alignof(memory_budget) ||
          !span(value,sizeof(graph),object) || !span(memory,sizeof(memory_budget),budget) ||
          overlap(object,records) || overlap(object,source_object) || overlap(object,atlas_object) ||
          overlap(budget,records) || overlap(budget,source_object) || overlap(budget,atlas_object) ||
          overlap(object,budget))
        return fail(err, errc::invalid_graph, i, "anchored graph/budget object span is invalid or aliases owners");
      for (unsigned c=0;c<3;++c) if(memory==common_budgets[c])
        return fail(err, errc::invalid_graph, i, "anchored private budgets alias input/atlas/controller");
      for (unsigned c=0;c<3;++c) {
        address_span common{};(void)span(common_budgets[c],sizeof(memory_budget),common);
        if (overlap(object,common) || overlap(budget,common))
          return fail(err, errc::invalid_graph, i, "anchored graph/budget span aliases input/controller budgets");
      }
      for (size_t j=0;j<count;++j) {
        address_span anchor{};
        if (jobs[j].anchor && span(jobs[j].anchor,sizeof(anchor_handle),anchor) &&
            (overlap(object,anchor) || overlap(budget,anchor)))
          return fail(err, errc::invalid_graph, i, "anchored graph/budget span aliases an immutable anchor");
      }
      for (size_t j=0;j<=i;++j) for (unsigned p=0;p<4;++p) {
        if (j==i && p>=k) continue;
        address_span other_object{},other_budget{};
        (void)span(graph_at(jobs[j],p),sizeof(graph),other_object);
        (void)span(budget_at(jobs[j],p),sizeof(memory_budget),other_budget);
        if (overlap(object,other_object) || overlap(budget,other_budget) ||
            overlap(object,other_budget) || overlap(budget,other_object))
          return fail(err, errc::invalid_graph, i, "anchored jobs alias graphs or private budgets");
      }
      if (!fresh(*value) || memory->current() || !graph_options(job,k).workers ||
          graph_options(job,k).workers>256)
        return fail(err, errc::invalid_graph, i, "anchored jobs need four fresh independent graphs and budgets");
      if (!checked_add(admission,memory->limit(),admission))
        return fail(err, errc::overflow, i, "anchored private-quota sum overflows");
    }
    for (size_t j=0;j<i;++j) {
      address_span prior_log{};
      if (job.id==jobs[j].id || !log_span(jobs[j],prior_log) || overlap(log,prior_log))
        return fail(err, errc::invalid_graph, i, "anchored jobs alias logical IDs or proposal spans");
    }
  }
  ogi::thread_pool_options pool_options{};
  pool_options.queue_capacity=pool_type::minimum_queue_capacity(size_t(total_slots));
  pool_options.threads.stack_bytes=size_t(options.worker_stack_bytes);
  const auto pool_required=pool_type::requirements(options.workers,pool_options);
  ogi::frame_class_options frame_class{size_t(options.maximum_frame_bytes),count,64};
  ogi::frame_domain_options frame_options{};
  frame_options.classes=&frame_class;frame_options.class_count=1;frame_options.reservation_capacity=1;
  frame_options.oversize_policy=ogi::frame_oversize_policy::reject;
  const auto frame_required=ogi::frame_domain::requirements(frame_options);
  const auto scope_required=scope_type::requirements(count);
  if(!pool_required || !frame_required || !scope_required)
    return fail(err,errc::resource_limit,0,"unsupported anchored runtime plan");
  uint64_t pool_payload{},frame_payload{},scope_payload{},pool_charge{},frame_charge{},scope_charge{};
  if(!control_root_charge(*pool_required,pool_payload,pool_charge,err) ||
      !control_root_charge(*frame_required,frame_payload,frame_charge,err) ||
      !control_root_charge(*scope_required,scope_payload,scope_charge,err) ||
      !checked_add(pool_charge,frame_charge,metrics.control_bytes) ||
      !checked_add(metrics.control_bytes,scope_charge,metrics.control_bytes) ||
      !checked_add(admission,metrics.control_bytes,admission))
    return fail(err,errc::overflow,0,"anchored control admission overflows");
  metrics.aggregate_reserved_bytes=admission;
  if(admission>options.aggregate_owned_bytes)
    return fail(err,errc::resource_limit,0,"anchored aggregate owned-memory admission exceeded");
  metrics.queue_capacity=pool_options.queue_capacity;metrics.queue_bytes=pool_options.queue_capacity;
  metrics.stack_bytes=pool_required->stack_bytes;metrics.frame_bytes=frame_required->backing_bytes;
  metrics.scope_bytes=scope_required->backing_bytes;
  error admission_problem{};bool prepared{};
  {
    ogi::owned_aligned_region pool_root{},frame_root{},scope_root{};
    auto execute=[&]() noexcept {
      if(!acquire_control_root(pool_root,*options.memory,*pool_required,pool_payload,err) ||
          !acquire_control_root(frame_root,*options.memory,*frame_required,frame_payload,err) ||
          !acquire_control_root(scope_root,*options.memory,*scope_required,scope_payload,err))return false;
      auto pool_region=ogi::borrowed_region<pool_type::storage_tag>::try_make(
        pool_root.data(),pool_required->backing_bytes,pool_required->alignment);
      auto frame_region=ogi::borrowed_region<ogi::frame_domain_storage_tag>::try_make(
        frame_root.data(),frame_required->backing_bytes,frame_required->alignment);
      auto scope_region=ogi::borrowed_region<scope_type::storage_tag>::try_make(
        scope_root.data(),scope_required->backing_bytes,scope_required->alignment);
      if(!pool_region || !frame_region || !scope_region)
        return fail(err,errc::resource_limit,0,"anchored runtime root binding failed");
      auto domain=ogi::frame_domain::try_prepare(*frame_region,frame_options);
      if(!domain)return fail(err,errc::resource_limit,0,"anchored frame preparation failed");
      auto reservation=domain->try_reserve(count,size_t(options.maximum_frame_bytes));
      if(!reservation)return fail(err,errc::resource_limit,0,"anchored frame reservation failed");
      auto pool=pool_type::try_prepare(*pool_region,options.workers,pool_options);
      if(!pool)return fail(err,errc::resource_limit,pool.error().index,"anchored pool preparation failed");
      auto scope=scope_type::try_prepare(*scope_region,ogi::executor_ref{*pool},ogi::move(*reservation),count);
      if(!scope)return fail(err,errc::resource_limit,0,"anchored scope preparation failed");
      ogi::stop_source cancellation{};
      prepared=true;metrics.workers_used=options.workers;metrics.prepare_ns=clock_ns()-started;
      const auto batch_started=clock_ns();
      for(size_t i=0;i<count;++i) {
        auto& job=jobs[i];
        job.extraction={};job.normalization={};job.normalization_validation={};job.candidate={};job.problem={};
        job.original_score=job.normalized_score=job.selected_score=0;job.improved=job.selected_candidate=false;
        job.selected=nullptr;job.extraction_ns=job.normalization_ns=job.total_ns=0;
      }
      {
        ogi::stop_callback cancel{options.cancellation,[&]() noexcept {
          (void)cancellation.request_stop();(void)scope->request_cancel();
        }};
        for(size_t i=0;i<count;++i) {
          auto submitted=scope->try_spawn([atlas=&source,job=jobs+i,token=cancellation.get_token()]() {
            return run_job(atlas,job,token);
          });
          if(!submitted) {
            admission_problem={options.cancellation.stop_requested()?errc::unsupported:errc::resource_limit,
              i,"anchored admission failed or batch cancelled"};
            (void)cancellation.request_stop();(void)scope->request_cancel();break;
          }
          ++metrics.submitted;
        }
        scope->join();
      }
      pool->stop();metrics.batch_ns=clock_ns()-batch_started;return true;
    };
    if(!execute() && !prepared){metrics.prepare_ns=clock_ns()-started;return false;}
  }
  // Runtime roots, tasks and mutable working owners have all been destroyed.
  for(unsigned k=0;k<3;++k) {
    bool first=true;for(unsigned j=0;j<k;++j)if(common_budgets[j]==common_budgets[k])first=false;
    if(first)account_budget(*common_budgets[k],metrics);
  }
  account_graph(*original,metrics);metrics.index_bytes=add(metrics.index_bytes,source.metrics().index_bytes);
  metrics.planned_bytes=add(metrics.planned_bytes,
    add(pool_required->backing_bytes,add(frame_required->backing_bytes,scope_required->backing_bytes)));
  metrics.reserved_bytes=add(metrics.reserved_bytes,add(pool_payload,add(frame_payload,scope_payload)));
  metrics.metadata_bytes=add(metrics.metadata_bytes,
    add(pool_required->metadata_bytes,add(frame_required->metadata_bytes,scope_required->metadata_bytes)));
  metrics.virtual_bytes=add(metrics.virtual_bytes,pool_required->virtual_bytes);
  size_t earliest=count;
  for(size_t i=0;i<count;++i) {
    auto& job=jobs[i];
    for(unsigned k=0;k<4;++k){account_budget(*budget_at(job,k),metrics);account_graph(*graph_at(job,k),metrics);}
    const auto& working=job.candidate.working;
    metrics.planned_bytes=add(metrics.planned_bytes,working.planned_bytes);
    metrics.reserved_bytes=add(metrics.reserved_bytes,working.reserved_bytes);
    metrics.metadata_bytes=add(metrics.metadata_bytes,working.metadata_bytes);
    metrics.virtual_bytes=add(metrics.virtual_bytes,working.virtual_bytes);
    if(job.status==anchored_job_status::pending) {
      job.status=anchored_job_status::cancelled;
      fail(job.problem,errc::unsupported,job.id,"anchored job cancelled before submission");
    }
    if(job.status==anchored_job_status::succeeded) {
      ++metrics.succeeded;metrics.improved+=job.improved;
      metrics.exhausted+=job.candidate_status==scored_spr_status::exhausted;
    } else if(job.status==anchored_job_status::failed) {
      ++metrics.failed;if(earliest==count || job.id<jobs[earliest].id)earliest=i;
    } else ++metrics.cancelled;
  }
  if(earliest!=count){err=jobs[earliest].problem;return false;}
  if(admission_problem.code!=errc::none){err=admission_problem;return false;}
  if(metrics.cancelled)return fail(err,errc::unsupported,0,"anchored batch cancelled");
  return true;
}
}  // namespace ogi_phylo
