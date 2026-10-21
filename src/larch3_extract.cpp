#include <ogi_phylo/larch3.hpp>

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
} // namespace ogi_phylo::larch3
