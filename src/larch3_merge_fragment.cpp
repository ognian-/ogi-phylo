#include <ogi_phylo/larch3_workspace.hpp>

namespace ogi_phylo::larch3 {
namespace {
resident_merge_budget observe(const memory_budget& memory) noexcept {
  return {memory.limit(), memory.current(), memory.peak(), memory.scratch_peak(),
          memory.allocation_count(), memory.tracked_copy_bytes()};
}
struct elapsed_timer {
  uint64_t& elapsed;
  uint64_t started;
  ~elapsed_timer() { elapsed = clock_ns() - started; }
};
bool copy_name(const char* source, char (&destination)[64]) noexcept {
  if (!source) return false;
  for (size_t i = 0; i < sizeof(destination); ++i) {
    const auto c = static_cast<unsigned char>(source[i]);
    if (!c) return i != 0;
    const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    if (i == sizeof(destination) - 1 || (!letter && (!i || c < '0' || c > '9'))) return false;
    destination[i] = char(c);
  }
  return false;
}
// Concrete observations for the two prepared request-final modes. Scientific
// execution/storage stays in one helper; public rows keep their actual roles.
struct prepared_final_observation {
  resident_fragment_prepared_final_report* fragments;
  resident_subdag_prepared_final_report* subdags;
  resident_merge_report& common;
  uint64_t& unique;
  uint64_t* mapping;
  merge_preparation_batch_metrics& batch;
  resident_merge_budget& controller;
  uint64_t& source_current;
  uint64_t& controller_current;
  prepared_final_observation(resident_fragment_prepared_final_report* f,
                             resident_subdag_prepared_final_report* d) noexcept
    : fragments{f},subdags{d},common{f ? f->common : d->common},
      unique{f ? f->unique_sources : d->unique_preparations},
      mapping{f ? f->input_to_preparation : d->input_to_preparation},
      batch{f ? f->batch : d->batch},controller{f ? f->controller : d->controller},
      source_current{f ? f->source_current_bytes : d->source_current_bytes},
      controller_current{f ? f->controller_current_bytes : d->controller_current_bytes} {}
  void identify(size_t i, object_handle source, uint64_t edge, uint64_t input) noexcept {
    if (fragments) { fragments->preparations[i].source = source; fragments->preparations[i].input_index = input; }
    else { subdags->preparations[i].request = {source,edge}; subdags->preparations[i].input_index = input; }
  }
  void capture(size_t i, const merge_preparation_job& job) noexcept {
    if (fragments) { fragments->preparations[i].status = job.status; fragments->preparations[i].preparation = job.report; }
    else { subdags->preparations[i].status = job.status; subdags->preparations[i].preparation = job.report; }
  }
  resident_merge_budget& memory(size_t i) noexcept {
    return fragments ? fragments->preparations[i].memory : subdags->preparations[i].memory;
  }
};
} // namespace

bool workspace::merge_fragment(const char* destination, object_handle base_handle,
                               object_handle fragment_handle, object_handle& result,
                               resident_merge_report& report, error& err) noexcept {
  return merge_fragments(destination, base_handle, &fragment_handle, 1, result, report, err);
}

bool workspace::merge_fragments(const char* destination, object_handle base_handle,
                                const object_handle* requested, size_t count,
                                object_handle& result, resident_merge_report& report,
                                error& err) noexcept {
  return merge_fragments_impl(destination, base_handle, requested, count, result, report,
                              nullptr, nullptr, 0, nullptr, nullptr, err);
}

bool workspace::merge_fragments_final(const char* destination, object_handle base_handle,
                                      const object_handle* requested, size_t count,
                                      object_handle& result, resident_fragment_final_report& report,
                                      error& err) noexcept {
  return merge_fragments_impl(destination, base_handle, requested, count, result,
                              report.common, &report.fragments, nullptr, 0, nullptr, nullptr, err);
}

bool workspace::merge_fragments_final_prepared(const char* destination, object_handle base_handle,
    const object_handle* requested, size_t count, object_handle& result,
    resident_fragment_prepared_final_report& report, error& err) noexcept {
  const auto result_address = reinterpret_cast<uintptr_t>(&result);
  const auto report_address = reinterpret_cast<uintptr_t>(&report);
  if (result_address <= report_address ? report_address - result_address < sizeof(result)
                                       : result_address - report_address < sizeof(report))
    return fail(err, errc::invalid_graph, 0, "prepared fragment result overlaps its report");
  char name[64]{}; const bool name_valid = copy_name(destination, name);
  object_handle staged[3]{}; const object_handle* inputs = requested;
  if (requested && count && count <= 3) {
    for (size_t i = 0; i < count; ++i) staged[i] = requested[i];
    inputs = staged;
  }
  report = {};
  return merge_fragments_impl(name_valid ? name : nullptr, base_handle, inputs, count,
    result, report.common, &report.fragments.common, nullptr, 0, nullptr, nullptr, err, &report);
}

bool workspace::run_prepared_final_inputs(merge_dag& merger, const graph* const* sources,
    const uint64_t* source_edges, const size_t* first, const size_t* mapping, size_t count, size_t unique,
    resident_fragment_prepared_final_report* fragments, resident_subdag_prepared_final_report* subdags,
    error& err) noexcept {
  prepared_final_observation report{fragments,subdags};
  memory_budget controller{options_.controller_bytes};
  memory_budget memory[3]{memory_budget{options_.merge_preparation_bytes},
    memory_budget{options_.merge_preparation_bytes}, memory_budget{options_.merge_preparation_bytes}};
  const size_t donor_count = subdags ? subdags->unique_donors : 0;
  memory_budget donor_memory[3]{memory_budget{options_.merge_donor_bytes},
    memory_budget{options_.merge_donor_bytes}, memory_budget{options_.merge_donor_bytes}};
  bool succeeded{};
  {
    // U owns structural data but borrows D's projected store. Destruction is
    // therefore U-before-D, and both owners retire before the caller snapshots.
    merge_preparation donors[3]{}; merge_preparation_job donor_jobs[3]{};
    merge_preparation inputs[3]{}; merge_preparation_job jobs[3]{}; sampling_executor executor{};
    succeeded = [&]() noexcept {
      for (size_t i = 0; i < unique; ++i) {
        auto& job = jobs[i]; job.id = first[i]; job.source = sources[first[i]]; job.output = &inputs[i];
        job.kind = subdags ? merge_preparation_kind::selected_dag : merge_preparation_kind::anchored_tree;
        job.scope = merge_preparation_scope::structural;
        if (subdags) job.source_edge = source_edges[first[i]-1];
        if (donor_count) job.borrowed_donor = &donors[subdags->preparation_to_donor[i]];
        job.options = {.memory=&memory[i], .storage=options_.storage, .workers=1,
          .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      }
      const sampling_batch_options batch_options{.memory=&controller, .workers=options_.workers,
        .aggregate_owned_bytes=options_.aggregate_bytes, .cancellation=options_.cancellation};
      if (!executor.initialize(unique, batch_options, err)) return false;
      for (size_t i = 0; i < unique; ++i) {
        bool first_budget = true;
        for (size_t k = 0; k < i; ++k)
          if (sources[first[k]]->memory == sources[first[i]]->memory) first_budget = false;
        if (first_budget && !checked_add(report.source_current,
              sources[first[i]]->memory->current(), report.source_current))
          return fail(err, errc::overflow, i, "prepared fragment source CURRENT overflow");
      }
      report.controller_current = controller.current();
      if (donor_count) {
        for (size_t i = 0; i < donor_count; ++i) {
          auto& job = donor_jobs[i]; const auto input = subdags->donors[i].input_index;
          job.id = input; job.source = sources[input]; job.output = &donors[i];
          job.kind = merge_preparation_kind::subdag_donor;
          job.scope = merge_preparation_scope::genomes_only;
          job.options = {.memory=&donor_memory[i], .storage=options_.storage, .workers=1,
            .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
        }
        if (!executor.run_merge_preparation(donor_jobs,donor_count,subdags->donor_batch,err)) {
          if (subdags->donor_batch.cancelled) report.common.cancelled = true;
          return false;
        }
        for (size_t i = 0; i < donor_count; ++i)
          if (!checked_add(subdags->donor_current_bytes,donor_memory[i].current(),subdags->donor_current_bytes))
            return fail(err,errc::overflow,i,"prepared subdag DONOR CURRENT overflow");
        report.controller_current = controller.current();
      }
      if (!executor.run_merge_preparation(jobs, unique, report.batch, err)) {
        if (report.batch.cancelled) report.common.cancelled = true;
        return false;
      }
      if (options_.cancellation.stop_requested()) {
        report.common.cancelled = true;
        return fail(err, errc::unsupported, 1, "resident fragment merge cancelled at a synchronous boundary; no result published");
      }
      if (subdags && subdags->novelty.operation.enabled) {
        auto& novelty = subdags->novelty;
        memory_budget query{novelty.operation.query_bytes};
        const bool diagnosed = [&]() noexcept {
          elapsed_timer elapsed{novelty.total_ns,clock_ns()};
          novelty.attempted = true;
          merge_partition_view view{};
          novelty.captured = merger.capture_partition_view(view,err);
          if (!novelty.captured) return false;
          novelty.partition_prefix = view.partition_prefix;
          const auto cancelled = [&]() noexcept {
            if (!options_.cancellation.stop_requested()) return false;
            novelty.cancelled = report.common.cancelled = true;
            fail(err,errc::unsupported,0,"prepared subdag diagnostics cancelled; no result published");
            return true;
          };
          // The same BASE prefix classifies every U artifact. None of the N
          // logical context stages may start until every query has succeeded.
          for (size_t i = 0; i < unique; ++i) {
            if (cancelled()) return false;
            ++novelty.attempted_queries;
            if (!merger.count_novel_prepared_partitions(view,inputs[i],query,novelty.queries[i],err)) return false;
            ++novelty.completed_queries;
            if (!checked_add(novelty.unique_novel_labels,novelty.queries[i].novel_labels,novelty.unique_novel_labels))
              return fail(err,errc::overflow,i,"prepared subdag unique novelty total overflows");
          }
          for (size_t i = 0; i < count; ++i)
            if (!checked_add(novelty.logical_novel_labels,novelty.queries[mapping[i]].novel_labels,novelty.logical_novel_labels))
              return fail(err,errc::overflow,i,"prepared subdag logical novelty total overflows");
          if (cancelled()) return false;
          novelty.complete = true; return true;
        }();
        novelty.query = observe(query); // Every native query retired its scratch.
        if (!diagnosed) { novelty.problem = err.code; novelty.problem_offset = err.offset; return false; }
      }
      const merge_preparation* logical[3]{};
      for (size_t i = 0; i < count; ++i) logical[i] = &inputs[mapping[i]];
      return subdags ? merger.add_subdags_prepared_final_contexts(logical,count,subdags->subdags,err)
                     : merger.add_fragments_prepared_final_contexts(logical,count,fragments->fragments,err);
    }();
    for (size_t i = 0; i < unique; ++i) {
      report.capture(i,jobs[i]);
    }
    for (size_t i = 0; i < donor_count; ++i) {
      subdags->donors[i].status = donor_jobs[i].status;
      subdags->donors[i].preparation = donor_jobs[i].report;
    }
  } // All jobs, executor and artifact borrowers retire before output snapshot.
  for (size_t i = 0; i < unique; ++i) report.memory(i) = observe(memory[i]);
  for (size_t i = 0; i < donor_count; ++i) subdags->donors[i].memory = observe(donor_memory[i]);
  report.controller = observe(controller); return succeeded;
}

bool workspace::merge_subdag(const char* destination, object_handle base_handle,
                              object_handle donor, uint64_t source_edge,
                              object_handle& result, resident_subdag_merge_report& report,
                              error& err) noexcept {
  return merge_fragments_impl(destination, base_handle, &donor, 1, result,
                              report.common, &report.subdag.fragment, &report.subdag, source_edge,
                              nullptr, nullptr, err);
}

bool workspace::merge_subdags_final(const char* destination, object_handle base_handle,
                                     const resident_subdag_request* requested, size_t count,
                                     object_handle& result, resident_subdag_final_report& report,
                                     error& err) noexcept {
  return merge_fragments_impl(destination, base_handle, nullptr, count, result,
                              report.common, &report.subdags.fragment, nullptr, 0,
                              requested, &report.subdags, err);
}
bool workspace::merge_subdags_final_prepared(const char* destination, object_handle base_handle,
    const resident_subdag_request* requested, size_t count, object_handle& result,
    resident_subdag_prepared_final_report& report, error& err) noexcept {
  return merge_subdags_final_prepared(destination,base_handle,requested,count,subdag_novelty_options{},result,report,err);
}
bool workspace::merge_subdags_final_prepared(const char* destination, object_handle base_handle,
    const resident_subdag_request* requested, size_t count, const subdag_novelty_options& novelty,
    object_handle& result, resident_subdag_prepared_final_report& report, error& err) noexcept {
  const auto copied = novelty;
  const auto result_address = reinterpret_cast<uintptr_t>(&result);
  const auto report_address = reinterpret_cast<uintptr_t>(&report);
  if (result_address <= report_address ? report_address-result_address < sizeof(result)
                                       : result_address-report_address < sizeof(report))
    return fail(err,errc::invalid_graph,0,"prepared subdag result overlaps its report");
  char name[64]{}; const bool name_valid = copy_name(destination,name);
  resident_subdag_request staged[3]{}; const auto* inputs = requested;
  if (requested && count && count <= 3) {
    for (size_t i = 0; i < count; ++i) staged[i] = requested[i];
    inputs = staged;
  }
  report = {}; report.novelty.operation = copied; report.caller_report_bytes = sizeof(report);
  return merge_fragments_impl(name_valid ? name : nullptr,base_handle,nullptr,count,result,
    report.common,&report.subdags.common,nullptr,0,inputs,nullptr,err,nullptr,&report);
}

bool workspace::merge_fragments_impl(const char* destination, object_handle base_handle,
                                     const object_handle* requested, size_t count,
                                     object_handle& result, resident_merge_report& report,
                                     fragment_context_batch_report* final_report,
                                     subdag_context_report* subdag_report, uint64_t source_edge,
                                     const resident_subdag_request* subdag_requests,
                                     subdag_context_final_report* subdags_report,
                                     error& err, resident_fragment_prepared_final_report* prepared,
                                     resident_subdag_prepared_final_report* prepared_subdags) noexcept {
  const auto started = clock_ns();
  char name[64]{};
  const bool name_valid = copy_name(destination, name);
  const bool selected_requests = subdags_report || prepared_subdags;
  const bool preparing = prepared || prepared_subdags;
  const bool requests_valid = (selected_requests ? subdag_requests != nullptr : requested != nullptr) && count && count <= 3;
  const bool dag_mode = subdag_report || selected_requests;
  object_handle handles[4]{base_handle};
  uint64_t source_edges[3]{source_edge};
  // Copy before resetting a report that may contain the caller's count1 source
  // handle. Never dereference or add to an invalid/unbounded request span.
  if (requests_valid) {
    for (size_t i = 0; i < count; ++i) {
      handles[i + 1] = selected_requests ? subdag_requests[i].donor : requested[i];
      if (selected_requests) source_edges[i] = subdag_requests[i].source_edge;
    }
  }
  report = {};
  if (subdags_report) *subdags_report = {};
  else if (subdag_report) *subdag_report = {};
  else if (final_report) *final_report = {};
  elapsed_timer elapsed{report.total_ns, started};
  const size_t input_count = requests_valid ? count + 1 : 0;
  report.count = input_count; report.workers_requested = options_.workers;
  report.inputs[0].source = base_handle;
  for (size_t i = 1; i < input_count; ++i) report.inputs[i].source = handles[i];
  if (!requests_valid)
    return fail(err, errc::resource_limit, 0, "resident fragment merge needs 1..3 ordered fragment handles");
  if (!name_valid)
    return fail(err, errc::malformed, 0, "invalid fragment-merge destination (identifier, at most 63 bytes)");
  uint32_t slot{};
  if (!graph_slot(name, slot, err)) return false;
  auto input_failed = [&](size_t i) noexcept {
    report.inputs[i].problem = err.code; report.inputs[i].problem_offset = err.offset;
    return false;
  };
  const graph* sources[4]{};
  for (size_t i = 0; i < input_count; ++i) {
    sources[i] = graph_view(handles[i], err);
    if (!sources[i]) return input_failed(i);
    const auto kind = objects_[handles[i].slot].kind;
    if ((i == 0 && kind == object_kind::anchored_fragment) ||
        (i != 0 && (dag_mode ? kind == object_kind::anchored_fragment : kind != object_kind::anchored_fragment))) {
      fail(err, errc::invalid_graph, i, dag_mode ?
        "subdag merge requires ordinary complete BASE and DONOR" :
        "fragment merge requires ordinary complete BASE and explicitly tagged anchored FRAGMENT");
      return input_failed(i);
    }
    const auto& source = *sources[i];
    if (!source.finalized || !source.memory || source.root >= source.nodes.size()) {
      fail(err, errc::invalid_graph, i, "fragment merge requires finalized input graphs");
      return input_failed(i);
    }
    if (source.nodes.size() > options_.max_nodes || source.edges.size() > options_.max_edges) {
      fail(err, errc::resource_limit, i, "fragment-merge input exceeds workspace global graph bounds");
      return input_failed(i);
    }
    if ((i == 0 || dag_mode) && (source.nodes[source.root].genome.id || source.nodes[source.root].genome.count)) {
      fail(err, errc::unsupported, source.root, "fragment merge requires an ordinary reference-UA BASE");
      return input_failed(i);
    }
  }
  if (dag_mode) {
    for (size_t i = 1; i < input_count; ++i) {
      const auto& donor = *sources[i]; const auto edge_id = source_edges[i - 1];
      if (edge_id >= donor.edges.size()) {
        fail(err, errc::invalid_graph, edge_id, "subdag source edge is outside the donor");
        return input_failed(i);
      }
      const auto& edge = donor.edges[edge_id];
      if (edge.parent >= donor.nodes.size() || edge.child >= donor.nodes.size() ||
          edge.parent == donor.root || edge.child == donor.root) {
        fail(err, errc::unsupported, edge_id, "subdag source edge requires a real non-UA parent and child");
        return input_failed(i);
      }
    }
  }
  size_t unique{}, first[3]{}, mapping[3]{};
  if (preparing) {
    prepared_final_observation work{prepared,prepared_subdags};
    for (size_t i = 0; i < count; ++i) {
      size_t index = unique;
      for (size_t k = 0; k < unique; ++k) {
        const auto& prior = handles[first[k]]; const auto& input = handles[i + 1];
        if (prior.owner == input.owner && prior.slot == input.slot && prior.generation == input.generation &&
            (!prepared_subdags || source_edges[first[k]-1] == source_edges[i])) { index = k; break; }
      }
      if (index == unique) {
        first[unique] = i+1; work.identify(unique,handles[i+1],source_edges[i],i+1); ++unique;
      }
      mapping[i] = index; work.mapping[i] = index;
    }
    work.unique = unique;
    if (prepared_subdags && options_.merge_donor_bytes) {
      auto& donor_report = *prepared_subdags;
      for (size_t i = 0; i < unique; ++i) {
        const auto source = handles[first[i]];
        size_t donor = donor_report.unique_donors;
        for (size_t k = 0; k < donor_report.unique_donors; ++k) {
          const auto prior = donor_report.donors[k].source;
          if (prior.owner == source.owner && prior.slot == source.slot && prior.generation == source.generation) {
            donor = k; break;
          }
        }
        if (donor == donor_report.unique_donors) {
          donor_report.donors[donor].source = source;
          donor_report.donors[donor].input_index = first[i];
          ++donor_report.unique_donors;
        }
        donor_report.preparation_to_donor[i] = donor;
      }
    }
    if (!options_.controller_bytes || !options_.merge_preparation_bytes)
      return fail(err, errc::resource_limit, 0, "prepared fragment merge requires positive controller/preparation limits");
    if (prepared_subdags && prepared_subdags->novelty.operation.enabled && !prepared_subdags->novelty.operation.query_bytes)
      return fail(err,errc::resource_limit,0,"prepared subdag diagnostics require a positive QUERY limit");
  }
  if (!options_.workers || options_.workers > 64 || !options_.max_nodes || !options_.max_edges ||
      !options_.merge_bytes || !options_.output_bytes)
    return fail(err, errc::resource_limit, 0, "invalid resident fragment-merge worker/global/private-budget plan");
  workspace_snapshot snapshot{};
  if (!list_objects(snapshot, err)) return false;
  uint64_t reservation{};
  if (!checked_add(snapshot.reserved_bytes, options_.merge_bytes, reservation) ||
      !checked_add(reservation, options_.output_bytes, reservation))
    return fail(err, errc::overflow, 0, "resident fragment-merge aggregate reservation overflow");
  if (preparing) {
    prepared_final_observation work{prepared,prepared_subdags};
    uint64_t private_limits{};
    if (!checked_mul(unique, options_.merge_preparation_bytes, private_limits) ||
        !checked_add(reservation, options_.controller_bytes, reservation) ||
        !checked_add(reservation, private_limits, reservation))
      return fail(err, errc::overflow, 0, "prepared fragment aggregate reservation overflow");
    work.controller.limit_bytes = options_.controller_bytes;
    for (size_t i = 0; i < unique; ++i) work.memory(i).limit_bytes = options_.merge_preparation_bytes;
    if (prepared_subdags && prepared_subdags->unique_donors) {
      uint64_t donor_limits{};
      if (!checked_mul(prepared_subdags->unique_donors,options_.merge_donor_bytes,donor_limits) ||
          !checked_add(reservation,donor_limits,reservation))
        return fail(err,errc::overflow,0,"prepared subdag DONOR aggregate reservation overflow");
      for (size_t i = 0; i < prepared_subdags->unique_donors; ++i)
        prepared_subdags->donors[i].memory.limit_bytes = options_.merge_donor_bytes;
    }
    if (prepared_subdags && prepared_subdags->novelty.operation.enabled) {
      const auto query_bytes = prepared_subdags->novelty.operation.query_bytes;
      prepared_subdags->novelty.query.limit_bytes = query_bytes;
      if (!checked_add(reservation,query_bytes,reservation))
        return fail(err,errc::overflow,0,"prepared subdag QUERY aggregate reservation overflows");
    }
  }
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "resident fragment-merge merger/output limits exceed aggregate capacity");
  report.merger.limit_bytes = options_.merge_bytes;
  report.output.limit_bytes = options_.output_bytes;
  auto cancelled = [&](uint64_t offset) noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, offset, "resident fragment merge cancelled at a synchronous boundary; no result published");
    return true;
  };
  if (cancelled(0)) return false;

  memory_budget merge_memory{options_.merge_bytes};
  memory_budget* output_memory{};
  graph* value{};
  bool succeeded{};
  {
    merge_dag merger{};
    succeeded = [&]() noexcept {
      const load_options merge_options{.memory=&merge_memory, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      report.workers_used = 1;
      auto phase = clock_ns();
      const bool initialized = merger.initialize(merge_options, err);
      report.initialize_ns = clock_ns() - phase;
      if (!initialized || cancelled(0)) return false;
      for (size_t i = 0; i < input_count; ++i) {
        if (cancelled(i)) return false;
        if (final_report && i == 1) {
          bool complete{};
          if (preparing)
            complete = run_prepared_final_inputs(merger,sources,source_edges,first,mapping,count,unique,
                                                  prepared,prepared_subdags,err);
          else if (subdags_report) {
            subdag_context_request native[3]{};
            for (size_t j = 0; j < count; ++j) native[j] = {sources[j + 1], source_edges[j]};
            complete = merger.add_subdags_final_contexts(native, count, *subdags_report, err);
          } else if (subdag_report)
            complete = merger.add_subdag_contexts(*sources[1], source_edge, *subdag_report, err);
          else complete = merger.add_fragments_final_contexts(sources + 1, count, *final_report, err);
          for (size_t j = 0; j < count; ++j) {
            const auto& native = final_report->inputs[j];
            auto& input = report.inputs[j + 1];
            input.attempted = native.stage_attempted; input.added = native.attached;
            input.problem = native.problem; input.problem_offset = native.problem_offset;
            // Active helper work only: the interval between staging this input
            // and reconciling its root belongs to the outer batch, not this row.
            input.add_ns = native.stage_ns + native.attach_ns;
          }
          report.added += final_report->attached;
          if (!complete) return false;
          break;
        }
        auto& input = report.inputs[i]; input.attempted = true;
        phase = clock_ns();
        input.added = i == 0 ? merger.add(*sources[i], err) : merger.add_fragment_contexts(*sources[i], err);
        input.add_ns = clock_ns() - phase;
        if (!input.added) return input_failed(i);
        ++report.added;
      }
      if (cancelled(input_count)) return false;
      auto* allocation = memory_->allocate(sizeof(memory_budget), err);
      if (!allocation) return false;
      output_memory = ::new (allocation) memory_budget{options_.output_bytes};
      allocation = memory_->allocate(sizeof(graph), err);
      if (!allocation) return false;
      value = ::new (allocation) graph{};
      const load_options output_options{.memory=output_memory, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      if (cancelled(input_count)) return false;
      report.snapshot_attempted = true;
      if (!merger.snapshot(*value, output_options, err)) return false;
      report.snapshot_complete = true;
      report.output_nodes = value->nodes.size(); report.output_edges = value->edges.size();
      report.output_mutations = value->mutations.size(); report.output_alleles = value->alleles.size();
      if (cancelled(input_count)) return false;
      phase = clock_ns();
      report.validated = validate_semantics(*value, output_options, err, &report.validation);
      report.validation_ns = clock_ns() - phase;
      if (!report.validated || cancelled(input_count)) return false;

      auto& object = objects_[slot];
      memcpy(object.name, name, strlen(name) + 1);
      object.value = value; object.private_budget = output_memory;
      object.kind = object_kind::merged_result; object.load_number = 0;
      report.published = 1; result = {slot, object.generation, this};
      return true;
    }();
    // Failed native prefixes are destroy-only; retain observations, not owner
    // pointers or partial graph state. Destruction precedes budget observation.
    report.merge = merger.metrics;
  }
  if (!succeeded && value) { value->~graph(); memory_->deallocate(value); }
  if (output_memory) {
    report.output = observe(*output_memory);
    if (!succeeded) { output_memory->~memory_budget(); memory_->deallocate(output_memory); }
  }
  report.merger = observe(merge_memory);
  return succeeded;
}
} // namespace ogi_phylo::larch3
