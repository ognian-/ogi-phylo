#include <ogi_phylo/larch3_workspace.hpp>
#include "larch3_workspace_detail.hpp"

namespace ogi_phylo::larch3 {
namespace {
resident_extraction_budget observe(const memory_budget& memory) noexcept {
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

bool workspace::extract_clade(const char* destination, object_handle source_handle, uint64_t node_id,
                              object_handle& result, resident_extraction_report& report, error& err) noexcept {
  const auto started = clock_ns();
  // Destination may borrow previous report bytes; source/node are already value
  // arguments, including when the caller uses the same source/output handle.
  char name[64]{};
  const bool name_valid = copy_name(destination, name);
  report = {};
  elapsed_timer elapsed{report.total_ns, started};
  report.source = source_handle; report.source_node = node_id;
  if (!name_valid)
    return fail(err, errc::malformed, 0, "invalid extraction destination (identifier, at most 63 bytes)");
  uint32_t slot{};
  if (!graph_slot(name, slot, err)) return false;
  const auto* source = graph_view(source_handle, err);
  if (!source) return false;
  const auto kind = objects_[source_handle.slot].kind;
  if (kind != object_kind::sampled_tree && kind != object_kind::fitch_tree)
    return fail(err, errc::invalid_graph, 0, "extract requires an eligible sampled/Fitch tree, not a DAG or fragment");
  if (!source->finalized || !source->memory || source->root >= source->nodes.size())
    return fail(err, errc::invalid_graph, 0, "extraction requires a finalized source with a valid root");
  if (source->nodes.size() > options_.max_nodes || source->edges.size() > options_.max_edges)
    return fail(err, errc::resource_limit, 0, "extraction source exceeds workspace graph bounds");
  if (node_id >= source->nodes.size() || node_id == source->root)
    return fail(err, errc::invalid_graph, node_id, "extraction node must be a non-UA sampled-runtime node ID");
  const auto root_genome = source->nodes[source->root].genome;
  if (root_genome.id || root_genome.count)
    return fail(err, errc::unsupported, source->root, "extraction atlas requires an ordinary reference-UA source");
  if (!options_.workers || options_.workers > 64 || !options_.controller_bytes || !options_.output_bytes ||
      !options_.max_search_nodes || !options_.max_search_leaves)
    return fail(err, errc::resource_limit, 0, "invalid resident extraction worker/controller/output/local plan");
  workspace_snapshot snapshot{};
  if (!list_objects(snapshot, err)) return false;
  uint64_t reservation{};
  if (!checked_add(snapshot.reserved_bytes, options_.controller_bytes, reservation) ||
      !checked_add(reservation, options_.output_bytes, reservation))
    return fail(err, errc::overflow, 0, "resident extraction aggregate reservation overflow");
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "resident extraction controller/output limits exceed aggregate capacity");
  report.controller.limit_bytes = options_.controller_bytes;
  report.output.limit_bytes = options_.output_bytes;
  auto cancelled = [&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, node_id, "resident extraction cancelled at a synchronous boundary; no fragment published");
    return true;
  };
  if (cancelled()) return false;

  memory_budget controller{options_.controller_bytes};
  memory_budget* output_memory{};
  graph* output{};
  bool succeeded{};
  {
    // Even a matching retained run does not lend its atlas or controller here.
    // This fresh source-wide index dies before the controller is observed.
    anchored_source atlas{};
    succeeded = [&]() noexcept {
      const load_options atlas_options{.memory=&controller, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      auto phase = clock_ns();
      report.atlas_prepared = atlas.initialize(*source, source_handle.generation, atlas_options, err);
      report.atlas_prepare_ns = clock_ns() - phase;
      report.atlas = atlas.metrics();
      if (!report.atlas_prepared || cancelled()) return false;

      anchor_handle anchor{};
      phase = clock_ns();
      report.anchor_prepared = atlas.prepare_anchor(node_id, anchor, err);
      report.anchor_prepare_ns = clock_ns() - phase;
      if (!report.anchor_prepared) return false;
      report.source_parent = anchor.source_parent(); report.source_edge = anchor.source_edge();
      report.preorder_begin = anchor.preorder_begin(); report.preorder_end = anchor.preorder_end();
      report.subtree_nodes = atlas.subtree_nodes(node_id); report.subtree_leaves = atlas.subtree_leaves(node_id);
      report.boundary_entries = atlas.boundary(anchor).genome.count;
      uint64_t fragment_nodes{};
      if (!checked_add(report.subtree_nodes, 1, fragment_nodes))
        return fail(err, errc::overflow, node_id, "extraction fragment node count overflows");
      if (fragment_nodes > options_.max_search_nodes || report.subtree_leaves > options_.max_search_leaves)
        return fail(err, errc::resource_limit, node_id, "extraction fragment exceeds local node/leaf bounds");
      if (cancelled()) return false;

      // Only the tiny owner descriptors use main. Every graph/payload/validator
      // allocation belongs to the independent private output LIMIT.
      auto* allocation = memory_->allocate(sizeof(memory_budget), err);
      if (!allocation) return false;
      output_memory = ::new (allocation) memory_budget{options_.output_bytes};
      allocation = memory_->allocate(sizeof(graph), err);
      if (!allocation) return false;
      output = ::new (allocation) graph{};
      const load_options output_options{.memory=output_memory, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      phase = clock_ns();
      report.extracted = atlas.extract(anchor, *output, output_options, report.extraction, err);
      report.extract_ns = clock_ns() - phase;
      if (!report.extracted) return false;
      report.output_nodes = output->nodes.size(); report.output_edges = output->edges.size();
      report.output_mutations = output->mutations.size(); report.output_alleles = output->alleles.size();
      if (cancelled()) return false;
      phase = clock_ns();
      report.verified = atlas.verify(anchor, *output, output_options, err);
      report.verification_ns = clock_ns() - phase;
      if (!report.verified || cancelled()) return false;

      // One bounded noninterruptible publication. No borrowed anchor, atlas or
      // source lifetime is retained by this complete graph or its report.
      auto& object = objects_[slot];
      memcpy(object.name, name, strlen(name) + 1);
      object.value = output; object.private_budget = output_memory;
      object.kind = object_kind::anchored_fragment; object.load_number = 0;
      report.output = observe(*output_memory);
      output = nullptr; output_memory = nullptr;
      report.published = true;
      result = {slot, object.generation, this};
      return true;
    }();
  }
  if (output) { output->~graph(); memory_->deallocate(output); }
  if (output_memory) {
    report.output = observe(*output_memory);
    output_memory->~memory_budget(); memory_->deallocate(output_memory);
  }
  report.controller = observe(controller);
  return succeeded;
}

bool workspace::extract_clades(const char* prefix, object_handle source_handle,
                               const uint64_t* requested, size_t count,
                               object_handle (&outputs)[4], resident_extraction_batch_report& report,
                               error& err) noexcept {
  return extract_clades_impl(prefix,source_handle,requested,count,outputs,report,err);
}
bool workspace::extract_clades_parallel(const char* prefix, object_handle source_handle,
    const uint64_t* requested, size_t count, object_handle (&outputs)[4],
    resident_parallel_extraction_report& report, error& err) noexcept {
  const auto output_address = reinterpret_cast<uintptr_t>(&outputs);
  const auto report_address = reinterpret_cast<uintptr_t>(&report);
  if (output_address <= report_address ? report_address-output_address < sizeof(outputs)
                                       : output_address-report_address < sizeof(report))
    return fail(err,errc::invalid_graph,0,"parallel extraction outputs overlap their report");
  char copied_prefix[64]{}; const bool valid_prefix = copy_name(prefix,copied_prefix);
  uint64_t nodes[4]{}; const auto* inputs = requested;
  if (requested && count && count <= 4) {
    for (size_t i = 0; i < count; ++i) nodes[i] = requested[i];
    inputs = nodes;
  }
  report = {};
  return extract_clades_impl(valid_prefix ? copied_prefix : nullptr,source_handle,inputs,count,
                              outputs,report.common,err,&report);
}
bool workspace::extract_clades_impl(const char* prefix, object_handle source_handle,
    const uint64_t* requested, size_t count, object_handle (&outputs)[4],
    resident_extraction_batch_report& report, error& err, resident_parallel_extraction_report* parallel) noexcept {
  const auto started = clock_ns();
  // Both borrowed inputs may refer into the previous report. An invalid count
  // never grants permission to read the node span, even if it is nonnull.
  char copied_prefix[64]{};
  const bool prefix_valid = copy_name(prefix, copied_prefix);
  const auto prefix_size = prefix_valid ? strlen(copied_prefix) : size_t{};
  uint64_t nodes[4]{};
  const bool valid_span = requested && count && count <= 4;
  if (valid_span) for (size_t i = 0; i < count; ++i) nodes[i] = requested[i];
  report = {};
  elapsed_timer elapsed{report.total_ns, started};
  report.source = source_handle; report.count = count;
  if (valid_span) for (size_t i = 0; i < count; ++i) report.jobs[i].source_node = nodes[i];
  if (!valid_span)
    return fail(err, errc::resource_limit, 0, "resident multi-extraction needs 1..4 node IDs");
  if (!prefix_valid || prefix_size > 61)
    return fail(err, errc::malformed, 0, "invalid extraction prefix (identifier, at most 61 bytes)");

  auto remember = [&](size_t i) noexcept {
    report.jobs[i].problem = err.code; report.jobs[i].problem_offset = err.offset;
    return false;
  };
  char names[4][64]{};
  uint32_t slots[4]{};
  bool reserved_slots[16]{};
  for (size_t i = 0; i < count; ++i) {
    memcpy(names[i], copied_prefix, prefix_size);
    names[i][prefix_size] = '_'; names[i][prefix_size + 1] = char('0' + i);
    names[i][prefix_size + 2] = 0;
    uint32_t available{};
    if (!graph_slot(names[i], available, err)) { err.offset = i; return remember(i); }
    slots[i] = 16;
    for (uint32_t j = 0; j < 16; ++j)
      if (!objects_[j].occupied() && !reserved_slots[j] && detail::graph_generation_reusable(objects_[j].generation)) {
        slots[i] = j; reserved_slots[j] = true; break;
      }
    if (slots[i] == 16) {
      fail(err, errc::resource_limit, i, "insufficient free workspace graph slots for multi-extraction");
      return remember(i);
    }
  }
  const auto* source = graph_view(source_handle, err);
  if (!source) return false;
  const auto kind = objects_[source_handle.slot].kind;
  if (kind != object_kind::sampled_tree && kind != object_kind::fitch_tree)
    return fail(err, errc::invalid_graph, 0, "multi-extraction requires an eligible sampled/Fitch tree, not a DAG or fragment");
  if (!source->finalized || !source->memory || source->root >= source->nodes.size())
    return fail(err, errc::invalid_graph, 0, "multi-extraction requires a finalized source with a valid root");
  if (source->nodes.size() > options_.max_nodes || source->edges.size() > options_.max_edges)
    return fail(err, errc::resource_limit, 0, "multi-extraction source exceeds workspace graph bounds");
  for (size_t i = 0; i < count; ++i)
    if (nodes[i] >= source->nodes.size() || nodes[i] == source->root) {
      fail(err, errc::invalid_graph, nodes[i], "extraction node must be a non-UA sampled-runtime node ID");
      return remember(i);
    }
  const auto root_genome = source->nodes[source->root].genome;
  if (root_genome.id || root_genome.count)
    return fail(err, errc::unsupported, source->root, "extraction atlas requires an ordinary reference-UA source");
  if (!options_.workers || options_.workers > 64 || !options_.controller_bytes || !options_.output_bytes ||
      !options_.max_search_nodes || !options_.max_search_leaves)
    return fail(err, errc::resource_limit, 0, "invalid resident extraction worker/controller/output/local plan");
  workspace_snapshot snapshot{};
  if (!list_objects(snapshot, err)) return false;
  uint64_t output_limits{}, reservation{};
  if (!checked_mul(uint64_t(count), options_.output_bytes, output_limits) ||
      !checked_add(snapshot.reserved_bytes, options_.controller_bytes, reservation) ||
      !checked_add(reservation, output_limits, reservation))
    return fail(err, errc::overflow, 0, "resident multi-extraction aggregate reservation overflow");
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "resident multi-extraction controller/output limits exceed aggregate capacity");
  report.controller.limit_bytes = options_.controller_bytes;
  for (size_t i = 0; i < count; ++i) report.jobs[i].output.limit_bytes = options_.output_bytes;
  auto cancelled = [&](size_t i) noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, i < count ? nodes[i] : 0,
         "resident multi-extraction cancelled at a synchronous boundary; no fragments published");
    // A common stop does not pretend the already completed siblings failed.
    if (i < count) { report.jobs[i].cancelled = true; remember(i); }
    return true;
  };
  if (cancelled(count)) return false;

  memory_budget controller{options_.controller_bytes};
  memory_budget* output_memory[4]{};
  graph* values[4]{};
  bool succeeded{};
  {
    anchored_source atlas{};
    anchor_handle anchors[4]{};
    succeeded = [&]() noexcept {
      const load_options atlas_options{.memory=&controller, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      auto phase = clock_ns();
      report.atlas_prepared = atlas.initialize(*source, source_handle.generation, atlas_options, err);
      report.atlas_prepare_ns = clock_ns() - phase;
      report.atlas = atlas.metrics();
      if (!report.atlas_prepared || cancelled(count)) return false;

      // Every local plan completes before ANY output owner is acquired. This
      // also covers a later oversized/invalid anchor after earlier valid ones.
      for (size_t i = 0; i < count; ++i) {
        if (cancelled(i)) return false;
        auto& job = report.jobs[i];
        phase = clock_ns();
        job.anchor_prepared = atlas.prepare_anchor(nodes[i], anchors[i], err);
        job.anchor_prepare_ns = clock_ns() - phase;
        if (!job.anchor_prepared) return remember(i);
        const auto& anchor = anchors[i];
        job.source_parent = anchor.source_parent(); job.source_edge = anchor.source_edge();
        job.preorder_begin = anchor.preorder_begin(); job.preorder_end = anchor.preorder_end();
        job.subtree_nodes = atlas.subtree_nodes(nodes[i]); job.subtree_leaves = atlas.subtree_leaves(nodes[i]);
        job.boundary_entries = atlas.boundary(anchor).genome.count;
        uint64_t fragment_nodes{};
        if (!checked_add(job.subtree_nodes, 1, fragment_nodes)) {
          fail(err, errc::overflow, nodes[i], "extraction fragment node count overflows"); return remember(i);
        }
        if (fragment_nodes > options_.max_search_nodes || job.subtree_leaves > options_.max_search_leaves) {
          fail(err, errc::resource_limit, nodes[i], "extraction fragment exceeds local node/leaf bounds"); return remember(i);
        }
        if (cancelled(i)) return false;
      }

      const auto acquire_output = [&](size_t i) noexcept {
        auto* allocation = memory_->allocate(sizeof(memory_budget),err);
        if (!allocation) return remember(i);
        output_memory[i] = ::new (allocation) memory_budget{options_.output_bytes};
        allocation = memory_->allocate(sizeof(graph),err);
        if (!allocation) return remember(i);
        values[i] = ::new (allocation) graph{}; return true;
      };
      if (parallel) {
        // Stable caller-owned descriptors and ONE private OUTPUT per row.
        // All anchors and local bounds above precede every owner acquisition.
        for (size_t i = 0; i < count; ++i)
          if (cancelled(i) || !acquire_output(i)) return false;
        sampling_executor executor{}; anchored_extraction_job jobs[4]{};
        const sampling_batch_options batch_options{.memory=&controller,.workers=options_.workers,
          .aggregate_owned_bytes=options_.aggregate_bytes,.cancellation=options_.cancellation};
        const bool ready = executor.initialize(count,batch_options,err);
        parallel->runtime = executor.metrics();
        if (!ready || cancelled(count)) return false;
        for (size_t i = 0; i < count; ++i) {
          auto& job = jobs[i]; job.id = i; job.anchor = anchors+i; job.output = values[i];
          job.options = {.memory=output_memory[i],.storage=options_.storage,.workers=1,
            .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
        }
        parallel->source_current_bytes = source->memory->current();
        parallel->controller_current_bytes = controller.current();
        const bool extracted = executor.run_anchored_extraction(jobs,count,parallel->batch,err);
        for (size_t i = 0; i < count; ++i) {
          const auto& native = jobs[i]; auto& job = report.jobs[i];
          parallel->status[i] = native.status; parallel->attempted[i] = native.attempted;
          job.extracted = native.extracted; job.verified = native.verified; job.extraction = native.extraction;
          job.cancelled = native.status == anchored_job_status::cancelled;
          job.problem = native.problem.code; job.problem_offset = native.problem.offset;
          job.extract_ns = native.extract_ns; job.verification_ns = native.verification_ns;
          if (native.extracted) {
            job.output_nodes = values[i]->nodes.size(); job.output_edges = values[i]->edges.size();
            job.output_mutations = values[i]->mutations.size(); job.output_alleles = values[i]->alleles.size();
          }
        }
        report.cancelled = report.cancelled || parallel->batch.cancelled != 0;
        if (!extracted || cancelled(count)) return false;
      } else for (size_t i = 0; i < count; ++i) {
        if (cancelled(i) || !acquire_output(i)) return false;
        auto& job = report.jobs[i];
        const load_options output_options{.memory=output_memory[i], .storage=options_.storage, .workers=1,
          .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
        phase = clock_ns();
        job.extracted = atlas.extract(anchors[i], *values[i], output_options, job.extraction, err);
        job.extract_ns = clock_ns() - phase;
        if (!job.extracted) return remember(i);
        job.output_nodes = values[i]->nodes.size(); job.output_edges = values[i]->edges.size();
        job.output_mutations = values[i]->mutations.size(); job.output_alleles = values[i]->alleles.size();
        if (cancelled(i)) return false;
        phase = clock_ns();
        job.verified = atlas.verify(anchors[i], *values[i], output_options, err);
        job.verification_ns = clock_ns() - phase;
        if (!job.verified) return remember(i);
        if (cancelled(i)) return false;
      }
      if (cancelled(count)) return false;

      // No fallible operations remain. Preserve reused-slot generations and
      // commit ALL owner/name records before writing the caller output array.
      object_handle committed[4]{};
      for (size_t i = 0; i < count; ++i) {
        auto& object = objects_[slots[i]];
        auto& job = report.jobs[i];
        memcpy(object.name, names[i], prefix_size + 3);
        object.value = values[i]; object.private_budget = output_memory[i];
        object.kind = object_kind::anchored_fragment; object.load_number = 0;
        job.output = observe(*output_memory[i]);
        job.handle = committed[i] = {slots[i], object.generation, this}; job.published = true;
        values[i] = nullptr; output_memory[i] = nullptr;
      }
      report.published = count;
      for (size_t i = 0; i < count; ++i) outputs[i] = committed[i];
      return true;
    }();
  }
  // Atlas and synchronous native scratch are gone. Destroy each graph before
  // its private budget, retaining zero CURRENT and truthful attempted history.
  for (size_t i = 0; i < count; ++i) {
    if (values[i]) { values[i]->~graph(); memory_->deallocate(values[i]); }
    if (output_memory[i]) {
      report.jobs[i].output = observe(*output_memory[i]);
      output_memory[i]->~memory_budget(); memory_->deallocate(output_memory[i]);
    }
  }
  report.controller = observe(controller);
  return succeeded;
}
} // namespace ogi_phylo::larch3
