#include <ogi_phylo/working_fitch.hpp>

namespace ogi_phylo {
namespace {

struct timer {
  uint64_t& value;
  uint64_t start{clock_ns()};
  ~timer() {
    const auto elapsed = clock_ns() - start;
    value = elapsed > __UINT64_MAX__ - value ? __UINT64_MAX__ : value + elapsed;
  }
};
bool increase(uint64_t& value, uint64_t amount, error& err) noexcept {
  if (!checked_add(value, amount, value))
    return fail(err, errc::overflow, 0, "working Fitch work or score overflow");
  return true;
}
int32_t reference_base(const graph& source, int32_t position) noexcept {
  switch (source.strings[source.reference_sequence.offset + uint64_t(position - 1)]) {
    case 'C': case 'c': return 1;
    case 'G': case 'g': return 2;
    case 'T': case 't': return 3;
    default: return 0;
  }
}

struct workspace {
  struct leaf_cursor {
    genome_cursor cursor{};
    genome_entry lookahead{};
    uint64_t dense_id{};
    bool ready{};
  };
  memory_budget& memory;
  working_fitch_metrics& metrics;
  working_fitch_leaf_access access;
  // dense[id] is the BFS position plus one, or zero when unreachable. DP cells
  // are dense in active nodes, not in the historical stable-ID slot count.
  buffer<uint64_t> dense, order;
  buffer<uint8_t> seen_edges, bitmap, cells, references;
  buffer<int32_t> sites;
  buffer<uint64_t> support;
  buffer<leaf_cursor> cursors;
  uint64_t width{};

  workspace(memory_budget& budget, working_fitch_metrics& observed,
            working_fitch_leaf_access selected) noexcept
      : memory{budget}, metrics{observed}, access{selected}, dense{budget, true}, order{budget, true},
        seen_edges{budget, true}, bitmap{budget, true}, cells{budget, true},
        references{budget, true}, sites{budget, true}, support{budget, true}, cursors{budget, true} {}

  bool observe(error& err) noexcept {
    uint64_t bytes{}, amount{};
    auto add = [&](uint64_t count, uint64_t size) noexcept {
      return checked_mul(count, size, amount) && checked_add(bytes, amount, bytes);
    };
    if (!add(dense.capacity(), sizeof(uint64_t)) || !add(order.capacity(), sizeof(uint64_t)) ||
        !add(seen_edges.capacity(), 1) || !add(bitmap.capacity(), 1) || !add(cells.capacity(), 1) ||
        !add(references.capacity(), 1) || !add(sites.capacity(), sizeof(int32_t)) ||
        !add(support.capacity(), sizeof(uint64_t)) || !add(cursors.capacity(), sizeof(leaf_cursor)))
      return fail(err, errc::overflow, 0, "working Fitch scratch accounting overflow");
    if (bytes > metrics.workspace_bytes) metrics.workspace_bytes = bytes;
    return true;
  }

  bool topology(const working_tree& tree, const graph& source, error& err) noexcept {
    const auto nodes = tree.node_slots(), edges = tree.edge_slots(), root = tree.root();
    metrics.node_slots = nodes; metrics.edge_slots = edges;
    if (!nodes || root >= nodes || nodes > __SIZE_MAX__ || edges > __SIZE_MAX__)
      return fail(err, errc::invalid_graph, root, "working Fitch has invalid stable topology bounds");
    const auto prepared = dense.resize(size_t(nodes), err) && seen_edges.resize(size_t(edges), err) &&
      order.reserve(size_t(nodes), err);
    if (!observe(err) || !prepared) return false;
    const auto& ua = tree.node_at(root);
    const auto boundary=tree.boundary();
    const bool anchored=tree.anchor_provenance()!=nullptr;
    if (!ua.active || ua.kind != node_kind::ua || ua.parent_edge != spr_no_id || ua.child_count != 1 ||
        ua.source_node != (anchored?spr_no_id:source.root) || boundary.storage!=&source.genome_storage ||
        boundary.genome.id!=ua.genome.id || boundary.genome.count!=ua.genome.count)
      return fail(err, errc::invalid_graph, root, "working Fitch requires one inherited fixed UA edge");
    dense[size_t(root)] = 1;
    if (!order.push(root, err)) return false; // Capacity was reserved above.
    for (size_t head = 0; head < order.size(); ++head) {
      const auto id = order[head]; const auto& node = tree.node_at(id);
      if (!node.active || (id != root &&
          ((node.kind != node_kind::leaf && node.kind != node_kind::inner) ||
           (node.kind == node_kind::leaf && node.child_count) ||
           (node.kind == node_kind::inner && node.child_count < 2))))
        return fail(err, errc::invalid_graph, id, "working Fitch has an invalid active node degree");
      if (node.source_node != spr_no_id) {
        if (node.source_node >= source.nodes.size())
          return fail(err, errc::invalid_graph, id, "working Fitch source node is out of range");
        const auto& original = source.nodes[node.source_node];
        if (node.genome.id != original.genome.id || node.genome.count != original.genome.count || node.kind != original.kind)
          return fail(err, errc::invalid_graph, id, "working Fitch original node state changed");
      } else if (node.kind != node_kind::inner && !(id==root&&anchored&&node.kind==node_kind::ua)) {
        return fail(err, errc::invalid_graph, id, "working Fitch synthetic node is not internal");
      }
      if (!increase(metrics.nodes, 1, err) ||
          (node.kind == node_kind::leaf && !increase(metrics.leaves, 1, err))) return false;
      uint64_t count{}, previous = spr_no_id;
      for (auto edge = node.first_child; edge != spr_no_id;) {
        if (edge >= edges || seen_edges[size_t(edge)])
          return fail(err, errc::invalid_graph, edge, "working Fitch has a repeated or invalid child edge");
        const auto& link = tree.edge_at(edge);
        if (!link.active || link.parent != id || link.previous != previous || link.child >= nodes ||
            !tree.node_at(link.child).active || tree.node_at(link.child).parent_edge != edge || dense[size_t(link.child)])
          return fail(err, errc::invalid_graph, edge, "working Fitch adjacency or tree cycle is invalid");
        seen_edges[size_t(edge)] = 1;
        if (order.size() == __SIZE_MAX__)
          return fail(err, errc::overflow, edge, "working Fitch dense topology range overflow");
        dense[size_t(link.child)] = uint64_t(order.size()) + 1;
        if (!order.push(link.child, err) || !increase(metrics.edges, 1, err) || !increase(count, 1, err)) return false;
        previous = edge; edge = link.next;
      }
      if (count != node.child_count || previous != node.last_child)
        return fail(err, errc::invalid_graph, id, "working Fitch degree and linked children differ");
    }
    for (uint64_t id = 0; id < nodes; ++id)
      if (tree.node_at(id).active != bool(dense[size_t(id)]))
        return fail(err, errc::invalid_graph, id, "working Fitch active node is unreachable");
    for (uint64_t id = 0; id < edges; ++id)
      if (tree.edge_at(id).active != bool(seen_edges[size_t(id)]))
        return fail(err, errc::invalid_graph, id, "working Fitch active edge is unreachable");
    if (metrics.nodes != metrics.edges + 1 || !metrics.leaves)
      return fail(err, errc::invalid_graph, root, "working Fitch active tree counts disagree");
    // No edge bitmap is needed after complete reachability validation.
    seen_edges = buffer<uint8_t>{memory, true};
    return true;
  }

  bool discover(const working_tree& tree, const graph& source,
                const fitch_options& algorithm, error& err) noexcept {
    const auto reference_size = source.reference_sequence.size;
    const auto bitmap_size = reference_size / 8 + uint64_t(reference_size % 8 != 0);
    if (bitmap_size > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "working Fitch site bitmap overflow");
    auto prepared = bitmap.resize(size_t(bitmap_size), err);
    if (!observe(err) || !prepared) return false;
    for (size_t i = 0; i < order.size(); ++i) {
      const auto id = order[i]; const auto& node = tree.node_at(id);
      if (id != tree.root() && node.kind != node_kind::leaf) continue;
      genome_difference_cursor cursor{};
      if (!source.genome_storage.begin_difference(node.genome, {}, cursor, err)) return false;
      genome_difference entry{};
      while (source.genome_storage.next_difference(cursor, entry, &metrics.genome)) {
        if (!entry.left_present || entry.position <= 0 || uint64_t(entry.position) > reference_size ||
            entry.left_base < 0 || entry.left_base > 3)
          return fail(err, errc::invalid_graph, id, "working Fitch leaf or UA genome position/state is invalid");
        const auto offset = uint64_t(entry.position - 1), byte = offset / 8;
        const auto bit = uint8_t(1U << (offset % 8));
        if (!(bitmap[size_t(byte)] & bit)) {
          bitmap[size_t(byte)] |= bit;
          if (!increase(metrics.active_sites, 1, err)) return false;
          if (metrics.active_sites > algorithm.max_active_sites)
            return fail(err, errc::resource_limit, id, "working Fitch active-site limit exceeded");
        }
      }
    }
    uint64_t work{};
    if (!checked_mul(metrics.nodes, metrics.active_sites, work))
      return fail(err, errc::overflow, 0, "working Fitch one-pass node-site work overflow");
    if (work > algorithm.max_node_site_work)
      return fail(err, errc::resource_limit, 0, "working Fitch one-pass node-site work limit exceeded");
    if (metrics.active_sites > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "working Fitch active-site list overflow");
    prepared = sites.reserve(size_t(metrics.active_sites), err);
    if (!observe(err) || !prepared) return false;
    const auto scanned = reference_size < uint64_t(__INT32_MAX__) ? reference_size : uint64_t(__INT32_MAX__);
    for (uint64_t offset = 0; offset < scanned; ++offset)
      if ((bitmap[size_t(offset / 8)] & (1U << (offset % 8))) && !sites.push(int32_t(offset + 1), err)) return false;
    if (sites.size() != metrics.active_sites)
      return fail(err, errc::invalid_graph, 0, "working Fitch site discovery count changed");
    bitmap = buffer<uint8_t>{memory, true};
    width = algorithm.tile_sites < metrics.active_sites ? algorithm.tile_sites : metrics.active_sites;
    uint64_t cell_count{}, support_count{};
    if (!checked_mul(metrics.nodes, width, cell_count) || cell_count > __SIZE_MAX__ ||
        !checked_mul(width, 4, support_count) || support_count > __SIZE_MAX__ || width > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "working Fitch tiled workspace overflow");
    prepared = cells.resize(size_t(cell_count), err) && support.resize(size_t(support_count), err) &&
      references.resize(size_t(width), err);
    if (!observe(err) || !prepared) return false;
    if (access == working_fitch_leaf_access::stream && metrics.active_sites) {
      if (metrics.leaves > __SIZE_MAX__)
        return fail(err, errc::overflow, 0, "working Fitch leaf cursor count overflow");
      metrics.leaf_cursor_record_bytes = sizeof(leaf_cursor);
      prepared = cursors.resize(size_t(metrics.leaves), err);
      metrics.leaf_cursor_capacity = cursors.capacity();
      if (!checked_mul(metrics.leaf_cursor_capacity, sizeof(leaf_cursor), metrics.leaf_cursor_workspace_bytes))
        return fail(err, errc::overflow, 0, "working Fitch leaf cursor payload overflow");
      if (!observe(err) || !prepared) return false;
    }
    return true;
  }

  bool advance(leaf_cursor& cursor, const graph& source, error& err) noexcept {
    if (!increase(metrics.leaf_cursor_advances, 1, err)) return false;
    cursor.ready = source.genome_storage.next(cursor.cursor, cursor.lookahead, &metrics.leaf_projection_genome);
    return !cursor.ready || increase(metrics.leaf_cursor_entries, 1, err);
  }

  bool project(const working_tree& tree, const graph& source, uint64_t begin,
               uint64_t tile, error& err) noexcept {
    timer projection{metrics.leaf_projection_ns};
    for (uint64_t site = 0; site < tile; ++site)
      references[size_t(site)] = uint8_t(reference_base(source, sites[size_t(begin + site)]));
    if (access == working_fitch_leaf_access::stream) {
      if (!begin) {
        size_t leaf{};
        for (size_t dense_id = 0; dense_id < order.size(); ++dense_id) {
          const auto& node = tree.node_at(order[dense_id]);
          if (node.kind != node_kind::leaf) continue;
          auto& cursor = cursors[leaf++]; cursor.dense_id = dense_id;
          cursor.cursor = source.genome_storage.begin(node.genome);
          if (!increase(metrics.leaf_cursor_initializations, 1, err) || !advance(cursor, source, err)) return false;
        }
        if (leaf != cursors.size())
          return fail(err, errc::invalid_graph, 0, "working Fitch leaf cursor count changed");
      }
      for (size_t leaf = 0; leaf < cursors.size(); ++leaf) {
        auto& cursor = cursors[leaf]; auto* masks = cells.data() + cursor.dense_id * size_t(width);
        if (!increase(metrics.leaf_lookups, tile, err)) return false;
        for (uint64_t site = 0; site < tile; ++site) {
          const auto position = sites[size_t(begin + site)];
          while (cursor.ready && cursor.lookahead.position < position)
            if (!advance(cursor, source, err)) return false;
          int32_t base = references[size_t(site)];
          if (cursor.ready && cursor.lookahead.position == position) {
            base = cursor.lookahead.base;
            if (!advance(cursor, source, err)) return false;
          }
          if (base < 0 || base > 3)
            return fail(err, errc::invalid_graph, order[cursor.dense_id], "working Fitch leaf base is not concrete");
          masks[size_t(site)] = uint8_t(1U << uint32_t(base));
        }
      }
      return true;
    }
    for (size_t dense_id = 0; dense_id < order.size(); ++dense_id) {
      const auto id = order[dense_id]; const auto& node = tree.node_at(id);
      if (node.kind != node_kind::leaf) continue;
      auto* masks = cells.data() + dense_id * size_t(width);
      if (!increase(metrics.leaf_lookups, tile, err)) return false;
      for (uint64_t site = 0; site < tile; ++site) {
        bool present{}; int32_t base{};
        if (!increase(metrics.leaf_point_lookups, 1, err) ||
            !source.genome_storage.lookup(node.genome, sites[size_t(begin + site)], present, base, err,
                                          &metrics.leaf_projection_genome)) return false;
        if (!present) base = references[size_t(site)];
        if (base < 0 || base > 3) return fail(err, errc::invalid_graph, id, "working Fitch leaf base is not concrete");
        masks[size_t(site)] = uint8_t(1U << uint32_t(base));
      }
    }
    return true;
  }

  bool score(const working_tree& tree, const graph& source, error& err) noexcept {
    ++metrics.dp_passes;
    for (uint64_t begin = 0; begin < metrics.active_sites;) {
      const auto remaining = metrics.active_sites - begin, tile = width < remaining ? width : remaining;
      if (!increase(metrics.tiles, 1, err)) return false;
      if (!project(tree, source, begin, tile, err)) return false;
      {
      timer internal{metrics.internal_dp_ns};
      for (size_t dense_id = order.size(); dense_id-- > 0;) {
        const auto id = order[dense_id]; const auto& node = tree.node_at(id);
        auto* masks = cells.data() + dense_id * size_t(width);
        if (!increase(metrics.node_site_cells, tile, err)) return false;
        if (node.kind == node_kind::leaf) continue;
        for (uint64_t i = 0; i < tile * 4; ++i) support[size_t(i)] = 0;
        for (auto edge = node.first_child; edge != spr_no_id; edge = tree.edge_at(edge).next) {
          const auto child = tree.edge_at(edge).child;
          const auto* child_masks = cells.data() + size_t(dense[size_t(child)] - 1) * size_t(width);
          if (!increase(metrics.edge_site_cells, tile, err)) return false;
          for (uint64_t site = 0; site < tile; ++site) {
            const auto mask = child_masks[size_t(site)]; auto* counts = support.data() + size_t(site * 4);
            counts[0] += uint64_t((mask & 1U) != 0); counts[1] += uint64_t((mask & 2U) != 0);
            counts[2] += uint64_t((mask & 4U) != 0); counts[3] += uint64_t((mask & 8U) != 0);
          }
        }
        for (uint64_t site = 0; site < tile; ++site) {
          const auto* counts = support.data() + size_t(site * 4);
          if (id == tree.root()) {
            bool present{}; int32_t base{};
            if (!source.genome_storage.lookup(node.genome, sites[size_t(begin + site)], present, base, err, &metrics.genome)) return false;
            if (!present) base = references[size_t(site)];
            if (base < 0 || base > 3) return fail(err, errc::invalid_graph, id, "working Fitch UA base is not concrete");
            const auto cost = node.child_count - counts[base];
            masks[size_t(site)] = uint8_t(1U << uint32_t(base));
            if (!increase(metrics.score, cost, err) || !increase(metrics.ua_score, cost, err)) return false;
          } else {
            uint64_t maximum{}; uint8_t mask{};
            for (unsigned base = 0; base < 4; ++base) if (counts[base] > maximum) maximum = counts[base];
            for (unsigned base = 0; base < 4; ++base) if (counts[base] == maximum) mask |= uint8_t(1U << base);
            if (!mask) return fail(err, errc::invalid_graph, id, "working Fitch subtree optimum mask is empty");
            masks[size_t(site)] = mask;
            if (!increase(metrics.score, node.child_count - maximum, err)) return false;
          }
        }
      }
      }
      begin += tile;
    }
    return true;
  }
};

}  // namespace

bool score_working_tree(const working_tree& tree, memory_budget& memory,
                        const fitch_options& algorithm, working_fitch_metrics& metrics,
                        error& err) noexcept {
  return score_working_tree(tree, memory, algorithm, working_fitch_leaf_access::point, metrics, err);
}

bool score_working_tree(const working_tree& tree, memory_budget& memory,
                        const fitch_options& algorithm, working_fitch_leaf_access access,
                        working_fitch_metrics& metrics, error& err) noexcept {
  metrics = {}; timer total{metrics.total_ns};
  // Add actual private leaf work to the legacy all-query work even on a partial
  // failed projection. Existing genome work uses saturating diagnostic counts.
  struct aggregate_leaf_work {
    working_fitch_metrics& metrics;
    ~aggregate_leaf_work() {
      auto add = [](uint64_t& target, uint64_t amount) noexcept {
        target = amount > __UINT64_MAX__ - target ? __UINT64_MAX__ : target + amount;
      };
      add(metrics.genome.branch_visits, metrics.leaf_projection_genome.branch_visits);
      add(metrics.genome.leaf_visits, metrics.leaf_projection_genome.leaf_visits);
      add(metrics.genome.shared_subtrees_skipped, metrics.leaf_projection_genome.shared_subtrees_skipped);
      add(metrics.genome.shared_entries_skipped, metrics.leaf_projection_genome.shared_entries_skipped);
    }
  } aggregate{metrics};
  const auto* source = tree.source();
  if (!tree.usable() || !source || !source->finalized || !source->memory || !tree.memory())
    return fail(err, errc::invalid_graph, 0, "working Fitch requires a usable retained working tree");
  if (&memory == source->memory || &memory == tree.memory())
    return fail(err, errc::invalid_graph, 0, "working Fitch scratch must be distinct from both input owners");
  if (!algorithm.tile_sites)
    return fail(err, errc::resource_limit, 0, "working Fitch needs a positive tile width");
  if (access != working_fitch_leaf_access::point && access != working_fitch_leaf_access::stream)
    return fail(err, errc::invalid_graph, 0, "working Fitch leaf access policy is invalid");
  uint64_t reference_end{};
  if (!checked_add(source->reference_sequence.offset, source->reference_sequence.size, reference_end) ||
      reference_end > source->strings.size() || source->root >= source->nodes.size())
    return fail(err, errc::invalid_graph, 0, "working Fitch frozen reference or UA bounds changed");
  workspace scratch{memory, metrics, access};
  { timer topology{metrics.topology_ns}; if (!scratch.topology(tree, *source, err)) return false; }
  { timer discovery{metrics.discovery_ns}; if (!scratch.discover(tree, *source, algorithm, err)) return false; }
  { timer score{metrics.score_ns}; if (!scratch.score(tree, *source, err)) return false; }
  err = {}; return true;
}

}  // namespace ogi_phylo
