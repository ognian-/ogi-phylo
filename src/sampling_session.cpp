#include <ogi_phylo/sampling_session.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi/owned_object_array.hpp>

namespace ogi_phylo {
namespace {
uint64_t add(uint64_t a, uint64_t b) noexcept {
  return b > __UINT64_MAX__ - a ? __UINT64_MAX__ : a + b;
}
bool overlap(const void* left, uint64_t bytes, const void* right, uint64_t other) noexcept {
  if (!bytes || !other) return false;
  const auto a = reinterpret_cast<uintptr_t>(left), b = reinterpret_cast<uintptr_t>(right);
  return a <= b ? b - a < bytes : a - b < other;
}
sampling_budget_observation observe(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
sampling_graph_observation observe(const graph& value) noexcept {
  return {value.nodes.size(), value.edges.size(), value.mutations.size(), value.alleles.size(),
          value.pool.metrics.planned_bytes, value.pool.metrics.reserved_bytes,
          value.pool.metrics.metadata_bytes, value.genome_storage.index_bytes(), value.pool.metrics.virtual_bytes};
}
sampling_graph_observation observe(const sampled_tree_view& value,
                                    const sampling_metrics& sampling) noexcept {
  const auto geometry = value.pool_metrics();
  return {value.node_count(), value.edge_count(), sampling.selected_mutations, sampling.selected_alleles,
          geometry.planned_bytes, geometry.reserved_bytes, geometry.metadata_bytes, 0, geometry.virtual_bytes};
}
struct owned_graph {
  memory_budget memory;
  graph value{};
  sampled_tree_view view{};
  explicit owned_graph(uint64_t limit) noexcept : memory{limit} {}
};
void account(const memory_budget& memory, sampling_session_metrics& metrics) noexcept {
  metrics.owned_live_bytes = add(metrics.owned_live_bytes, memory.current());
  metrics.owned_peak_upper_bound_bytes = add(metrics.owned_peak_upper_bound_bytes, memory.peak());
  metrics.scratch_peak_upper_bound_bytes = add(metrics.scratch_peak_upper_bound_bytes, memory.scratch_peak());
  metrics.allocation_count = add(metrics.allocation_count, memory.allocation_count());
  metrics.tracked_copy_bytes = add(metrics.tracked_copy_bytes, memory.tracked_copy_bytes());
}
}  // namespace

struct sampling_session_impl {
  memory_budget& controller;
  const graph& original;
  sampling_session_options options;
  memory_budget preparation_memory;
  tree_sampler sampler{};
  // Provider context and allocation diagnostics belong to this immovable pimpl.
  error owner_allocation_error{};
  ogi::owned_object_array<owned_graph> owners;
  size_t last_count{}, published_jobs{};
  buffer<sampling_job> jobs;
  buffer<sampling_session_job_record> records;
  buffer<sampling_session_wave_record> waves;
  // Declared LAST: its destructor joins/stops workers before records/owners.
  sampling_executor executor{};
  sampling_session_metrics observations{};
  bool ready{}, failed{}, finished{};
  bool last_exported{};
  bool last_spr_complete{};

  sampling_session_impl(memory_budget& memory, const graph& source,
                         const sampling_session_options& requested, uint64_t setup_bytes,
                         uint64_t initial_admission) noexcept
      : controller{memory}, original{source}, options{requested}, preparation_memory{setup_bytes},
        jobs{memory}, records{memory}, waves{memory} {
    options.graphs.memory = &controller;
    observations.aggregate_admission_bytes = initial_admission;
  }
  sampling_session_impl(const sampling_session_impl&)=delete;
  sampling_session_impl& operator=(const sampling_session_impl&)=delete;
  sampling_session_impl(sampling_session_impl&&)=delete;
  sampling_session_impl& operator=(sampling_session_impl&&)=delete;
  ~sampling_session_impl() {
    // Stop workers before graph teardown; every active call already joined.
    executor.stop();
    owners.reset();
  }
  bool prepare_owners(size_t count,error& err) noexcept {
    owner_allocation_error={};
    const ogi::byte_callback_allocator provider{this,
      [](void* context,size_t bytes) noexcept -> void* {
        auto& self=*static_cast<sampling_session_impl*>(context);
        return self.controller.allocate(bytes,self.owner_allocation_error);
      },[](void* context,void* allocation) noexcept {
        static_cast<sampling_session_impl*>(context)->controller.deallocate(allocation);
      }};
    const auto allocated=owners.try_allocate(count,provider);
    if(!allocated) {
      if(owner_allocation_error.code!=errc::none){err=owner_allocation_error;return false;}
      return fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::resource_limit,
        0,"sampling session owner span overflow");
    }
    for(size_t i=0;i<count;++i)if(!owners.try_emplace_back(options.job_bytes))
      return fail(err,errc::invalid_graph,i,"sampling session owner prefix exceeds prepared storage");
    return true;
  }
  uint64_t external_current() const noexcept {
    return original.memory == &controller ? 0 : original.memory->current();
  }
  uint64_t live() const noexcept {
    uint64_t value = add(add(controller.current(), external_current()), preparation_memory.current());
    for (size_t i = 0; i < owners.size(); ++i) value = add(value, owners[i].memory.current());
    return value;
  }
  uint64_t virtual_live() const noexcept {
    uint64_t value = add(original.pool.metrics.virtual_bytes, observations.runtime_virtual_bytes);
    for (size_t i = 0; i < owners.size(); ++i) {
      value = add(value, owners[i].value.pool.metrics.virtual_bytes);
      value = add(value, owners[i].view.pool_metrics().virtual_bytes);
    }
    return value;
  }
  uint64_t retained_index() const noexcept {
    uint64_t value = original.genome_storage.index_bytes();
    for (size_t i = 0; i < owners.size(); ++i) value = add(value, owners[i].value.genome_storage.index_bytes());
    return value;
  }
  bool admission(error& err) noexcept {
    uint64_t quota{}, value{};
    if (!checked_mul(options.width, options.job_bytes, quota) ||
        !checked_add(controller.current(), external_current(), value) ||
        !checked_add(value, quota, value))
      return fail(err, errc::overflow, 0, "sampling session aggregate quota overflow");
    if (value > options.batch.aggregate_owned_bytes)
      return fail(err, errc::resource_limit, 0, "sampling session owners and quotas exceed aggregate cap");
    if (value > observations.aggregate_admission_bytes) observations.aggregate_admission_bytes = value;
    return true;
  }
  bool prepare(error& err) noexcept {
    uint64_t owner_bytes{};
    if (!checked_mul(options.width, sizeof(owned_graph), owner_bytes) ||
        !checked_add(owner_bytes, alignof(owned_graph) - 1, owner_bytes) || owner_bytes > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "sampling session owner span overflow");
    if(!prepare_owners(size_t(options.width),err))return false;
    if (!jobs.resize(size_t(options.width), err) ||
        !records.resize(size_t(options.width * options.waves), err) ||
        !waves.resize(size_t(options.waves), err)) return false;
    if (options.batch.cancellation.stop_requested())
      return fail(err, errc::unsupported, 0, "sampling session cancelled before source preparation");
    auto setup_options = options.graphs; setup_options.memory = &preparation_memory;
    const auto source_started = clock_ns();
    const bool prepared_source = sampler.initialize(original, setup_options, err);
    observations.source_prepare_ns = clock_ns() - source_started;
    if (!prepared_source) return false;
    ++observations.source_preparations;
    if (preparation_memory.current())
      return fail(err, errc::invalid_graph, 0, "sampling source preparation retained scratch storage");
    observations.aggregate_admission_bytes = add(observations.aggregate_admission_bytes, preparation_memory.peak());
    if (options.batch.cancellation.stop_requested())
      return fail(err, errc::unsupported, 0, "sampling session cancelled before executor preparation");
    const auto executor_started = clock_ns();
    const bool prepared_executor = executor.initialize(size_t(options.width), options.batch, err);
    observations.executor_prepare_ns = clock_ns() - executor_started;
    observations.executor = executor.metrics();
    if (!prepared_executor) return false;
    ++observations.executor_preparations;
    observations.runtime_virtual_bytes = observations.executor.virtual_bytes;
    observations.acquired_planned_bytes = add(original.pool.metrics.planned_bytes, observations.executor.planned_bytes);
    observations.acquired_reserved_bytes = add(original.pool.metrics.reserved_bytes, observations.executor.reserved_bytes);
    observations.acquired_metadata_bytes = add(original.pool.metrics.metadata_bytes, observations.executor.metadata_bytes);
    observations.acquired_index_bytes = original.genome_storage.index_bytes();
    observations.acquired_virtual_bytes = virtual_live();
    observations.virtual_peak_upper_bound_bytes = virtual_live();
    if (!admission(err)) return false;
    ready = true; return true;
  }
  void capture(size_t wave, const uint64_t* allocations, const uint64_t* copies) noexcept {
    auto& wr = waves[wave];
    for (size_t slot = 0; slot < last_count; ++slot) {
      const auto& job = jobs[slot]; auto& record = records[wr.job_begin + slot];
      record.wave = wave; record.slot = slot; record.id = job.id; record.status = job.status;
      record.problem = {job.problem.code, job.problem.offset};
      record.sampling = job.sampling; record.validation = job.validation;
      record.output = observe(owners[slot].value); record.budget = observe(owners[slot].memory);
      record.mode = job.mode;
      record.view = job.view ? observe(owners[slot].view, job.sampling) : sampling_graph_observation{};
      record.consumer = job.consumer; record.materialization = job.materialization;
      record.projection_validation = job.projection_validation;
      record.view_stage = job.view_stage; record.materialization_stage = job.materialization_stage;
      record.allocation_delta = owners[slot].memory.allocation_count() - allocations[slot];
      record.copy_delta = owners[slot].memory.tracked_copy_bytes() - copies[slot];
      observations.acquired_planned_bytes = add(observations.acquired_planned_bytes, record.output.planned_bytes);
      observations.acquired_reserved_bytes = add(observations.acquired_reserved_bytes, record.output.reserved_bytes);
      observations.acquired_metadata_bytes = add(observations.acquired_metadata_bytes, record.output.metadata_bytes);
      observations.acquired_index_bytes = add(observations.acquired_index_bytes, record.output.index_bytes);
      observations.acquired_virtual_bytes = add(observations.acquired_virtual_bytes, record.output.virtual_bytes);
      observations.acquired_planned_bytes = add(observations.acquired_planned_bytes, record.view.planned_bytes);
      observations.acquired_reserved_bytes = add(observations.acquired_reserved_bytes, record.view.reserved_bytes);
      observations.acquired_metadata_bytes = add(observations.acquired_metadata_bytes, record.view.metadata_bytes);
      observations.acquired_virtual_bytes = add(observations.acquired_virtual_bytes, record.view.virtual_bytes);
    }
    observations.evaluated_jobs = add(observations.evaluated_jobs, wr.batch.submitted);
    observations.succeeded = add(observations.succeeded, wr.batch.succeeded);
    observations.failed = add(observations.failed, wr.batch.failed);
    observations.cancelled = add(observations.cancelled, wr.batch.cancelled);
    if (virtual_live() > observations.virtual_peak_upper_bound_bytes)
      observations.virtual_peak_upper_bound_bytes = virtual_live();
  }
};

sampling_session::~sampling_session() {
  if (impl_) { impl_->~sampling_session_impl(); memory_->deallocate(impl_); }
}
bool sampling_session::initialize(const graph& source, const sampling_session_options& options,
                                   error& err) noexcept {
  err = {}; const auto started = clock_ns(); uint64_t total{}, last{};
  if (impl_ || !source.memory || !source.finalized || !source.nodes.size() || !options.batch.memory ||
      (options.graphs.memory && options.graphs.memory != options.batch.memory) ||
      !options.waves || options.waves > 64 || !options.width || options.width > 64 || !options.job_bytes ||
      !options.graphs.workers || options.graphs.workers > 256 || options.graphs.root_boundary.storage ||
      options.graphs.root_boundary.genome.id || options.graphs.root_boundary.genome.count ||
      (options.graphs.storage != storage_backend::chain && options.graphs.storage != storage_backend::cdra) ||
      (options.graphs.genomes != genome_mode::copied && options.graphs.genomes != genome_mode::shared))
    return fail(err, errc::invalid_graph, 0, "invalid sampling session source or plan");
  if (!options.export_workers || options.export_workers > 64 ||
      (options.export_workers > 1 && options.export_workers != options.batch.workers))
    return fail(err, errc::invalid_graph, 0, "parallel export workers must equal prepared sampling workers");
  if (options.mode != sampling_output_mode::owned && options.mode != sampling_output_mode::source_view &&
      options.mode != sampling_output_mode::view_materialized)
    return fail(err, errc::invalid_graph, 0, "invalid sampling session output mode");
  if (!checked_mul(options.width, options.waves, total) || total > 4096 ||
      !checked_add(options.start, total - 1, last))
    return fail(err, errc::overflow, 0, "sampling session global IDs overflow");
  sampling_executor_plan runtime{};
  if (!sampling_executor::requirements(size_t(options.width), options.batch, runtime, err)) return false;
  uint64_t planned{}, owner_bytes{}, quotas{};
  if (!checked_add(options.batch.memory->current(), source.memory == options.batch.memory ? 0 : source.memory->current(), planned) ||
      !checked_add(planned, sizeof(sampling_session_impl) + 16, planned) ||
      !checked_mul(options.width, sizeof(owned_graph), owner_bytes) ||
      !checked_add(owner_bytes, alignof(owned_graph) - 1, owner_bytes) || owner_bytes > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "sampling session complete owner plan overflow");
  auto charge = [&](uint64_t count, uint64_t width) noexcept {
    uint64_t bytes{};
    return checked_mul(count, width, bytes) && bytes <= __SIZE_MAX__ &&
      checked_add(bytes, 16, bytes) && checked_add(planned, bytes, planned);
  };
  if (!charge(1, owner_bytes) || !charge(options.width, sizeof(sampling_job)) ||
      !charge(total, sizeof(sampling_session_job_record)) ||
      !charge(options.waves, sizeof(sampling_session_wave_record)) ||
      !checked_add(planned, runtime.owned_bytes, planned) ||
      !checked_mul(options.width, options.job_bytes, quotas) || !checked_add(planned, quotas, planned))
    return fail(err, errc::overflow, 0, "sampling session complete journal or quota plan overflow");
  if (planned > options.batch.aggregate_owned_bytes)
    return fail(err, errc::resource_limit, 0, "sampling session complete plan exceeds aggregate cap");
  memory_ = options.batch.memory;
  auto* allocation = memory_->allocate(sizeof(sampling_session_impl), err);
  if (!allocation) return false;
  impl_ = ::new (allocation) sampling_session_impl{*memory_, source, options,
      options.batch.aggregate_owned_bytes - planned, planned};
  const bool success = impl_->prepare(err);
  impl_->observations.initialize_ns = clock_ns() - started;
  if (!success) impl_->failed = true;
  return success;
}
bool sampling_session::run_wave(error& err) noexcept {
  err = {};
  if (!impl_ || !impl_->ready || impl_->failed || impl_->finished)
    return fail(err, errc::invalid_graph, 0, "sampling session uninitialized, finished or terminal");
  auto& s = *impl_;
  if (s.options.export_workers > 1 && s.last_count && !s.last_exported)
    return fail(err, errc::invalid_graph, 0, "sampling exports must join before output retirement");
  if (s.options.spr_enabled && s.last_count && !s.last_spr_complete)
    return fail(err, errc::invalid_graph, 0, "sampled SPR must join before output retirement");
  const auto started = clock_ns(); const auto wave = size_t(s.observations.attempted_waves++);
  auto& record = s.waves[wave]; record.wave = wave; record.job_begin = s.published_jobs;
  auto failed = [&]() noexcept {
    s.failed = true; record.problem = {err.code, err.offset}; record.total_ns = clock_ns() - started;
    record.aggregate_admission_bytes = s.observations.aggregate_admission_bytes;
    record.owned_live_bytes = s.live(); record.retained_virtual_bytes = s.virtual_live(); return false;
  };
  if (wave) {
    const auto retiring = clock_ns(); s.last_count = 0;
    for (size_t i = 0; i < s.owners.size(); ++i) {
      s.owners[i].value.~graph(); ::new (static_cast<void*>(&s.owners[i].value)) graph{};
      s.owners[i].view.~sampled_tree_view();
      ::new (static_cast<void*>(&s.owners[i].view)) sampled_tree_view{};
      if (s.owners[i].memory.current()) {
        fail(err, errc::invalid_graph, i, "sampling retired slot retains a private budget charge"); return failed();
      }
    }
    record.retirement_ns = clock_ns() - retiring;
    s.observations.retirement_ns = add(s.observations.retirement_ns, record.retirement_ns);
  }
  if (!s.admission(err)) return failed();
  uint64_t allocations[64]{}, copies[64]{};
  for (size_t slot = 0; slot < s.jobs.size(); ++slot) {
    auto job_options = s.options.graphs; job_options.memory = &s.owners[slot].memory;
    s.jobs[slot] = {.id=s.options.start + wave * s.options.width + slot,
      .output=s.options.mode == sampling_output_mode::source_view ? nullptr : &s.owners[slot].value,
      .options=job_options,
      .view=s.options.mode == sampling_output_mode::owned ? nullptr : &s.owners[slot].view,
      .mode=s.options.mode, .consume=s.options.consume || s.options.mode != sampling_output_mode::owned};
    allocations[slot] = s.owners[slot].memory.allocation_count();
    copies[slot] = s.owners[slot].memory.tracked_copy_bytes();
  }
  s.last_count = s.jobs.size(); record.job_count = s.last_count;
  s.last_exported = false;
  s.last_spr_complete = false;
  const auto dispatching = clock_ns();
  const bool success = s.executor.run(s.sampler, s.options.seed, s.jobs.data(), s.jobs.size(), record.batch, err);
  record.dispatch_ns = clock_ns() - dispatching;
  s.observations.dispatch_ns = add(s.observations.dispatch_ns, record.dispatch_ns);
  s.capture(wave, allocations, copies); s.published_jobs += s.last_count;
  if (!success) return failed();
  record.completed = true; ++s.observations.completed_waves;
  s.finished = s.observations.completed_waves == s.options.waves;
  record.aggregate_admission_bytes = s.observations.aggregate_admission_bytes;
  record.owned_live_bytes = s.live(); record.retained_virtual_bytes = s.virtual_live();
  record.total_ns = clock_ns() - started; return true;
}
bool sampling_session::export_wave(const char* prefix, sampling_export_job* records, size_t count,
                                    sampling_export_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || impl_->failed || impl_->options.export_workers <= 1 ||
      !impl_->last_count || impl_->last_exported || count != impl_->last_count ||
      !prefix || !*prefix || !records || reinterpret_cast<uintptr_t>(records) % alignof(sampling_export_job))
    return fail(err, errc::invalid_graph, 0, "sampling export needs one current successful wave and stable records");
  uint64_t span{};
  if (!checked_mul(count, sizeof(sampling_export_job), span) || span > __SIZE_MAX__ ||
      span > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(records))
    return fail(err, errc::overflow, 0, "sampling export-record span overflow");
  auto& s = *impl_;
  if (overlap(records, span, s.jobs.data(), s.jobs.size() * sizeof(sampling_job)) ||
      overlap(records, span, s.records.data(), s.records.size() * sizeof(sampling_session_job_record)) ||
      overlap(records, span, s.waves.data(), s.waves.size() * sizeof(sampling_session_wave_record)) ||
      overlap(records, span, &s.original, sizeof(graph)) ||
      overlap(records, span, &s.controller, sizeof(memory_budget)) ||
      overlap(records, span, s.original.memory, sizeof(memory_budget)) ||
      overlap(records, span, &s, sizeof(sampling_session_impl)))
    return fail(err, errc::invalid_graph, 0, "sampling export records overlap borrowed controller/source records");
  // All fallible state/span preflight precedes caller-record mutation. These
  // records borrow successful joined sampling jobs, never owning/moving them.
  for (size_t i = 0; i < count; ++i) {
    if (s.jobs[i].status != sampling_job_status::succeeded)
      return fail(err, errc::invalid_graph, i, "sampling export wave contains an unsuccessful kernel");
    if (overlap(records, span, &s.owners[i], sizeof(owned_graph)))
      return fail(err, errc::invalid_graph, i, "sampling export records overlap private output owners");
  }
  // Fixed, bounded controller-stack staging (at most 64 observation records),
  // not another heap/root/quota. It preserves caller records on executor
  // admission failure; ordinary observation assignments are not graph copies.
  sampling_export_job staged[64]{};
  for (size_t i = 0; i < count; ++i) staged[i] = {.sample = s.jobs.data() + i};
  const bool success = s.executor.run_exports(s.sampler, s.options.seed, prefix, staged, count, metrics, err);
  if (metrics.started) {
    for (size_t i = 0; i < count; ++i) records[i] = staged[i];
    if (!success) s.failed = true;
    else s.last_exported = true;
  }
  return success;
}
bool sampling_session::spr_wave(const sampling_spr_options& requested, sampling_spr_job* records,
                               size_t count, sampling_spr_batch_metrics& metrics, error& err) noexcept {
  err = {}; metrics = {};
  if (!impl_ || !impl_->ready || impl_->failed || !impl_->options.spr_enabled ||
      !impl_->last_count || impl_->last_spr_complete || count != impl_->last_count ||
      !records || reinterpret_cast<uintptr_t>(records) % alignof(sampling_spr_job))
    return fail(err, errc::invalid_graph, 0, "sampled SPR needs one current successful wave and stable records");
  uint64_t span{};
  if (!checked_mul(count, sizeof(sampling_spr_job), span) || span > __SIZE_MAX__ ||
      span > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(records))
    return fail(err, errc::overflow, 0, "sampled SPR record span overflow");
  auto& s = *impl_;
  auto protected_overlap = [&](const void* address, uint64_t bytes) noexcept {
    if (overlap(address, bytes, &s, sizeof(sampling_session_impl)) ||
        overlap(address, bytes, &s.original, sizeof(graph)) ||
        overlap(address, bytes, &s.controller, sizeof(memory_budget)) ||
        overlap(address, bytes, s.original.memory, sizeof(memory_budget)) ||
        overlap(address, bytes, &requested, sizeof(sampling_spr_options)) ||
        overlap(address, bytes, s.jobs.data(), s.jobs.size() * sizeof(sampling_job)) ||
        overlap(address, bytes, s.records.data(), s.records.size() * sizeof(sampling_session_job_record)) ||
        overlap(address, bytes, s.waves.data(), s.waves.size() * sizeof(sampling_session_wave_record))) return true;
    for (size_t i = 0; i < s.owners.size(); ++i)
      if (overlap(address, bytes, s.owners.data() + i, sizeof(owned_graph))) return true;
    return false;
  };
  if (protected_overlap(records, span))
    return fail(err, errc::invalid_graph, 0, "sampled SPR records overlap borrowed session owners/journals");
  // Only bounded controller-stack observations are staged. They keep caller
  // records unchanged on rejected admission; no graph payload is copied.
  sampling_spr_job staged[64]{};
  for (size_t i = 0; i < count; ++i) {
    const auto& record = records[i]; uint64_t move_span{};
    if (s.jobs[i].status != sampling_job_status::succeeded || !record.snapshot ||
        reinterpret_cast<uintptr_t>(record.snapshot) % alignof(graph) ||
        protected_overlap(record.snapshot, sizeof(graph)) ||
        overlap(record.snapshot, sizeof(graph), records, span))
      return fail(err, errc::invalid_graph, i, "sampled SPR needs fresh caller snapshot objects outside session owners");
    if (!checked_mul(record.move_capacity, sizeof(spr_result), move_span) || move_span > __SIZE_MAX__ ||
        (move_span && move_span > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(record.moves)))
      return fail(err, errc::overflow, i, "sampled SPR transcript capacity overflow");
    if (protected_overlap(record.moves, move_span) || overlap(record.moves, move_span, records, span))
      return fail(err, errc::invalid_graph, i, "sampled SPR transcripts overlap borrowed session owners/journals");
    staged[i] = {.sample=s.jobs.data() + i, .snapshot=record.snapshot,
      .moves=record.moves, .move_capacity=record.move_capacity};
  }
  const bool success = s.executor.run_spr(s.sampler, requested, staged, count, metrics, err);
  if (metrics.started) {
    for (size_t i = 0; i < count; ++i) records[i] = staged[i];
    if (!success) s.failed = true;
    else s.last_spr_complete = true;
  }
  return success;
}
const graph* sampling_session::source() const noexcept { return impl_ ? &impl_->original : nullptr; }
const sampling_job* sampling_session::last_wave(size_t& count) const noexcept {
  count = impl_ ? impl_->last_count : 0; return count ? impl_->jobs.data() : nullptr;
}
const sampling_session_wave_record* sampling_session::wave_journal(size_t& count) const noexcept {
  count = impl_ ? size_t(impl_->observations.attempted_waves) : 0; return count ? impl_->waves.data() : nullptr;
}
const sampling_session_job_record* sampling_session::job_journal(size_t& count) const noexcept {
  count = impl_ ? impl_->published_jobs : 0; return count ? impl_->records.data() : nullptr;
}
sampling_session_metrics sampling_session::metrics() const noexcept {
  if (!impl_) return {};
  const auto& s = *impl_; auto result = s.observations;
  account(s.controller, result);
  if (s.original.memory != &s.controller) account(*s.original.memory, result);
  account(s.preparation_memory, result);
  for (size_t i = 0; i < s.owners.size(); ++i) account(s.owners[i].memory, result);
  result.preparation_budget = observe(s.preparation_memory);
  result.retained_virtual_bytes = s.virtual_live(); result.retained_index_bytes = s.retained_index();
  return result;
}
sampling_budget_observation sampling_session::graph_budget(size_t slot) const noexcept {
  return impl_ && slot < impl_->owners.size() ? observe(impl_->owners[slot].memory) : sampling_budget_observation{};
}
bool sampling_session::terminal() const noexcept { return !impl_ || !impl_->ready || impl_->failed || impl_->finished; }

}  // namespace ogi_phylo
