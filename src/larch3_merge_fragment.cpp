#include <ogi_phylo/larch3.hpp>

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

bool workspace::merge_fragments_impl(const char* destination, object_handle base_handle,
                                     const object_handle* requested, size_t count,
                                     object_handle& result, resident_merge_report& report,
                                     fragment_context_batch_report* final_report,
                                     subdag_context_report* subdag_report, uint64_t source_edge,
                                     const resident_subdag_request* subdag_requests,
                                     subdag_context_final_report* subdags_report,
                                     error& err) noexcept {
  const auto started = clock_ns();
  char name[64]{};
  const bool name_valid = copy_name(destination, name);
  const bool requests_valid = (subdags_report ? subdag_requests != nullptr : requested != nullptr) && count && count <= 3;
  const bool dag_mode = subdag_report || subdags_report;
  object_handle handles[4]{base_handle};
  uint64_t source_edges[3]{source_edge};
  // Copy before resetting a report that may contain the caller's count1 source
  // handle. Never dereference or add to an invalid/unbounded request span.
  if (requests_valid) {
    for (size_t i = 0; i < count; ++i) {
      handles[i + 1] = subdags_report ? subdag_requests[i].donor : requested[i];
      if (subdags_report) source_edges[i] = subdag_requests[i].source_edge;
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
  if (!options_.workers || options_.workers > 64 || !options_.max_nodes || !options_.max_edges ||
      !options_.merge_bytes || !options_.output_bytes)
    return fail(err, errc::resource_limit, 0, "invalid resident fragment-merge worker/global/private-budget plan");
  workspace_snapshot snapshot{};
  if (!list_objects(snapshot, err)) return false;
  uint64_t reservation{};
  if (!checked_add(snapshot.reserved_bytes, options_.merge_bytes, reservation) ||
      !checked_add(reservation, options_.output_bytes, reservation))
    return fail(err, errc::overflow, 0, "resident fragment-merge aggregate reservation overflow");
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
          if (subdags_report) {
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
