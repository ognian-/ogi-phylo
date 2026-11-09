#include <ogi_phylo/anchored_session.hpp>
#include <ogi/owned_object_array.hpp>

namespace ogi_phylo {
namespace {
uint64_t add(uint64_t a, uint64_t b) noexcept {
  return b > __UINT64_MAX__ - a ? __UINT64_MAX__ : a + b;
}
anchored_budget_observation observe(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
anchored_graph_observation observe(const graph& value) noexcept {
  return {value.nodes.size(), value.edges.size(), value.mutations.size(), value.alleles.size(),
    value.pool.metrics.planned_bytes, value.pool.metrics.reserved_bytes,
    value.pool.metrics.metadata_bytes, value.genome_storage.index_bytes(), value.pool.metrics.virtual_bytes};
}
struct owned_graph {
  memory_budget memory;
  graph value{};
  explicit owned_graph(uint64_t limit) noexcept : memory{limit} {}
};
bool fresh(const graph& value) noexcept {
  return !value.memory && !value.finalized && !value.nodes.size() && !value.edges.size() &&
    !value.mutations.size() && !value.alleles.size() && !value.strings.size() &&
    !value.samples.size() && !value.annotations.size() && !value.outgoing.size() &&
    !value.incoming.size() && !value.topological.size();
}
bool valid_span(const void* pointer, uint64_t count, uint64_t width, uint64_t alignment) noexcept {
  uint64_t bytes{}; const auto begin = reinterpret_cast<uintptr_t>(pointer);
  return pointer && !(begin % alignment) && checked_mul(count, width, bytes) &&
    bytes <= __SIZE_MAX__ && bytes <= __UINTPTR_MAX__ - begin;
}
}  // namespace

struct anchored_session_impl {
  memory_budget& controller;
  const graph& original;
  anchored_session_options options;
  anchored_source source_atlas{};
  memory_budget merge_memory;
  merge_dag merger{};
  // Stored provider and diagnostics outlive every fixed owner bank.
  error owner_allocation_error{};
  ogi::owned_object_array<owned_graph> owners;
  size_t last_count{}, published_jobs{};
  buffer<uint64_t> roots;
  buffer<anchor_handle> handles;
  buffer<anchored_job> jobs;
  buffer<scored_spr_proposal> logs;
  // Copy optional synchronous prescribed streams BEFORE retiring live views.
  // The caller may obtain those values from a previous graph generation.
  buffer<scored_spr_pair> pairs;
  buffer<anchored_session_job_record> job_records;
  buffer<anchored_session_wave_record> waves;
  anchored_session_metrics observations{};
  bool ready{}, failed{}, finished{};

  anchored_session_impl(memory_budget& memory, const graph& source,
                        const anchored_session_options& requested) noexcept
      : controller{memory}, original{source}, options{requested}, merge_memory{requested.merge_bytes},
        roots{memory}, handles{memory}, jobs{memory}, logs{memory}, pairs{memory},
        job_records{memory}, waves{memory} {
    options.graphs.memory = &controller;
    observations.generation = options.generation;
  }
  anchored_session_impl(const anchored_session_impl&)=delete;
  anchored_session_impl& operator=(const anchored_session_impl&)=delete;
  anchored_session_impl(anchored_session_impl&&)=delete;
  anchored_session_impl& operator=(anchored_session_impl&&)=delete;
  ~anchored_session_impl() {owners.reset();}
  bool prepare_owners(size_t count,error& err) noexcept {
    owner_allocation_error={};
    const ogi::byte_callback_allocator provider{this,
      [](void* context,size_t bytes) noexcept -> void* {
        auto& self=*static_cast<anchored_session_impl*>(context);
        return self.controller.allocate(bytes,self.owner_allocation_error);
      },[](void* context,void* allocation) noexcept {
        static_cast<anchored_session_impl*>(context)->controller.deallocate(allocation);
      }};
    const auto allocated=owners.try_allocate(count,provider);
    if(!allocated) {
      if(owner_allocation_error.code!=errc::none){err=owner_allocation_error;return false;}
      return fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::resource_limit,
        0,"anchored session owner span cannot be prepared");
    }
    for(size_t i=0;i<count;++i)if(!owners.try_emplace_back(options.job_bytes))
      return fail(err,errc::invalid_graph,i,"anchored session owner prefix exceeds prepared storage");
    return true;
  }
  owned_graph& owner(size_t slot, unsigned phase) noexcept { return owners[slot * 4 + phase]; }
  const owned_graph& owner(size_t slot, unsigned phase) const noexcept { return owners[slot * 4 + phase]; }
  uint64_t external_current() const noexcept {
    return original.memory == &controller ? 0 : original.memory->current();
  }
  uint64_t live() const noexcept {
    uint64_t value = add(add(controller.current(), external_current()), merge_memory.current());
    for (size_t i = 0; i < owners.size(); ++i) value = add(value, owners[i].memory.current());
    return value;
  }
  uint64_t virtual_live() const noexcept {
    uint64_t value = add(original.pool.metrics.virtual_bytes, merger.metrics.virtual_bytes);
    for (size_t i = 0; i < owners.size(); ++i) value = add(value, owners[i].value.pool.metrics.virtual_bytes);
    return value;
  }
  uint64_t retained_index() const noexcept {
    uint64_t value = add(source_atlas.metrics().index_bytes,
      add(original.genome_storage.index_bytes(), merger.metrics.index_bytes));
    for (size_t i = 0; i < owners.size(); ++i) value = add(value, owners[i].value.genome_storage.index_bytes());
    return value;
  }
  bool admission(error& err) noexcept {
    uint64_t quotas{}, value{};
    if (!checked_mul(options.width, 4, quotas) || !checked_mul(quotas, options.job_bytes, quotas) ||
        !checked_add(controller.current(), external_current(), value) ||
        !checked_add(value, quotas, value) || !checked_add(value, options.merge_bytes, value))
      return fail(err, errc::overflow, 0, "anchored session persistent admission overflow");
    if (value > options.batch.aggregate_owned_bytes)
      return fail(err, errc::resource_limit, 0, "anchored session owners and quotas exceed aggregate cap");
    if (value > observations.aggregate_admission_bytes) observations.aggregate_admission_bytes = value;
    return true;
  }
  bool atlas_admission(error& err) noexcept {
    const auto n=original.nodes.size(),e=original.edges.size();
    if(!n||original.root>=n||e!=n-1||original.incoming.size()!=e||original.outgoing.size()!=e||
       original.topological.size()!=n||original.nodes[original.root].outgoing_count!=1)
      return fail(err,errc::unsupported,0,"anchored session source needs an ordinary eligible tree");
    // Guarantee that successful structural validation takes its TREE fast
    // path, never the DAG leaf-set workspace, before admitting atlas setup.
    for(uint64_t id=0;id<n;++id){const auto& node=original.nodes[id];
      if(node.incoming_count!=(id==original.root?0:1)||
         node.outgoing_begin>e||node.outgoing_count>e-node.outgoing_begin||
         node.incoming_begin>e||node.incoming_count>e-node.incoming_begin||
         (id!=original.root&&node.outgoing_count==1))
        return fail(err,errc::unsupported,id,"anchored session source has non-tree adjacency");
      for(uint64_t j=0;j<node.outgoing_count;++j){const auto edge_id=original.outgoing[node.outgoing_begin+j];
        if(edge_id>=e||original.edges[edge_id].parent!=id||original.edges[edge_id].clade!=j)
          return fail(err,errc::unsupported,id,"anchored session source has alternatives or invalid adjacency");}
      for(uint64_t j=0;j<node.incoming_count;++j){const auto edge_id=original.incoming[node.incoming_begin+j];
        if(edge_id>=e||original.edges[edge_id].child!=id)
          return fail(err,errc::unsupported,id,"anchored session incoming adjacency is invalid");}
    }
    uint64_t maximum_mutations{};
    for(uint64_t id=0;id<e;++id)if(original.edges[id].mutation_count>maximum_mutations)
      maximum_mutations=original.edges[id].mutation_count;
    // Conservative setup reservation, not a fake allocation charge:
    // structure <=8N+E+32, mutation write old/new growth <=32maxM+32,
    // leaf-ID growth <=24N+32, atlas four indexes plus DFS stack <=40N.
    // 4096 covers their headers and the current fixed atlas implementation.
    uint64_t workspace{},mutation_bytes{},quotas{},value{};
    if(!checked_mul(n,40,workspace)||!checked_add(workspace,e,workspace)||
       !checked_mul(maximum_mutations,32,mutation_bytes)||!checked_add(workspace,mutation_bytes,workspace)||
       !checked_add(workspace,4096,workspace)||!checked_mul(options.width*4,options.job_bytes,quotas)||
       !checked_add(controller.current(),external_current(),value)||!checked_add(value,quotas,value)||
       !checked_add(value,options.merge_bytes,value)||!checked_add(value,workspace,value))
      return fail(err,errc::overflow,0,"anchored session atlas setup admission overflow");
    if(value>options.batch.aggregate_owned_bytes)
      return fail(err,errc::resource_limit,0,"anchored session atlas setup exceeds aggregate cap");
    if(value>observations.aggregate_admission_bytes)observations.aggregate_admission_bytes=value;
    return true;
  }
  bool prepare(error& err) noexcept {
    uint64_t total{}, proposal_count{}, pair_count{}, owner_bytes{}, planned{};
    if (!checked_mul(options.width, options.waves, total) ||
        !checked_mul(total, options.max_attempts, proposal_count) || proposal_count > __SIZE_MAX__ ||
        !checked_mul(options.width, options.max_attempts, pair_count) || pair_count > __SIZE_MAX__ ||
        !checked_mul(options.width * 4, sizeof(owned_graph), owner_bytes) ||
        !checked_add(owner_bytes, alignof(owned_graph) - 1, owner_bytes) || owner_bytes > __SIZE_MAX__ ||
        !checked_add(controller.current(), external_current(), planned))
      return fail(err, errc::overflow, 0, "anchored session complete journal/slot plan overflow");
    auto charge = [&](uint64_t count, uint64_t width) noexcept {
      uint64_t bytes{};
      return checked_mul(count, width, bytes) && checked_add(bytes, 16, bytes) &&
        checked_add(planned, bytes, planned);
    };
    uint64_t quotas{};
    if (!charge(1, owner_bytes) || !charge(options.root_count, sizeof(uint64_t)) ||
        !charge(options.root_count, sizeof(anchor_handle)) || !charge(options.width, sizeof(anchored_job)) ||
        !charge(proposal_count, sizeof(scored_spr_proposal)) || !charge(pair_count, sizeof(scored_spr_pair)) ||
        !charge(total, sizeof(anchored_session_job_record)) || !charge(options.waves, sizeof(anchored_session_wave_record)) ||
        !checked_mul(options.width * 4, options.job_bytes, quotas) ||
        !checked_add(planned, quotas, planned) || !checked_add(planned, options.merge_bytes, planned))
      return fail(err, errc::overflow, 0, "anchored session root/quota plan overflow");
    if (planned > options.batch.aggregate_owned_bytes)
      return fail(err, errc::resource_limit, 0, "anchored session complete journals exceed aggregate cap");
    if (!roots.resize(options.root_count, err)) return false;
    memcpy(roots.data(), options.roots, roots.size() * sizeof(uint64_t));
    controller.note_copy(roots.size() * sizeof(uint64_t));
    options.roots = nullptr; options.root_count = 0;
    if(!prepare_owners(size_t(options.width*4),err))return false;
    if (!handles.resize(roots.size(), err) || !jobs.resize(size_t(options.width), err) ||
        !logs.resize(size_t(proposal_count), err) || !pairs.resize(size_t(pair_count), err) ||
        !job_records.resize(size_t(total), err) || !waves.resize(size_t(options.waves), err)) return false;
    if (!admission(err)) return false;
    if (options.batch.cancellation.stop_requested())
      return fail(err, errc::unsupported, 0, "anchored session cancelled before source preparation");
    if (!atlas_admission(err) || !source_atlas.initialize(original, options.generation, options.graphs, err)) return false;
    // Reject invalid roots before the expensive initial merge ingestion.
    for (size_t i = 0; i < roots.size(); ++i)
      if (!source_atlas.prepare_anchor(roots[i], handles[i], err)) return false;
    if (!admission(err)) return false;
    auto merge_options = options.graphs; merge_options.memory = &merge_memory;
    if (!merger.initialize(merge_options, err) || !merger.bind_source(source_atlas, err)) return false;
    for (size_t i = 0; i < roots.size(); ++i)
      if (!merger.prepare_anchor(roots[i], handles[i], err)) return false;
    observations.acquired_planned_bytes = original.pool.metrics.planned_bytes;
    observations.acquired_reserved_bytes = original.pool.metrics.reserved_bytes;
    observations.acquired_metadata_bytes = original.pool.metrics.metadata_bytes;
    observations.acquired_virtual_bytes = original.pool.metrics.virtual_bytes;
    observations.acquired_index_bytes = add(original.genome_storage.index_bytes(), source_atlas.metrics().index_bytes);
    observations.virtual_peak_upper_bound_bytes = virtual_live();
    ready = true; return true;
  }
  bool preflight(const anchored_session_candidate* specs, size_t count,
                 size_t* prescribed_counts, error& err) noexcept {
    if ((!specs && count) || (specs && count != jobs.size()) ||
        (specs && !valid_span(specs, count, sizeof(*specs), alignof(anchored_session_candidate))))
      return fail(err, errc::invalid_graph, observations.attempted_waves,
                  "anchored session specs must cover exactly one wave");
    for (size_t i = 0; specs && i < count; ++i) {
      const auto& candidate = specs[i];
      if ((candidate.prescribed && (!candidate.prescribed_count || candidate.prescribed_count > options.max_attempts ||
            !valid_span(candidate.prescribed, candidate.prescribed_count, sizeof(scored_spr_pair), alignof(scored_spr_pair)))) ||
          (!candidate.prescribed && candidate.prescribed_count))
        return fail(err, errc::invalid_graph, i, "invalid anchored session prescribed-pair span or bound");
      prescribed_counts[i] = candidate.prescribed_count;
    }
    // Validate every input before copying/retiring anything. Copy into a bounded
    // private wave buffer, so no borrowed input pointer survives retirement.
    for (size_t i = 0; specs && i < count; ++i) if (specs[i].prescribed) {
      const auto bytes = specs[i].prescribed_count * sizeof(scored_spr_pair);
      memcpy(pairs.data() + i * size_t(options.max_attempts), specs[i].prescribed, bytes);
      controller.note_copy(bytes);
    }
    return true;
  }
  void capture(size_t wave, const uint64_t* before_allocations, const uint64_t* before_copies) noexcept {
    auto& wr = waves[wave];
    uint64_t graph_virtual = original.pool.metrics.virtual_bytes;
    uint64_t working_virtual{};
    for (size_t slot = 0; slot < last_count; ++slot) {
      const auto& job = jobs[slot]; auto& record = job_records[wr.job_begin + slot];
      record.status = job.status; record.candidate_status = job.candidate_status;
      record.problem = {job.problem.code, job.problem.offset};
      record.original_score = job.original_score; record.normalized_score = job.normalized_score;
      record.selected_score = job.selected_score; record.improved = job.improved;
      record.selected_candidate = job.selected_candidate; record.extraction = job.extraction;
      record.normalization = job.normalization; record.normalization_validation = job.normalization_validation;
      record.candidate = job.candidate; record.extraction_ns = job.extraction_ns;
      record.normalization_ns = job.normalization_ns; record.total_ns = job.total_ns;
      for (unsigned phase = 0; phase < 4; ++phase) {
        const auto& value = owner(slot, phase);
        record.budgets[phase] = observe(value.memory); record.graphs[phase] = observe(value.value);
        record.allocation_delta[phase] = value.memory.allocation_count() - before_allocations[slot * 4 + phase];
        record.copy_delta[phase] = value.memory.tracked_copy_bytes() - before_copies[slot * 4 + phase];
        const auto& g = record.graphs[phase];
        graph_virtual = add(graph_virtual, g.virtual_bytes);
        observations.acquired_index_bytes = add(observations.acquired_index_bytes, g.index_bytes);
      }
      const auto& working = job.candidate.working;
      graph_virtual = add(graph_virtual, working.virtual_bytes);
      working_virtual = add(working_virtual, working.virtual_bytes);
      observations.acquired_working_index_bytes = add(observations.acquired_working_index_bytes, working.working_index_bytes);
      observations.acquired_index_bytes = add(observations.acquired_index_bytes, working.working_index_bytes);
    }
    // Batch has the immutable source once EACH invocation. Acquire only this
    // wave's graph/working/runtime geometry; atlas and source were acquired once.
    if (wr.batch.workers_used) {
      observations.acquired_planned_bytes = add(observations.acquired_planned_bytes,
        wr.batch.planned_bytes - original.pool.metrics.planned_bytes);
      observations.acquired_reserved_bytes = add(observations.acquired_reserved_bytes,
        wr.batch.reserved_bytes - original.pool.metrics.reserved_bytes);
      observations.acquired_metadata_bytes = add(observations.acquired_metadata_bytes,
        wr.batch.metadata_bytes - original.pool.metrics.metadata_bytes);
      observations.acquired_virtual_bytes = add(observations.acquired_virtual_bytes,
        wr.batch.virtual_bytes - original.pool.metrics.virtual_bytes);
      const auto runtime_virtual = wr.batch.virtual_bytes >= graph_virtual ? wr.batch.virtual_bytes - graph_virtual : 0;
      observations.runtime_virtual_bytes = add(observations.runtime_virtual_bytes, runtime_virtual);
      const auto stage = add(virtual_live(), add(working_virtual, runtime_virtual));
      if (stage > observations.virtual_peak_upper_bound_bytes) observations.virtual_peak_upper_bound_bytes = stage;
    }
    observations.evaluated_jobs = add(observations.evaluated_jobs, wr.batch.submitted);
    observations.succeeded = add(observations.succeeded, wr.batch.succeeded);
    observations.failed = add(observations.failed, wr.batch.failed);
    observations.cancelled = add(observations.cancelled, wr.batch.cancelled);
    observations.improved = add(observations.improved, wr.batch.improved);
    observations.exhausted = add(observations.exhausted, wr.batch.exhausted);
  }
};

anchored_session::~anchored_session() {
  if (impl_) { impl_->~anchored_session_impl(); memory_->deallocate(impl_); }
}
bool anchored_session::initialize(const graph& source, const anchored_session_options& options,
                                   error& err) noexcept {
  err = {}; const auto started = clock_ns(); uint64_t total{}, last{}, initial{}, quotas{};
  if (impl_ || !source.memory || !source.finalized || !source.nodes.size() || !options.batch.memory ||
      (options.graphs.memory && options.graphs.memory != options.batch.memory) ||
      !options.waves || options.waves > 64 || !options.width || options.width > 64 ||
      (options.root_schedule != anchored_root_schedule::repeated &&
       options.root_schedule != anchored_root_schedule::wave_major) ||
      options.root_count != (options.root_schedule == anchored_root_schedule::repeated
        ? options.width : options.width * options.waves) ||
      !valid_span(options.roots, options.root_count, sizeof(uint64_t), alignof(uint64_t)) ||
      !options.job_bytes || !options.merge_bytes || !options.max_attempts || !options.algorithm.tile_sites ||
      !options.graphs.workers || options.graphs.workers > 256 || options.graphs.root_boundary.storage ||
      options.graphs.root_boundary.genome.id || options.graphs.root_boundary.genome.count ||
      !options.batch.workers || options.batch.workers > 64 || !options.batch.aggregate_owned_bytes ||
      !options.batch.worker_stack_bytes || options.batch.worker_stack_bytes > __SIZE_MAX__ ||
      !options.batch.maximum_frame_bytes || options.batch.maximum_frame_bytes > __SIZE_MAX__ ||
      (options.publication_policy != anchored_publication_policy::strict_improvement &&
       options.publication_policy != anchored_publication_policy::collect_scored_variant))
    return fail(err, errc::invalid_graph, 0, "invalid anchored session plan or source");
  if (!checked_mul(options.waves, options.width, total) || total > 4096 ||
      !checked_add(options.job_start, total - 1, last) ||
      !checked_add(options.batch.memory->current(), source.memory == options.batch.memory ? 0 : source.memory->current(), initial) ||
      !checked_add(initial, sizeof(anchored_session_impl) + 16, initial) ||
      !checked_mul(options.width * 4, options.job_bytes, quotas) ||
      !checked_add(initial, quotas, initial) || !checked_add(initial, options.merge_bytes, initial))
    return fail(err, errc::overflow, 0, "anchored session IDs, metadata or quotas overflow");
  if (initial > options.batch.aggregate_owned_bytes)
    return fail(err, errc::resource_limit, 0, "anchored session initial quotas exceed aggregate cap");
  memory_ = options.batch.memory;
  auto* allocation = memory_->allocate(sizeof(anchored_session_impl), err);
  if (!allocation) return false;
  impl_ = ::new (allocation) anchored_session_impl{*memory_, source, options};
  const bool success = impl_->prepare(err);
  impl_->observations.initialize_ns = clock_ns() - started;
  if (!success) impl_->failed = true;
  return success;
}
bool anchored_session::run_wave(error& err, const anchored_session_candidate* specs, size_t count) noexcept {
  err = {};
  if (!impl_ || !impl_->ready || impl_->failed || impl_->finished)
    return fail(err, errc::invalid_graph, 0, "anchored session is uninitialized, finished or terminal");
  auto& s = *impl_;
  if (s.observations.attempted_waves >= s.options.waves)
    return fail(err, errc::invalid_graph, s.options.waves, "all bounded anchored waves already ran");
  size_t prescribed_counts[64]{};
  if (!s.preflight(specs, count, prescribed_counts, err)) return false;
  const auto started = clock_ns(); const auto wave = size_t(s.observations.attempted_waves++);
  auto& record = s.waves[wave]; record.wave = wave; record.job_begin = s.published_jobs;
  record.merge_graphs_before = record.merge_graphs_after = s.merger.metrics.graphs_added;
  auto failed = [&]() noexcept {
    s.failed = true; record.problem = {err.code, err.offset}; record.total_ns = clock_ns() - started;
    record.merge_graphs_after = s.merger.metrics.graphs_added;
    record.owned_live_bytes = s.live(); record.retained_virtual_bytes = s.virtual_live();
    return false;
  };
  const auto retiring = clock_ns(); s.last_count = 0;
  for (size_t i = 0; i < s.owners.size(); ++i) {
    s.owners[i].value.~graph(); ::new (static_cast<void*>(&s.owners[i].value)) graph{};
    if (s.owners[i].memory.current()) {
      fail(err, errc::invalid_graph, i, "anchored retired graph retains a private budget charge"); return failed();
    }
  }
  record.retirement_ns = clock_ns() - retiring;
  s.observations.retirement_ns = add(s.observations.retirement_ns, record.retirement_ns);
  uint64_t before_allocations[256]{}, before_copies[256]{};
  for (size_t i = 0; i < s.owners.size(); ++i) {
    before_allocations[i] = s.owners[i].memory.allocation_count();
    before_copies[i] = s.owners[i].memory.tracked_copy_bytes();
  }
  for (size_t slot = 0; slot < s.jobs.size(); ++slot) {
    const auto id = s.options.job_start + wave * s.options.width + slot;
    const auto log_begin = (wave * s.jobs.size() + slot) * size_t(s.options.max_attempts);
    const auto anchor_index = s.options.root_schedule == anchored_root_schedule::wave_major
      ? wave * s.jobs.size() + slot : slot;
    auto fragment_options = s.options.graphs, normalization_options = s.options.graphs;
    auto snapshot_options = s.options.graphs, output_options = s.options.graphs;
    fragment_options.memory = &s.owner(slot, 0).memory; normalization_options.memory = &s.owner(slot, 1).memory;
    snapshot_options.memory = &s.owner(slot, 2).memory; output_options.memory = &s.owner(slot, 3).memory;
    s.jobs[slot] = {.id=id,.anchor=&s.handles[anchor_index],.fragment=&s.owner(slot,0).value,
      .normalized=&s.owner(slot,1).value,.snapshot=&s.owner(slot,2).value,.output=&s.owner(slot,3).value,
      .fragment_options=fragment_options,.normalization_options=normalization_options,
      .candidate_options={.snapshot=snapshot_options,.output=output_options,.algorithm=s.options.algorithm,
        .seed=scored_spr_seed(s.options.seed,id),.max_attempts=s.options.max_attempts,
        .prescribed=prescribed_counts[slot] ? s.pairs.data()+slot*size_t(s.options.max_attempts) : nullptr,
        .prescribed_count=prescribed_counts[slot]},
      .proposals=s.logs.data()+log_begin,.proposal_capacity=size_t(s.options.max_attempts)};
    auto& historical = s.job_records[record.job_begin + slot]; const auto& anchor = s.handles[anchor_index];
    historical.wave=wave; historical.id=id; historical.source_node=anchor.source_node();
    historical.source_parent=anchor.source_parent(); historical.source_edge=anchor.source_edge();
    historical.generation=anchor.generation(); historical.preorder_begin=anchor.preorder_begin();
    historical.preorder_end=anchor.preorder_end(); historical.proposal_begin=log_begin;
    historical.proposal_capacity=s.options.max_attempts;
  }
  s.last_count=s.jobs.size(); record.job_count=s.jobs.size(); s.published_jobs+=s.jobs.size();
  if (s.options.merge_bytes > s.options.batch.aggregate_owned_bytes) {
    fail(err,errc::resource_limit,wave,"anchored session merge reservation exceeds aggregate cap"); return failed();
  }
  auto batch_options=s.options.batch; batch_options.aggregate_owned_bytes-=s.options.merge_bytes;
  const auto dispatch_started=clock_ns();
  const bool batch_ok=anchored_batch(s.source_atlas,s.jobs.data(),s.jobs.size(),batch_options,record.batch,err);
  record.dispatch_ns=clock_ns()-dispatch_started;
  s.observations.dispatch_ns=add(s.observations.dispatch_ns,record.dispatch_ns);
  s.capture(wave,before_allocations,before_copies);
  for(auto& job:s.jobs){job.candidate_options.prescribed=nullptr;job.candidate_options.prescribed_count=0;}
  record.aggregate_admission_bytes=add(record.batch.aggregate_reserved_bytes,s.options.merge_bytes);
  if(record.aggregate_admission_bytes>s.observations.aggregate_admission_bytes)
    s.observations.aggregate_admission_bytes=record.aggregate_admission_bytes;
  if(!batch_ok)return failed();
  if(s.options.batch.cancellation.stop_requested()) {
    fail(err,errc::unsupported,wave,"anchored session cancelled before serial publication"); return failed();
  }
  // Resolve the whole successful wave before the first irreversible add. A
  // collection candidate is deliberately independent of the optimizer's best
  // selection; successful exhaustion never substitutes normalization for it.
  for(size_t slot=0;slot<s.jobs.size();++slot) {
    const auto& job=s.jobs[slot]; auto& historical=s.job_records[record.job_begin+slot];
    if(s.options.publication_policy==anchored_publication_policy::collect_scored_variant) {
      if(job.candidate_status==scored_spr_status::scored) {
        historical.publication_kind=anchored_publication_kind::scored_candidate;
        historical.publication_score=job.candidate.reassignment.score;
      } else if(job.candidate_status==scored_spr_status::exhausted) ++s.observations.skipped_exhausted;
    } else if(job.improved) {
      historical.publication_kind=job.selected_candidate ? anchored_publication_kind::scored_candidate
                                                       : anchored_publication_kind::normalized;
      historical.publication_score=job.selected_score;
    }
    s.observations.publication_eligible+=historical.publication_kind!=anchored_publication_kind::none;
  }
  // IDs increase with slot. Once the irreversible serial phase starts, observe
  // cancellation only at the next wave/final boundary, never between adds.
  const auto commit_started=clock_ns(); bool commit_ok=true;
  for(size_t slot=0;slot<s.jobs.size();++slot) {
    const auto& job=s.jobs[slot]; auto& historical=s.job_records[record.job_begin+slot];
    if(historical.publication_kind==anchored_publication_kind::none)continue;
    const auto* publication=historical.publication_kind==anchored_publication_kind::scored_candidate
      ? job.output : job.normalized;
    if(!s.merger.add_anchored(*job.anchor,*publication,err)){commit_ok=false;break;}
    historical.committed=true; ++record.committed; ++s.observations.committed;
    if(historical.publication_score<job.original_score)++s.observations.published_better;
    else if(historical.publication_score==job.original_score)++s.observations.published_equal;
    else ++s.observations.published_worse;
  }
  record.commit_ns=clock_ns()-commit_started;
  s.observations.commit_ns=add(s.observations.commit_ns,record.commit_ns);
  if(!commit_ok)return failed();
  record.merge_graphs_after=s.merger.metrics.graphs_added;record.completed=true;++s.observations.completed_waves;
  record.owned_live_bytes=s.live();record.retained_virtual_bytes=s.virtual_live();record.total_ns=clock_ns()-started;
  if(record.retained_virtual_bytes>s.observations.virtual_peak_upper_bound_bytes)
    s.observations.virtual_peak_upper_bound_bytes=record.retained_virtual_bytes;
  return true;
}
const graph* anchored_session::source() const noexcept { return impl_?&impl_->original:nullptr; }
const anchored_source* anchored_session::atlas() const noexcept { return impl_&&impl_->ready?&impl_->source_atlas:nullptr; }
const anchor_handle* anchored_session::anchors(size_t& count) const noexcept {
  count=impl_&&impl_->ready?impl_->handles.size():0;return count?impl_->handles.data():nullptr;
}
const anchored_job* anchored_session::last_wave(size_t& count) const noexcept {
  count=impl_?impl_->last_count:0;return count?impl_->jobs.data():nullptr;
}
const anchored_session_wave_record* anchored_session::wave_journal(size_t& count) const noexcept {
  count=impl_?size_t(impl_->observations.attempted_waves):0;return count?impl_->waves.data():nullptr;
}
const anchored_session_job_record* anchored_session::job_journal(size_t& count) const noexcept {
  count=impl_?impl_->published_jobs:0;return count?impl_->job_records.data():nullptr;
}
const scored_spr_proposal* anchored_session::proposals(size_t& count) const noexcept {
  count=impl_?impl_->logs.size():0;return count?impl_->logs.data():nullptr;
}
anchored_session_metrics anchored_session::metrics() const noexcept {
  if(!impl_)return {};
  const auto& s=*impl_;auto result=s.observations;
  auto account=[&](const memory_budget& value) noexcept {
    result.owned_live_bytes=add(result.owned_live_bytes,value.current());
    result.owned_peak_upper_bound_bytes=add(result.owned_peak_upper_bound_bytes,value.peak());
    result.scratch_peak_upper_bound_bytes=add(result.scratch_peak_upper_bound_bytes,value.scratch_peak());
    result.allocation_count=add(result.allocation_count,value.allocation_count());
    result.tracked_copy_bytes=add(result.tracked_copy_bytes,value.tracked_copy_bytes());
  };
  account(s.controller);if(s.original.memory!=&s.controller)account(*s.original.memory);account(s.merge_memory);
  for(size_t i=0;i<s.owners.size();++i)account(s.owners[i].memory);
  result.retained_virtual_bytes=s.virtual_live();result.retained_index_bytes=s.retained_index();
  result.acquired_planned_bytes=add(result.acquired_planned_bytes,s.merger.metrics.planned_bytes);
  result.acquired_reserved_bytes=add(result.acquired_reserved_bytes,s.merger.metrics.reserved_bytes);
  result.acquired_metadata_bytes=add(result.acquired_metadata_bytes,s.merger.metrics.metadata_bytes);
  result.acquired_virtual_bytes=add(result.acquired_virtual_bytes,s.merger.metrics.virtual_bytes);
  result.acquired_index_bytes=add(result.acquired_index_bytes,s.merger.metrics.index_bytes);
  result.merge_budget=observe(s.merge_memory);return result;
}
anchored_budget_observation anchored_session::graph_budget(size_t slot,unsigned phase) const noexcept {
  return impl_&&slot<impl_->options.width&&phase<4&&slot*4+phase<impl_->owners.size()
    ?observe(impl_->owner(slot,phase).memory):anchored_budget_observation{};
}
const merge_metrics& anchored_session::merge_observations() const noexcept {
  static const merge_metrics empty{};return impl_?impl_->merger.metrics:empty;
}
const merge_dag* anchored_session::merge_owner() const noexcept {
  return impl_&&impl_->ready?&impl_->merger:nullptr;
}
bool anchored_session::terminal() const noexcept { return !impl_||impl_->failed||impl_->finished; }
bool anchored_session::snapshot_merged(graph& destination,const load_options& options,error& err) const noexcept {
  err={};
  if(!impl_||!impl_->ready||impl_->failed||impl_->finished||
     impl_->observations.completed_waves!=impl_->options.waves)
    return fail(err,errc::invalid_graph,0,"final snapshot requires a complete successful anchored session");
  auto& s=*impl_;
  if(s.options.batch.cancellation.stop_requested()) {
    s.failed=true;return fail(err,errc::unsupported,0,"anchored session cancelled before final snapshot");
  }
  const auto* memory=options.memory;
  bool aliases=!memory||memory==&s.controller||memory==s.original.memory||memory==&s.merge_memory||&destination==&s.original;
  for(size_t i=0;i<s.owners.size();++i)aliases=aliases||memory==&s.owners[i].memory||&destination==&s.owners[i].value;
  if(aliases||memory->current()||!fresh(destination))
    return fail(err,errc::invalid_graph,0,"anchored final output needs fresh graph and distinct fresh budget");
  uint64_t admission{};
  if(!checked_add(s.live(),memory->limit(),admission))
    return fail(err,errc::overflow,0,"anchored final output admission overflow");
  if(admission>s.options.batch.aggregate_owned_bytes)
    return fail(err,errc::resource_limit,0,"anchored final output quota exceeds aggregate cap");
  if(admission>s.observations.aggregate_admission_bytes)s.observations.aggregate_admission_bytes=admission;
  const auto snapshot_started=clock_ns();
  const bool snapped=s.merger.snapshot(destination,options,err);
  s.observations.final_snapshot_ns=clock_ns()-snapshot_started;
  if(!snapped){s.failed=true;return false;}
  const auto validation_started=clock_ns();const bool valid=validate_semantics(destination,options,err);
  s.observations.final_validation_ns=clock_ns()-validation_started;
  if(!valid){s.failed=true;return false;}
  s.finished=true;return true;
}
}  // namespace ogi_phylo
