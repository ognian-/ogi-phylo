#include <ogi_phylo/scored_spr_session.hpp>
#include <ogi/owned_object_array.hpp>

namespace ogi_phylo {
namespace {
uint64_t add(uint64_t a, uint64_t b) noexcept {
  return b > __UINT64_MAX__ - a ? __UINT64_MAX__ : a + b;
}
scored_spr_budget_observation observe(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
scored_spr_graph_observation observe(const graph& value) noexcept {
  return {value.nodes.size(), value.edges.size(), value.mutations.size(), value.alleles.size(),
    value.pool.metrics.planned_bytes, value.pool.metrics.reserved_bytes,
    value.pool.metrics.metadata_bytes, value.genome_storage.index_bytes(), value.pool.metrics.virtual_bytes};
}
struct owned_graph {
  memory_budget memory;
  graph value{};
  explicit owned_graph(uint64_t limit) noexcept : memory{limit} {}
};
bool reset(owned_graph& owner, error& err) noexcept {
  owner.value.~graph();
  ::new (static_cast<void*>(&owner.value)) graph{};
  return !owner.memory.current() ||
    fail(err, errc::invalid_graph, 0, "session retired graph retains a budget charge");
}
bool fresh(const graph& value) noexcept {
  return !value.memory && !value.finalized && !value.nodes.size() && !value.edges.size() &&
    !value.mutations.size() && !value.alleles.size() && !value.strings.size() &&
    !value.samples.size() && !value.annotations.size() && !value.outgoing.size() &&
    !value.incoming.size() && !value.topological.size();
}
}  // namespace

struct scored_spr_session_impl {
  memory_budget& controller;
  const graph& source;
  scored_spr_session_options options;
  memory_budget merge_memory;
  merge_dag merger{};
  // Stored providers borrow this immovable pimpl, never a caller's error slot.
  error owner_allocation_error{};
  ogi::owned_object_array<owned_graph> outputs, work;
  size_t incumbent_slot{}, last_count{}, published_candidates{};
  const graph* last_source{};
  buffer<scored_spr_job> jobs;
  buffer<scored_spr_proposal> logs;
  buffer<scored_spr_candidate_record> candidates;
  buffer<scored_spr_round_record> rounds;
  scored_spr_session_metrics observations{};
  bool ready{}, failed{}, finished{};

  scored_spr_session_impl(memory_budget& memory, const graph& original,
                          const scored_spr_session_options& requested) noexcept
      : controller{memory}, source{original}, options{requested}, merge_memory{requested.merge_bytes},
        jobs{memory}, logs{memory}, candidates{memory}, rounds{memory} {
    options.graphs.memory = &controller;
  }
  scored_spr_session_impl(const scored_spr_session_impl&)=delete;
  scored_spr_session_impl& operator=(const scored_spr_session_impl&)=delete;
  scored_spr_session_impl(scored_spr_session_impl&&)=delete;
  scored_spr_session_impl& operator=(scored_spr_session_impl&&)=delete;
  ~scored_spr_session_impl() {
    work.reset(); outputs.reset();
  }
  bool prepare_owners(ogi::owned_object_array<owned_graph>& bank, size_t count,
                      error& err) noexcept {
    owner_allocation_error={};
    const ogi::byte_callback_allocator provider{this,
      [](void* context,size_t bytes) noexcept -> void* {
        auto& self=*static_cast<scored_spr_session_impl*>(context);
        return self.controller.allocate(bytes,self.owner_allocation_error);
      },[](void* context,void* allocation) noexcept {
        static_cast<scored_spr_session_impl*>(context)->controller.deallocate(allocation);
      }};
    const auto allocated=bank.try_allocate(count,provider);
    if(!allocated) {
      if(owner_allocation_error.code!=errc::none){err=owner_allocation_error;return false;}
      return fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::resource_limit,
        0,"session owner-slot allocation overflow");
    }
    for(size_t i=0;i<count;++i)if(!bank.try_emplace_back(options.job_bytes))
      return fail(err,errc::invalid_graph,i,"session owner-slot prefix exceeds prepared storage");
    return true;
  }
  uint64_t external_current() const noexcept {
    return source.memory == &controller ? 0 : source.memory->current();
  }
  uint64_t live() const noexcept {
    uint64_t value = add(controller.current(), external_current());
    value = add(value, merge_memory.current());
    for (size_t i = 0; i < outputs.size(); ++i) value = add(value, outputs[i].memory.current());
    for (size_t i = 0; i < work.size(); ++i) value = add(value, work[i].memory.current());
    return value;
  }
  uint64_t virtual_live() const noexcept {
    uint64_t value = add(source.pool.metrics.virtual_bytes, merger.metrics.virtual_bytes);
    for (size_t i = 0; i < outputs.size(); ++i) value = add(value, outputs[i].value.pool.metrics.virtual_bytes);
    for (size_t i = 0; i < work.size(); ++i) value = add(value, work[i].value.pool.metrics.virtual_bytes);
    return value;
  }
  void acquire(const scored_spr_graph_observation& value) noexcept {
    observations.acquired_planned_bytes = add(observations.acquired_planned_bytes, value.planned_bytes);
    observations.acquired_reserved_bytes = add(observations.acquired_reserved_bytes, value.reserved_bytes);
    observations.acquired_metadata_bytes = add(observations.acquired_metadata_bytes, value.metadata_bytes);
    observations.acquired_virtual_bytes = add(observations.acquired_virtual_bytes, value.virtual_bytes);
  }
  bool prepare(error& err) noexcept {
    uint64_t candidate_count{}, proposal_count{};
    if (!checked_mul(options.rounds, options.candidates, candidate_count) || candidate_count > __SIZE_MAX__ ||
        !checked_mul(candidate_count, options.max_attempts, proposal_count) || proposal_count > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "session complete journal plan overflow");
    uint64_t planned{};
    if (!checked_add(controller.current(), external_current(), planned) ||
        !checked_add(planned, options.job_bytes, planned) ||
        !checked_add(planned, options.job_bytes, planned) ||
        !checked_add(planned, options.merge_bytes, planned))
      return fail(err, errc::overflow, 0, "session root admission overflow");
    auto root = [&](uint64_t count, uint64_t width, uint64_t slack = 0) noexcept {
      uint64_t bytes{};
      return checked_mul(count, width, bytes) && checked_add(bytes, slack, bytes) &&
        checked_add(bytes, 16, bytes) && checked_add(planned, bytes, planned);
    };
    if (!root(options.candidates + 1, sizeof(owned_graph), alignof(owned_graph) - 1) ||
        !root(options.candidates, sizeof(owned_graph), alignof(owned_graph) - 1) ||
        !root(options.candidates, sizeof(scored_spr_job)) ||
        !root(proposal_count, sizeof(scored_spr_proposal)) ||
        !root(candidate_count, sizeof(scored_spr_candidate_record)) ||
        !root(options.rounds, sizeof(scored_spr_round_record)))
      return fail(err, errc::overflow, 0, "session complete journal/root charge overflow");
    if (planned > options.batch.aggregate_owned_bytes)
      return fail(err, errc::resource_limit, 0, "session journals and normalization quotas exceed aggregate cap");
    if (!prepare_owners(outputs, size_t(options.candidates + 1), err) ||
        !prepare_owners(work, size_t(options.candidates), err) ||
        !jobs.resize(size_t(options.candidates), err) || !logs.resize(size_t(proposal_count), err) ||
        !candidates.resize(size_t(candidate_count), err) || !rounds.resize(size_t(options.rounds), err)) return false;
    uint64_t admission{};
    if (!checked_add(controller.current(), external_current(), admission) ||
        !checked_add(admission, options.job_bytes, admission) ||
        !checked_add(admission, options.job_bytes, admission) ||
        !checked_add(admission, options.merge_bytes, admission))
      return fail(err, errc::overflow, 0, "session normalization admission overflow");
    observations.aggregate_admission_bytes = admission;
    if (admission > options.batch.aggregate_owned_bytes)
      return fail(err, errc::resource_limit, 0, "session normalization and merge reservation exceed aggregate cap");
    if (options.batch.cancellation.stop_requested())
      return fail(err, errc::unsupported, 0, "session cancelled before normalization");
    const auto started = clock_ns();
    tree_fitch normalizer{};
    auto validation_options = options.graphs; validation_options.memory = &work[0].memory;
    auto output_options = options.graphs; output_options.memory = &outputs[0].memory;
    if (!normalizer.initialize(source, validation_options, err) ||
        !normalizer.reassign(outputs[0].value, output_options, options.algorithm,
                             observations.normalization, err) ||
        !normalizer.verify(outputs[0].value, output_options, options.algorithm,
                           err, &observations.normalization_validation)) return false;
    observations.normalization_ns = clock_ns() - started;
    observations.initial_score = observations.score = observations.normalization.score;
    acquire(observe(source)); acquire(observe(outputs[0].value));
    auto merge_options = options.graphs; merge_options.memory = &merge_memory;
    const auto merge_started = clock_ns();
    if (!merger.initialize(merge_options, err) || !merger.add(outputs[0].value, err)) return false;
    observations.merge_ns = clock_ns() - merge_started;
    observations.virtual_peak_upper_bound_bytes = virtual_live();
    ready = true; return true;
  }
  void capture(size_t round) noexcept {
    uint64_t graph_planned = outputs[incumbent_slot].value.pool.metrics.planned_bytes;
    uint64_t graph_reserved = outputs[incumbent_slot].value.pool.metrics.reserved_bytes;
    uint64_t graph_metadata = outputs[incumbent_slot].value.pool.metrics.metadata_bytes;
    uint64_t graph_virtual = outputs[incumbent_slot].value.pool.metrics.virtual_bytes;
    uint64_t candidate_virtual = add(add(source.pool.metrics.virtual_bytes, graph_virtual), merger.metrics.virtual_bytes);
    for (size_t i = 0; i < last_count; ++i) {
      const auto& job = jobs[i];
      auto& record = candidates[round * jobs.size() + i];
      record.status = job.status; record.metrics = job.metrics;
      record.problem = {job.problem.code, job.problem.offset};
      record.work_budget = observe(*job.options.snapshot.memory);
      record.output_budget = observe(*job.options.output.memory);
      record.snapshot = observe(*job.snapshot); record.output = observe(*job.output);
      acquire(record.snapshot); acquire(record.output);
      const auto& w = job.metrics.working;
      observations.acquired_planned_bytes = add(observations.acquired_planned_bytes, w.planned_bytes);
      observations.acquired_reserved_bytes = add(observations.acquired_reserved_bytes, w.reserved_bytes);
      observations.acquired_metadata_bytes = add(observations.acquired_metadata_bytes, w.metadata_bytes);
      observations.acquired_virtual_bytes = add(observations.acquired_virtual_bytes, w.virtual_bytes);
      graph_planned = add(graph_planned, add(w.planned_bytes, add(record.snapshot.planned_bytes, record.output.planned_bytes)));
      graph_reserved = add(graph_reserved, add(w.reserved_bytes, add(record.snapshot.reserved_bytes, record.output.reserved_bytes)));
      graph_metadata = add(graph_metadata, add(w.metadata_bytes, add(record.snapshot.metadata_bytes, record.output.metadata_bytes)));
      graph_virtual = add(graph_virtual, add(w.virtual_bytes, add(record.snapshot.virtual_bytes, record.output.virtual_bytes)));
      const auto working_stage = add(w.virtual_bytes, record.snapshot.virtual_bytes);
      const auto fitch_stage = add(record.snapshot.virtual_bytes, record.output.virtual_bytes);
      candidate_virtual = add(candidate_virtual, working_stage > fitch_stage ? working_stage : fitch_stage);
    }
    const auto& batch = rounds[round].batch;
    // Batch totals contain this round's incumbent/working/snapshot/output once.
    // Remove those before acquiring released runtime roots into session history.
    const auto runtime_planned = batch.planned_bytes >= graph_planned ? batch.planned_bytes - graph_planned : 0;
    const auto runtime_reserved = batch.reserved_bytes >= graph_reserved ? batch.reserved_bytes - graph_reserved : 0;
    const auto runtime_metadata = batch.metadata_bytes >= graph_metadata ? batch.metadata_bytes - graph_metadata : 0;
    const auto runtime_virtual = batch.virtual_bytes >= graph_virtual ? batch.virtual_bytes - graph_virtual : 0;
    observations.acquired_planned_bytes = add(observations.acquired_planned_bytes, runtime_planned);
    observations.acquired_reserved_bytes = add(observations.acquired_reserved_bytes, runtime_reserved);
    observations.acquired_metadata_bytes = add(observations.acquired_metadata_bytes, runtime_metadata);
    observations.acquired_virtual_bytes = add(observations.acquired_virtual_bytes, runtime_virtual);
    observations.runtime_virtual_bytes = add(observations.runtime_virtual_bytes, runtime_virtual);
    candidate_virtual = add(candidate_virtual, runtime_virtual);
    if (candidate_virtual > observations.virtual_peak_upper_bound_bytes)
      observations.virtual_peak_upper_bound_bytes = candidate_virtual;
  }
};

uint64_t scored_spr_session_seed(uint64_t campaign, uint64_t round, uint64_t id) noexcept {
  return scored_spr_seed(scored_spr_seed(campaign, round), id);
}
scored_spr_session::~scored_spr_session() {
  if (impl_) { impl_->~scored_spr_session_impl(); memory_->deallocate(impl_); }
}
bool scored_spr_session::initialize(const graph& source, const scored_spr_session_options& options,
                                     error& err) noexcept {
  err = {};
  if (impl_ || !source.memory || !source.finalized || !source.nodes.size() ||
      !options.batch.memory || (options.graphs.memory && options.graphs.memory != options.batch.memory) ||
      !options.rounds || options.rounds > __SIZE_MAX__ || !options.candidates || options.candidates > 64 ||
      !options.job_bytes || !options.merge_bytes || !options.max_attempts || !options.algorithm.tile_sites ||
      !options.batch.workers || options.batch.workers > 64 || !options.batch.aggregate_owned_bytes)
    return fail(err, errc::invalid_graph, 0, "invalid scored-SPR session plan or source");
  memory_ = options.batch.memory;
  uint64_t initial{};
  if (!checked_add(memory_->current(), source.memory == memory_ ? 0 : source.memory->current(), initial) ||
      !checked_add(initial, sizeof(scored_spr_session_impl) + 16, initial) ||
      !checked_add(initial, options.job_bytes, initial) || !checked_add(initial, options.job_bytes, initial) ||
      !checked_add(initial, options.merge_bytes, initial))
    return fail(err, errc::overflow, 0, "session initial owner admission overflow");
  if (initial > options.batch.aggregate_owned_bytes)
    return fail(err, errc::resource_limit, 0, "session initial owner and quotas exceed aggregate cap");
  auto* allocation = memory_->allocate(sizeof(scored_spr_session_impl), err);
  if (!allocation) return false;
  impl_ = ::new (allocation) scored_spr_session_impl{*memory_, source, options};
  if (!impl_->prepare(err)) { impl_->failed = true; return false; }
  return true;
}

bool scored_spr_session::run_round(error& err, const scored_spr_session_candidate* specs,
                                   size_t count) noexcept {
  err = {};
  if (!impl_ || !impl_->ready || impl_->failed || impl_->finished)
    return fail(err, errc::invalid_graph, 0, "session is uninitialized, finished or terminal");
  auto& s = *impl_;
  if (s.observations.attempted_rounds >= s.options.rounds)
    return fail(err, errc::invalid_graph, s.options.rounds, "all bounded session rounds already ran");
  const auto round = size_t(s.observations.attempted_rounds++);
  auto& record = s.rounds[round]; record.round = round;
  record.generation_before = record.generation_after = s.observations.generation;
  record.score_before = record.score_after = s.observations.score;
  record.selection.score = s.observations.score;
  record.candidate_begin = s.published_candidates;
  record.merge_graphs_before = record.merge_graphs_after = s.merger.metrics.graphs_added;
  const auto started = clock_ns();
  auto failed = [&]() noexcept {
    s.failed = true; record.problem = {err.code, err.offset};
    record.total_ns = clock_ns() - started;
    record.owned_live_bytes = s.live(); record.retained_virtual_bytes = s.virtual_live();
    return false;
  };
  const auto retiring = clock_ns();
  s.last_count = 0; s.last_source = nullptr;
  for (size_t i = 0; i < s.work.size(); ++i) if (!reset(s.work[i], err)) return failed();
  for (size_t i = 0; i < s.outputs.size(); ++i)
    if (i != s.incumbent_slot && !reset(s.outputs[i], err)) return failed();
  record.retirement_ns = clock_ns() - retiring;
  s.observations.retirement_ns = add(s.observations.retirement_ns, record.retirement_ns);
  if ((!specs && count) || (specs && count != s.jobs.size())) {
    fail(err, errc::invalid_graph, round, "session specs must cover exactly one round"); return failed();
  }
  if (specs) {
    uint64_t bytes{}; const auto begin = reinterpret_cast<uintptr_t>(specs);
    if (begin % alignof(scored_spr_session_candidate) ||
        !checked_mul(count, sizeof(scored_spr_session_candidate), bytes) ||
        bytes > __SIZE_MAX__ || bytes > __UINTPTR_MAX__ - begin) {
      fail(err, errc::invalid_graph, round, "session candidate-spec span is misaligned or overflows"); return failed();
    }
  }
  for (size_t i = 0; i < s.jobs.size(); ++i) {
    if (specs && ((specs[i].prescribed && (!specs[i].prescribed_count ||
          specs[i].prescribed_count > s.options.max_attempts)) ||
        (!specs[i].prescribed && specs[i].prescribed_count))) {
      fail(err, errc::invalid_graph, i, "invalid session prescribed-pair bound"); return failed();
    }
    for (size_t j = 0; specs && j < i; ++j) if (specs[i].id == specs[j].id) {
      fail(err, errc::invalid_graph, i, "session logical IDs must be distinct within a round"); return failed();
    }
  }
  s.last_source = &s.outputs[s.incumbent_slot].value;
  size_t destination{};
  for (size_t i = 0; i < s.jobs.size(); ++i) {
    if (destination == s.incumbent_slot) ++destination;
    auto work_options = s.options.graphs, output_options = s.options.graphs;
    work_options.memory = &s.work[i].memory; output_options.memory = &s.outputs[destination++].memory;
    const auto id = specs ? specs[i].id : uint64_t(i);
    const auto log_begin = (round * s.jobs.size() + i) * size_t(s.options.max_attempts);
    s.jobs[i] = {.id = id, .incumbent = s.last_source, .snapshot = &s.work[i].value,
      .output = &s.outputs[destination - 1].value,
      .options = {.snapshot = work_options, .output = output_options, .algorithm = s.options.algorithm,
        .seed = scored_spr_session_seed(s.options.seed, round, id), .max_attempts = s.options.max_attempts,
        .prescribed = specs ? specs[i].prescribed : nullptr,
        .prescribed_count = specs ? specs[i].prescribed_count : 0},
      .proposals = s.logs.data() + log_begin, .proposal_capacity = size_t(s.options.max_attempts)};
    auto& candidate = s.candidates[round * s.jobs.size() + i];
    candidate.round = round; candidate.id = id; candidate.source_generation = s.observations.generation;
    candidate.source_score = s.observations.score; candidate.proposal_begin = log_begin;
    candidate.proposal_capacity = s.options.max_attempts;
  }
  s.last_count = s.jobs.size();
  record.candidate_count = s.jobs.size(); s.published_candidates += s.jobs.size();
  uint64_t excluded{};
  if (!checked_add(s.options.merge_bytes, s.external_current(), excluded) ||
      excluded > s.options.batch.aggregate_owned_bytes) {
    fail(err, errc::resource_limit, round, "session merge/source reservation exceeds aggregate cap"); return failed();
  }
  auto batch_options = s.options.batch;
  batch_options.aggregate_owned_bytes -= excluded;
  const auto batch_started = clock_ns();
  const bool batch_ok = scored_spr_batch(s.jobs.data(), s.jobs.size(), batch_options, record.batch, err);
  s.observations.candidate_ns = add(s.observations.candidate_ns, clock_ns() - batch_started);
  s.capture(round);
  // Prescribed spans are borrowed only for this call; the retained live view
  // uses its owned proposal records and must not expose expired input spans.
  for (size_t i = 0; i < s.last_count; ++i) {
    s.jobs[i].options.prescribed = nullptr; s.jobs[i].options.prescribed_count = 0;
  }
  record.aggregate_admission_bytes = add(record.batch.aggregate_reserved_bytes, excluded);
  if (record.aggregate_admission_bytes > s.observations.aggregate_admission_bytes)
    s.observations.aggregate_admission_bytes = record.aggregate_admission_bytes;
  if (!batch_ok) return failed();
  if (s.options.batch.cancellation.stop_requested()) {
    fail(err, errc::unsupported, round, "session cancelled before serial commit"); return failed();
  }
  const auto selection_started = clock_ns();
  if (!select_scored_spr(s.jobs.data(), s.jobs.size(), s.observations.score, record.selection, err)) return failed();
  record.selection_ns = clock_ns() - selection_started;
  if (record.selection.improved) {
    const auto merge_started = clock_ns();
    const auto& winner = s.jobs[size_t(record.selection.slot)];
    const bool added = s.merger.add(*winner.output, err);
    record.merge_ns = clock_ns() - merge_started;
    s.observations.merge_ns = add(s.observations.merge_ns, record.merge_ns);
    if (!added) return failed();
    // No cancellation boundary between irreversible successful add and publish.
    for (size_t i = 0; i < s.outputs.size(); ++i)
      if (&s.outputs[i].value == winner.output) { s.incumbent_slot = i; break; }
    s.observations.score = record.selection.score;
    ++s.observations.promotions; ++s.observations.generation;
    record.promoted = true;
  }
  record.generation_after = s.observations.generation; record.score_after = s.observations.score;
  record.merge_graphs_after = s.merger.metrics.graphs_added;
  record.completed = true; ++s.observations.completed_rounds;
  record.owned_live_bytes = s.live(); record.retained_virtual_bytes = s.virtual_live();
  if (record.retained_virtual_bytes > s.observations.virtual_peak_upper_bound_bytes)
    s.observations.virtual_peak_upper_bound_bytes = record.retained_virtual_bytes;
  record.total_ns = clock_ns() - started; return true;
}

const graph* scored_spr_session::incumbent() const noexcept {
  return impl_ && impl_->ready ? &impl_->outputs[impl_->incumbent_slot].value : nullptr;
}
uint64_t scored_spr_session::score() const noexcept { return impl_ ? impl_->observations.score : 0; }
uint64_t scored_spr_session::generation() const noexcept { return impl_ ? impl_->observations.generation : 0; }
bool scored_spr_session::terminal() const noexcept { return !impl_ || impl_->failed || impl_->finished; }
const graph* scored_spr_session::last_round_source() const noexcept { return impl_ ? impl_->last_source : nullptr; }
const scored_spr_job* scored_spr_session::last_round(size_t& count) const noexcept {
  count = impl_ ? impl_->last_count : 0; return count ? impl_->jobs.data() : nullptr;
}
const scored_spr_round_record* scored_spr_session::round_journal(size_t& count) const noexcept {
  count = impl_ ? size_t(impl_->observations.attempted_rounds) : 0;
  return count ? impl_->rounds.data() : nullptr;
}
const scored_spr_candidate_record* scored_spr_session::candidate_journal(size_t& count) const noexcept {
  count = impl_ ? impl_->published_candidates : 0;
  return count ? impl_->candidates.data() : nullptr;
}
const scored_spr_proposal* scored_spr_session::proposals(size_t& count) const noexcept {
  count = impl_ ? impl_->logs.size() : 0; return count ? impl_->logs.data() : nullptr;
}
scored_spr_session_metrics scored_spr_session::metrics() const noexcept {
  if (!impl_) return {};
  const auto& s = *impl_; auto result = s.observations;
  auto account = [&](const memory_budget& memory) noexcept {
    result.owned_live_bytes = add(result.owned_live_bytes, memory.current());
    result.owned_peak_upper_bound_bytes = add(result.owned_peak_upper_bound_bytes, memory.peak());
    result.scratch_peak_upper_bound_bytes = add(result.scratch_peak_upper_bound_bytes, memory.scratch_peak());
    result.allocation_count = add(result.allocation_count, memory.allocation_count());
    result.tracked_copy_bytes = add(result.tracked_copy_bytes, memory.tracked_copy_bytes());
  };
  account(s.controller); if (s.source.memory != &s.controller) account(*s.source.memory);
  account(s.merge_memory);
  for (size_t i = 0; i < s.outputs.size(); ++i) account(s.outputs[i].memory);
  for (size_t i = 0; i < s.work.size(); ++i) account(s.work[i].memory);
  result.retained_virtual_bytes = s.virtual_live();
  result.retained_index_bytes = add(s.source.genome_storage.index_bytes(), s.merger.metrics.index_bytes);
  for (size_t i = 0; i < s.outputs.size(); ++i)
    result.retained_index_bytes = add(result.retained_index_bytes, s.outputs[i].value.genome_storage.index_bytes());
  for (size_t i = 0; i < s.work.size(); ++i)
    result.retained_index_bytes = add(result.retained_index_bytes, s.work[i].value.genome_storage.index_bytes());
  result.acquired_planned_bytes = add(result.acquired_planned_bytes, s.merger.metrics.planned_bytes);
  result.acquired_reserved_bytes = add(result.acquired_reserved_bytes, s.merger.metrics.reserved_bytes);
  result.acquired_metadata_bytes = add(result.acquired_metadata_bytes, s.merger.metrics.metadata_bytes);
  result.acquired_virtual_bytes = add(result.acquired_virtual_bytes, s.merger.metrics.virtual_bytes);
  result.merge_budget = observe(s.merge_memory);
  return result;
}
const merge_metrics& scored_spr_session::merge_observations() const noexcept {
  static const merge_metrics empty{}; return impl_ ? impl_->merger.metrics : empty;
}
scored_spr_budget_observation scored_spr_session::output_budget(size_t slot) const noexcept {
  return impl_ && slot < impl_->outputs.size() ? observe(impl_->outputs[slot].memory) : scored_spr_budget_observation{};
}
scored_spr_budget_observation scored_spr_session::work_budget(size_t slot) const noexcept {
  return impl_ && slot < impl_->work.size() ? observe(impl_->work[slot].memory) : scored_spr_budget_observation{};
}
bool scored_spr_session::snapshot_merged(graph& destination, const load_options& options,
                                         error& err) const noexcept {
  err = {};
  if (!impl_ || !impl_->ready || impl_->failed || impl_->finished ||
      impl_->observations.completed_rounds != impl_->options.rounds)
    return fail(err, errc::invalid_graph, 0, "final snapshot requires a complete successful bounded session");
  auto& s = *impl_;
  if (s.options.batch.cancellation.stop_requested()) {
    s.failed = true;
    return fail(err, errc::unsupported, 0, "session cancelled before final snapshot");
  }
  const auto* memory = options.memory;
  bool aliases = !memory || memory == &s.controller || memory == s.source.memory || memory == &s.merge_memory;
  aliases = aliases || &destination == &s.source;
  for (size_t i = 0; i < s.outputs.size(); ++i)
    aliases = aliases || memory == &s.outputs[i].memory || &destination == &s.outputs[i].value;
  for (size_t i = 0; i < s.work.size(); ++i)
    aliases = aliases || memory == &s.work[i].memory || &destination == &s.work[i].value;
  if (aliases || memory->current() || !fresh(destination))
    return fail(err, errc::invalid_graph, 0, "session final output needs a fresh graph and distinct fresh budget");
  uint64_t admission{};
  if (!checked_add(s.live(), memory->limit(), admission))
    return fail(err, errc::overflow, 0, "session final snapshot admission overflow");
  if (admission > s.options.batch.aggregate_owned_bytes)
    return fail(err, errc::resource_limit, 0, "session final output quota exceeds aggregate cap");
  if (admission > s.observations.aggregate_admission_bytes) s.observations.aggregate_admission_bytes = admission;
  const auto snapshot_started = clock_ns();
  const bool snapped = s.merger.snapshot(destination, options, err);
  s.observations.final_snapshot_ns = clock_ns() - snapshot_started;
  if (!snapped) { s.failed = true; return false; }
  const auto validation_started = clock_ns();
  const bool valid = validate_semantics(destination, options, err);
  s.observations.final_validation_ns = clock_ns() - validation_started;
  if (!valid) { s.failed = true; return false; }
  s.finished = true; return true;
}

}  // namespace ogi_phylo
