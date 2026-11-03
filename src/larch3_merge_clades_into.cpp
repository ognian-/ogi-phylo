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

bool workspace::merge_clades_into(const char* destination, object_handle base_handle,
                                  object_handle parent_handle,
                                  const resident_clade_merge_request* requested, size_t count,
                                  object_handle& result, resident_clade_merge_into_report& report,
                                  error& err) noexcept {
  const auto started = clock_ns();
  char name[64]{};
  const bool name_valid = copy_name(destination, name);
  const bool requests_valid = requested && count && count <= 2;
  resident_clade_merge_request requests[2]{};
  if (requests_valid)
    for (size_t i = 0; i < count; ++i) requests[i] = requested[i];
  report = {};
  auto& common = report.clades;
  elapsed_timer elapsed{common.total_ns, started};
  common.parent = parent_handle; common.count = count;
  common.workers_requested = options_.workers;
  report.base.source = base_handle;
  if (!requests_valid)
    return fail(err, errc::resource_limit, 0, "resident clade accumulation needs 1..2 ordered node/fragment requests");
  for (size_t i = 0; i < count; ++i) {
    common.requests[i].source_node = requests[i].node;
    common.requests[i].fragment = requests[i].fragment;
  }
  if (!name_valid)
    return fail(err, errc::malformed, 0, "invalid clade-accumulation destination (identifier, at most 63 bytes)");
  uint32_t slot{};
  if (!graph_slot(name, slot, err)) return false;
  auto base_failed = [&]() noexcept {
    report.base.problem = err.code; report.base.problem_offset = err.offset;
    return false;
  };
  const auto* base = graph_view(base_handle, err);
  if (!base) return base_failed();
  if (objects_[base_handle.slot].kind == object_kind::anchored_fragment) {
    fail(err, errc::invalid_graph, 0, "clade accumulation requires an ordinary complete BASE graph");
    return base_failed();
  }
  if (!base->finalized || !base->memory || base->root >= base->nodes.size()) {
    fail(err, errc::invalid_graph, 0, "clade accumulation requires a finalized BASE graph");
    return base_failed();
  }
  if (base->nodes.size() > options_.max_nodes || base->edges.size() > options_.max_edges) {
    fail(err, errc::resource_limit, 0, "clade-accumulation BASE exceeds workspace global graph bounds");
    return base_failed();
  }
  if (base->nodes[base->root].genome.id || base->nodes[base->root].genome.count) {
    fail(err, errc::unsupported, base->root, "clade-accumulation BASE requires an ordinary reference UA");
    return base_failed();
  }
  const auto* parent = graph_view(parent_handle, err);
  if (!parent) return false;
  const auto parent_kind = objects_[parent_handle.slot].kind;
  if (parent_kind != object_kind::sampled_tree && parent_kind != object_kind::fitch_tree)
    return fail(err, errc::invalid_graph, 0, "clade accumulation requires an eligible sampled/Fitch parent tree");
  if (!parent->finalized || !parent->memory || parent->root >= parent->nodes.size())
    return fail(err, errc::invalid_graph, 0, "clade accumulation requires a finalized parent graph");
  if (parent->nodes.size() > options_.max_nodes || parent->edges.size() > options_.max_edges)
    return fail(err, errc::resource_limit, 0, "clade-accumulation parent exceeds workspace global graph bounds");
  if (parent->nodes[parent->root].genome.id || parent->nodes[parent->root].genome.count)
    return fail(err, errc::unsupported, parent->root, "clade-accumulation parent requires an ordinary reference UA");
  auto request_failed = [&](size_t i) noexcept {
    common.requests[i].problem = err.code; common.requests[i].problem_offset = err.offset;
    return false;
  };
  const graph* fragments[2]{};
  // Resolve EVERY cheap source/kind/ID/global-cap check before private work.
  // Exact BASE universe/reference/genome compatibility stays in native add.
  for (size_t i = 0; i < count; ++i) {
    fragments[i] = graph_view(requests[i].fragment, err);
    if (!fragments[i]) return request_failed(i);
    if (objects_[requests[i].fragment.slot].kind != object_kind::anchored_fragment) {
      fail(err, errc::invalid_graph, i, "clade accumulation requires explicitly tagged anchored fragments");
      return request_failed(i);
    }
    const auto& fragment = *fragments[i];
    if (!fragment.finalized || !fragment.memory || fragment.root >= fragment.nodes.size()) {
      fail(err, errc::invalid_graph, i, "clade accumulation requires finalized fragment graphs");
      return request_failed(i);
    }
    if (fragment.nodes.size() > options_.max_nodes || fragment.edges.size() > options_.max_edges) {
      fail(err, errc::resource_limit, i, "clade-accumulation fragment exceeds workspace global graph bounds");
      return request_failed(i);
    }
    if (requests[i].node >= parent->nodes.size() || requests[i].node == parent->root) {
      fail(err, errc::invalid_graph, requests[i].node, "clade-accumulation node must be a non-UA parent-runtime node ID");
      return request_failed(i);
    }
  }
  if (!options_.workers || options_.workers > 64 || !options_.max_nodes || !options_.max_edges ||
      !options_.controller_bytes || !options_.merge_bytes || !options_.output_bytes)
    return fail(err, errc::resource_limit, 0, "invalid resident clade-accumulation worker/global/private-budget plan");
  workspace_snapshot snapshot{};
  if (!list_objects(snapshot, err)) return false;
  uint64_t reservation{};
  if (!checked_add(snapshot.reserved_bytes, options_.controller_bytes, reservation) ||
      !checked_add(reservation, options_.merge_bytes, reservation) ||
      !checked_add(reservation, options_.output_bytes, reservation))
    return fail(err, errc::overflow, 0, "resident clade-accumulation aggregate reservation overflow");
  common.reserved_bytes = reservation;
  if (reservation > options_.aggregate_bytes)
    return fail(err, errc::resource_limit, 0, "resident clade-accumulation controller/merger/output limits exceed aggregate capacity");
  common.controller.limit_bytes = options_.controller_bytes;
  common.merger.limit_bytes = options_.merge_bytes;
  common.output.limit_bytes = options_.output_bytes;
  auto cancelled = [&](uint64_t offset) noexcept {
    if (!options_.cancellation.stop_requested()) return false;
    common.cancelled = true;
    fail(err, errc::unsupported, offset, "resident clade accumulation cancelled at a synchronous boundary; no result published");
    return true;
  };
  if (cancelled(0)) return false;

  memory_budget controller{options_.controller_bytes}, merge_memory{options_.merge_bytes};
  memory_budget* output_memory{};
  graph* value{};
  bool succeeded{};
  {
    // Reverse destruction retires the merger before the borrowed source atlas.
    anchored_source atlas{};
    merge_dag merger{};
    succeeded = [&]() noexcept {
      const load_options atlas_options{.memory=&controller, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      common.workers_used = 1;
      auto phase = clock_ns();
      common.atlas_prepared = atlas.initialize(*parent, parent_handle.generation, atlas_options, err);
      common.atlas_prepare_ns = clock_ns() - phase;
      common.atlas = atlas.metrics();
      if (!common.atlas_prepared || cancelled(0)) return false;
      const load_options merge_options{.memory=&merge_memory, .storage=options_.storage, .workers=1,
        .max_nodes=options_.max_nodes, .max_edges=options_.max_edges};
      phase = clock_ns();
      common.merger_initialized = merger.initialize(merge_options, err);
      common.initialize_ns = clock_ns() - phase;
      if (!common.merger_initialized || cancelled(0)) return false;
      phase = clock_ns();
      common.source_bound = merger.bind_source(atlas, err);
      common.bind_ns = clock_ns() - phase;
      if (!common.source_bound || cancelled(0)) return false;

      anchor_handle anchors[2]{};
      for (size_t i = 0; i < count; ++i) {
        auto& request = common.requests[i];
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
        auto& request = common.requests[i]; request.attempted = true;
        phase = clock_ns();
        request.added = merger.add_anchored(anchors[i], *fragments[i], err);
        request.add_ns = clock_ns() - phase;
        if (!request.added) return request_failed(i);
        ++common.added;
      }
      if (cancelled(count)) return false;
      // This is a concrete late ordinary ingestion, NOT a second merger or an
      // intermediate snapshot. It preserves PARENT,V0,V1,BASE first-equal order.
      report.base.attempted = true;
      phase = clock_ns();
      report.base.added = merger.add(*base, err);
      report.base.add_ns = clock_ns() - phase;
      if (!report.base.added) return base_failed();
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
      common.snapshot_attempted = true;
      if (!merger.snapshot(*value, output_options, err)) return false;
      common.snapshot_complete = true;
      common.output_nodes = value->nodes.size(); common.output_edges = value->edges.size();
      common.output_mutations = value->mutations.size(); common.output_alleles = value->alleles.size();
      if (cancelled(count)) return false;
      phase = clock_ns();
      common.validated = validate_semantics(*value, output_options, err, &common.validation);
      common.validation_ns = clock_ns() - phase;
      if (!common.validated || cancelled(count)) return false;

      auto& object = objects_[slot];
      memcpy(object.name, name, strlen(name) + 1);
      object.value = value; object.private_budget = output_memory;
      object.kind = object_kind::merged_result; object.load_number = 0;
      common.published = true; result = {slot, object.generation, this};
      return true;
    }();
    // Any failed prefix is destroy-only, but its native work remains observable.
    common.merge = merger.metrics;
  }
  if (!succeeded && value) { value->~graph(); memory_->deallocate(value); }
  if (output_memory) {
    common.output = observe(*output_memory);
    if (!succeeded) { output_memory->~memory_budget(); memory_->deallocate(output_memory); }
  }
  common.merger = observe(merge_memory);
  common.controller = observe(controller);
  return succeeded;
}
} // namespace ogi_phylo::larch3
