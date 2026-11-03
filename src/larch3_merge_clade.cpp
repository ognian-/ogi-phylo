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
} // namespace

bool workspace::merge_clade(const char* destination, object_handle parent_handle, uint64_t node_id,
                            object_handle fragment_handle, object_handle& result,
                            resident_clade_merge_report& report, error& err) noexcept {
  const auto started = clock_ns();
  char name[64]{};
  const bool name_valid = copy_name(destination, name);
  report = {};
  elapsed_timer elapsed{report.total_ns, started};
  report.parent = parent_handle; report.fragment = fragment_handle; report.source_node = node_id;
  report.workers_requested = options_.workers;
  if (!name_valid)
    return fail(err, errc::malformed, 0, "invalid clade-merge destination (identifier, at most 63 bytes)");
  uint32_t slot{};
  if (!graph_slot(name, slot, err)) return false;
  const auto* parent = graph_view(parent_handle, err);
  if (!parent) return false;
  const auto* fragment = graph_view(fragment_handle, err);
  if (!fragment) return false;
  const auto parent_kind = objects_[parent_handle.slot].kind;
  if (parent_kind != object_kind::sampled_tree && parent_kind != object_kind::fitch_tree)
    return fail(err, errc::invalid_graph, 0, "clade merge requires an eligible sampled/Fitch parent tree");
  if (objects_[fragment_handle.slot].kind != object_kind::anchored_fragment)
    return fail(err, errc::invalid_graph, 0, "clade merge requires an explicitly tagged anchored fragment");
  if (!parent->finalized || !parent->memory || parent->root >= parent->nodes.size() ||
      !fragment->finalized || !fragment->memory || fragment->root >= fragment->nodes.size())
    return fail(err, errc::invalid_graph, 0, "clade merge requires finalized parent and fragment graphs");
  if (parent->nodes.size() > options_.max_nodes || parent->edges.size() > options_.max_edges ||
      fragment->nodes.size() > options_.max_nodes || fragment->edges.size() > options_.max_edges)
    return fail(err, errc::resource_limit, 0, "clade-merge input exceeds workspace global graph bounds");
  if (node_id >= parent->nodes.size() || node_id == parent->root)
    return fail(err, errc::invalid_graph, node_id, "clade-merge node must be a non-UA parent-runtime node ID");
  const auto root_genome = parent->nodes[parent->root].genome;
  if (root_genome.id || root_genome.count)
    return fail(err, errc::unsupported, parent->root, "clade-merge parent requires an ordinary reference UA");
  if (!options_.workers || options_.workers > 64 || !options_.max_nodes || !options_.max_edges ||
      !options_.controller_bytes || !options_.merge_bytes || !options_.output_bytes)
    return fail(err, errc::resource_limit, 0, "invalid resident clade-merge worker/global/private-budget plan");
  workspace_snapshot snapshot{};
  if (!list_objects(snapshot, err)) return false;
  uint64_t reservation{};
  if (!checked_add(snapshot.reserved_bytes, options_.controller_bytes, reservation) ||
      !checked_add(reservation, options_.merge_bytes, reservation) ||
      !checked_add(reservation, options_.output_bytes, reservation))
    return fail(err, errc::overflow, 0, "resident clade-merge aggregate reservation overflow");
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "resident clade-merge controller/merger/output limits exceed aggregate capacity");
  report.controller.limit_bytes = options_.controller_bytes;
  report.merger.limit_bytes = options_.merge_bytes;
  report.output.limit_bytes = options_.output_bytes;
  auto cancelled = [&]() noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, node_id, "resident clade merge cancelled at a synchronous boundary; no result published");
    return true;
  };
  if (cancelled()) return false;

  memory_budget controller{options_.controller_bytes}, merge_memory{options_.merge_bytes};
  memory_budget* output_memory{};
  graph* value{};
  bool succeeded{};
  {
    // The merger borrows its atlas/source maps, so it MUST retire before the
    // atlas; both private budgets outlive their respective native owners.
    anchored_source atlas{};
    merge_dag merger{};
    succeeded = [&]() noexcept {
      const load_options atlas_options{.memory=&controller, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      report.workers_used = 1;
      auto phase = clock_ns();
      report.atlas_prepared = atlas.initialize(*parent, parent_handle.generation, atlas_options, err);
      report.atlas_prepare_ns = clock_ns() - phase;
      report.atlas = atlas.metrics();
      if (!report.atlas_prepared || cancelled()) return false;

      const load_options merge_options{.memory=&merge_memory, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      phase = clock_ns();
      report.merger_initialized = merger.initialize(merge_options, err);
      report.initialize_ns = clock_ns() - phase;
      if (!report.merger_initialized || cancelled()) return false;
      phase = clock_ns();
      report.source_bound = merger.bind_source(atlas, err);
      report.bind_ns = clock_ns() - phase;
      if (!report.source_bound || cancelled()) return false;

      anchor_handle anchor{};
      phase = clock_ns();
      report.anchor_prepared = merger.prepare_anchor(node_id, anchor, err);
      report.anchor_prepare_ns = clock_ns() - phase;
      if (!report.anchor_prepared) return false;
      report.source_parent = anchor.source_parent(); report.source_edge = anchor.source_edge();
      report.preorder_begin = anchor.preorder_begin(); report.preorder_end = anchor.preorder_end();
      report.subtree_nodes = atlas.subtree_nodes(node_id); report.subtree_leaves = atlas.subtree_leaves(node_id);
      report.boundary_entries = atlas.boundary(anchor).genome.count;
      if (cancelled()) return false;
      phase = clock_ns();
      // ONLY a destination-merger-prepared capability may enter. This checks
      // actual boundary/reference/named-leaf compatibility, not historical
      // extraction equality, novelty or a changed/improved-tree predicate.
      report.added = merger.add_anchored(anchor, *fragment, err);
      report.add_ns = clock_ns() - phase;
      if (!report.added || cancelled()) return false;

      auto* allocation = memory_->allocate(sizeof(memory_budget), err);
      if (!allocation) return false;
      output_memory = ::new (allocation) memory_budget{options_.output_bytes};
      allocation = memory_->allocate(sizeof(graph), err);
      if (!allocation) return false;
      value = ::new (allocation) graph{};
      const load_options output_options{.memory=output_memory, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      if (cancelled()) return false;
      report.snapshot_attempted = true;
      if (!merger.snapshot(*value, output_options, err)) return false;
      report.snapshot_complete = true;
      report.output_nodes = value->nodes.size(); report.output_edges = value->edges.size();
      report.output_mutations = value->mutations.size(); report.output_alleles = value->alleles.size();
      if (cancelled()) return false;
      phase = clock_ns();
      report.validated = validate_semantics(*value, output_options, err, &report.validation);
      report.validation_ns = clock_ns() - phase;
      if (!report.validated || cancelled()) return false;

      // The original complete parent was ingested by bind_source; add_anchored
      // contributed its complete substituted variant. Publish their projected
      // whole DAG exactly once, without granting new permissions to fragments.
      auto& object = objects_[slot];
      memcpy(object.name, name, strlen(name) + 1);
      object.value = value; object.private_budget = output_memory;
      object.kind = object_kind::merged_result; object.load_number = 0;
      report.published = true; result = {slot, object.generation, this};
      return true;
    }();
    // Failed/poisoned additions are destroy-only. Preserve their actual native
    // metric prefix before merger destruction, which precedes atlas teardown.
    report.merge = merger.metrics;
  }
  if (!succeeded && value) { value->~graph(); memory_->deallocate(value); }
  if (output_memory) {
    report.output = observe(*output_memory);
    if (!succeeded) { output_memory->~memory_budget(); memory_->deallocate(output_memory); }
  }
  report.merger = observe(merge_memory);
  report.controller = observe(controller);
  return succeeded;
}

bool workspace::merge_clades(const char* destination, object_handle parent_handle,
                             const resident_clade_merge_request* requested, size_t count,
                             object_handle& result, resident_clade_merge_batch_report& report,
                             error& err) noexcept {
  const auto started = clock_ns();
  char name[64]{};
  const bool name_valid = copy_name(destination, name);
  const bool requests_valid = requested && count && count <= 3;
  resident_clade_merge_request requests[3]{};
  if (requests_valid)
    for (size_t i = 0; i < count; ++i) requests[i] = requested[i];
  report = {};
  elapsed_timer elapsed{report.total_ns, started};
  report.parent = parent_handle; report.count = count;
  report.workers_requested = options_.workers;
  if (!requests_valid)
    return fail(err, errc::resource_limit, 0, "resident clade merge needs 1..3 ordered node/fragment requests");
  for (size_t i = 0; i < count; ++i) {
    report.requests[i].source_node = requests[i].node;
    report.requests[i].fragment = requests[i].fragment;
  }
  if (!name_valid)
    return fail(err, errc::malformed, 0, "invalid clade-merge destination (identifier, at most 63 bytes)");
  uint32_t slot{};
  if (!graph_slot(name, slot, err)) return false;
  const auto* parent = graph_view(parent_handle, err);
  if (!parent) return false;
  const auto parent_kind = objects_[parent_handle.slot].kind;
  if (parent_kind != object_kind::sampled_tree && parent_kind != object_kind::fitch_tree)
    return fail(err, errc::invalid_graph, 0, "clade merge requires an eligible sampled/Fitch parent tree");
  if (!parent->finalized || !parent->memory || parent->root >= parent->nodes.size())
    return fail(err, errc::invalid_graph, 0, "clade merge requires a finalized parent graph");
  if (parent->nodes.size() > options_.max_nodes || parent->edges.size() > options_.max_edges)
    return fail(err, errc::resource_limit, 0, "clade-merge parent exceeds workspace global graph bounds");
  const auto root_genome = parent->nodes[parent->root].genome;
  if (root_genome.id || root_genome.count)
    return fail(err, errc::unsupported, parent->root, "clade-merge parent requires an ordinary reference UA");
  const graph* fragments[3]{};
  auto request_failed = [&](size_t i) noexcept {
    report.requests[i].problem = err.code;
    report.requests[i].problem_offset = err.offset;
    return false;
  };
  // Every cheap handle/kind/ID/graph check precedes all private allocation.
  for (size_t i = 0; i < count; ++i) {
    fragments[i] = graph_view(requests[i].fragment, err);
    if (!fragments[i]) return request_failed(i);
    if (objects_[requests[i].fragment.slot].kind != object_kind::anchored_fragment) {
      fail(err, errc::invalid_graph, i, "clade merge requires explicitly tagged anchored fragments");
      return request_failed(i);
    }
    const auto& fragment = *fragments[i];
    if (!fragment.finalized || !fragment.memory || fragment.root >= fragment.nodes.size()) {
      fail(err, errc::invalid_graph, i, "clade merge requires finalized fragment graphs");
      return request_failed(i);
    }
    if (fragment.nodes.size() > options_.max_nodes || fragment.edges.size() > options_.max_edges) {
      fail(err, errc::resource_limit, i, "clade-merge fragment exceeds workspace global graph bounds");
      return request_failed(i);
    }
    if (requests[i].node >= parent->nodes.size() || requests[i].node == parent->root) {
      fail(err, errc::invalid_graph, requests[i].node, "clade-merge node must be a non-UA parent-runtime node ID");
      return request_failed(i);
    }
  }
  if (!options_.workers || options_.workers > 64 || !options_.max_nodes || !options_.max_edges ||
      !options_.controller_bytes || !options_.merge_bytes || !options_.output_bytes)
    return fail(err, errc::resource_limit, 0, "invalid resident clade-merge worker/global/private-budget plan");
  workspace_snapshot snapshot{};
  if (!list_objects(snapshot, err)) return false;
  uint64_t reservation{};
  if (!checked_add(snapshot.reserved_bytes, options_.controller_bytes, reservation) ||
      !checked_add(reservation, options_.merge_bytes, reservation) ||
      !checked_add(reservation, options_.output_bytes, reservation))
    return fail(err, errc::overflow, 0, "resident clade-merge aggregate reservation overflow");
  report.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "resident clade-merge controller/merger/output limits exceed aggregate capacity");
  report.controller.limit_bytes = options_.controller_bytes;
  report.merger.limit_bytes = options_.merge_bytes;
  report.output.limit_bytes = options_.output_bytes;
  auto cancelled = [&](uint64_t offset) noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, offset, "resident clade merge cancelled at a synchronous boundary; no result published");
    return true;
  };
  if (cancelled(0)) return false;

  memory_budget controller{options_.controller_bytes}, merge_memory{options_.merge_bytes};
  memory_budget* output_memory{};
  graph* value{};
  bool succeeded{};
  {
    // The merger borrows the immutable atlas/source maps. Reverse destruction
    // retires it before the atlas, and both private budgets outlive their owners.
    anchored_source atlas{};
    merge_dag merger{};
    succeeded = [&]() noexcept {
      const load_options atlas_options{.memory=&controller, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      report.workers_used = 1;
      auto phase = clock_ns();
      report.atlas_prepared = atlas.initialize(*parent, parent_handle.generation, atlas_options, err);
      report.atlas_prepare_ns = clock_ns() - phase;
      report.atlas = atlas.metrics();
      if (!report.atlas_prepared || cancelled(0)) return false;

      const load_options merge_options{.memory=&merge_memory, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      phase = clock_ns();
      report.merger_initialized = merger.initialize(merge_options, err);
      report.initialize_ns = clock_ns() - phase;
      if (!report.merger_initialized || cancelled(0)) return false;
      phase = clock_ns();
      report.source_bound = merger.bind_source(atlas, err);
      report.bind_ns = clock_ns() - phase;
      if (!report.source_bound || cancelled(0)) return false;

      anchor_handle anchors[3]{};
      // ALL source/destination-bound capabilities exist before ANY addition.
      // Later additions still refer to this same original immutable generation.
      for (size_t i = 0; i < count; ++i) {
        auto& request = report.requests[i];
        phase = clock_ns();
        request.anchor_prepared = merger.prepare_anchor(requests[i].node, anchors[i], err);
        request.anchor_prepare_ns = clock_ns() - phase;
        if (!request.anchor_prepared) return request_failed(i);
        request.source_parent = anchors[i].source_parent(); request.source_edge = anchors[i].source_edge();
        request.preorder_begin = anchors[i].preorder_begin(); request.preorder_end = anchors[i].preorder_end();
        request.subtree_nodes = atlas.subtree_nodes(requests[i].node);
        request.subtree_leaves = atlas.subtree_leaves(requests[i].node);
        request.boundary_entries = atlas.boundary(anchors[i]).genome.count;
        if (cancelled(i)) return false;
      }
      for (size_t i = 0; i < count; ++i) {
        if (cancelled(i)) return false;
        auto& request = report.requests[i]; request.attempted = true;
        phase = clock_ns();
        request.added = merger.add_anchored(anchors[i], *fragments[i], err);
        request.add_ns = clock_ns() - phase;
        if (!request.added) return request_failed(i);
        ++report.added;
      }
      if (cancelled(count)) return false;

      auto* allocation = memory_->allocate(sizeof(memory_budget), err);
      if (!allocation) return false;
      output_memory = ::new (allocation) memory_budget{options_.output_bytes};
      allocation = memory_->allocate(sizeof(graph), err);
      if (!allocation) return false;
      value = ::new (allocation) graph{};
      const load_options output_options{.memory=output_memory, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      if (cancelled(count)) return false;
      report.snapshot_attempted = true;
      if (!merger.snapshot(*value, output_options, err)) return false;
      report.snapshot_complete = true;
      report.output_nodes = value->nodes.size(); report.output_edges = value->edges.size();
      report.output_mutations = value->mutations.size(); report.output_alleles = value->alleles.size();
      if (cancelled(count)) return false;
      phase = clock_ns();
      report.validated = validate_semantics(*value, output_options, err, &report.validation);
      report.validation_ns = clock_ns() - phase;
      if (!report.validated || cancelled(count)) return false;

      // One nonfallible publication follows original + all independent variant
      // ingestions, complete snapshot, full validation and the final stop gate.
      auto& object = objects_[slot];
      memcpy(object.name, name, strlen(name) + 1);
      object.value = value; object.private_budget = output_memory;
      object.kind = object_kind::merged_result; object.load_number = 0;
      report.published = true; result = {slot, object.generation, this};
      return true;
    }();
    // Retain the truthful successful/failed native prefix, even though any
    // failure discards the entire temporary merger rather than rolling it back.
    report.merge = merger.metrics;
  }
  if (!succeeded && value) { value->~graph(); memory_->deallocate(value); }
  if (output_memory) {
    report.output = observe(*output_memory);
    if (!succeeded) { output_memory->~memory_budget(); memory_->deallocate(output_memory); }
  }
  report.merger = observe(merge_memory);
  report.controller = observe(controller);
  return succeeded;
}
} // namespace ogi_phylo::larch3
