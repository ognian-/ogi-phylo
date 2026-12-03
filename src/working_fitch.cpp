#include <ogi/magic/cstddef.hpp>
#include <ogi_phylo/working_fitch.hpp>
#include "working_fitch_internal.hpp"
#include "working_fitch_sparse_build_internal.hpp"
#include "ordinary_fitch_sparse_build_internal.hpp"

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
// Only a diagnostic upper bound saturates; scientific sizes/work fail on overflow.
uint64_t payload_bound(uint64_t total,uint64_t count,uint64_t bytes) noexcept {
  uint64_t amount{};
  return checked_mul(count,bytes,amount) && checked_add(total,amount,total)?total:__UINT64_MAX__;
}
struct combined_cell { uint8_t mask; uint64_t cost; };
combined_cell combine_children(const uint64_t* counts,uint64_t children,int32_t fixed=-1) noexcept {
  if (fixed>=0) return {uint8_t(1U<<uint32_t(fixed)),children-counts[fixed]};
  uint64_t maximum{}; uint8_t mask{};
  for (unsigned base=0;base<4;++base) if (counts[base]>maximum) maximum=counts[base];
  for (unsigned base=0;base<4;++base) if (counts[base]==maximum) mask|=uint8_t(1U<<base);
  return {mask,children-maximum};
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
  const buffer<uint64_t>* borrowed_dense{};
  const buffer<uint64_t>* borrowed_order{};
  const buffer<int32_t>* borrowed_sites{};
  bool cursors_initialized{};

  workspace(memory_budget& budget, working_fitch_metrics& observed,
            working_fitch_leaf_access selected) noexcept
      : memory{budget}, metrics{observed}, access{selected}, dense{budget, true}, order{budget, true},
        seen_edges{budget, true}, bitmap{budget, true}, cells{budget, true},
        references{budget, true}, sites{budget, true}, support{budget, true}, cursors{budget, true} {}

  // Diagnostic only: safe even on a failed partial reserve, and never changes
  // the original failure. Unlike observe(), overflow saturates this bound.
  uint64_t payload_bytes() const noexcept {
    auto bytes=payload_bound(0,dense.capacity(),sizeof(uint64_t));
    bytes=payload_bound(bytes,order.capacity(),sizeof(uint64_t));
    bytes=payload_bound(bytes,seen_edges.capacity(),sizeof(uint8_t));
    bytes=payload_bound(bytes,bitmap.capacity(),sizeof(uint8_t));
    bytes=payload_bound(bytes,cells.capacity(),sizeof(uint8_t));
    bytes=payload_bound(bytes,references.capacity(),sizeof(uint8_t));
    bytes=payload_bound(bytes,sites.capacity(),sizeof(int32_t));
    bytes=payload_bound(bytes,support.capacity(),sizeof(uint64_t));
    return payload_bound(bytes,cursors.capacity(),sizeof(leaf_cursor));
  }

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

  bool topology(const working_tree& tree, const graph& source, error& err,ogi::stop_token cancellation={}) noexcept {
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
      if(cancellation.stop_requested())return fail(err,errc::unsupported,head,"working Fitch topology cancelled");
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
                const fitch_options& algorithm, error& err,bool allocate_tiles=true,ogi::stop_token cancellation={}) noexcept {
    const auto reference_size = source.reference_sequence.size;
    const auto bitmap_size = reference_size / 8 + uint64_t(reference_size % 8 != 0);
    if (bitmap_size > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "working Fitch site bitmap overflow");
    auto prepared = bitmap.resize(size_t(bitmap_size), err);
    if (!observe(err) || !prepared) return false;
    for (size_t i = 0; i < order.size(); ++i) {
      if(cancellation.stop_requested())return fail(err,errc::unsupported,i,"working Fitch coordinate discovery cancelled");
      const auto id = order[i]; const auto& node = tree.node_at(id);
      if (id != tree.root() && node.kind != node_kind::leaf) continue;
      genome_difference_cursor cursor{};
      if (!source.genome_storage.begin_difference(node.genome, {}, cursor, err)) return false;
      genome_difference entry{};
      while (source.genome_storage.next_difference(cursor, entry, &metrics.genome)) {
        if(cancellation.stop_requested())return fail(err,errc::unsupported,i,"working Fitch sparse coordinate discovery cancelled");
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
    return !allocate_tiles||prepare_tiles(err);
  }

  bool prepare_tiles(error& err) noexcept {
    uint64_t cell_count{}, support_count{};
    if (!checked_mul(metrics.nodes, width, cell_count) || cell_count > __SIZE_MAX__ ||
        !checked_mul(width, 4, support_count) || support_count > __SIZE_MAX__ || width > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "working Fitch tiled workspace overflow");
    auto prepared = cells.resize(size_t(cell_count), err) && support.resize(size_t(support_count), err) &&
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
    const auto& order=borrowed_order?*borrowed_order:this->order;
    const auto& sites=borrowed_sites?*borrowed_sites:this->sites;
    timer projection{metrics.leaf_projection_ns};
    for (uint64_t site = 0; site < tile; ++site)
      references[size_t(site)] = uint8_t(reference_base(source, sites[size_t(begin + site)]));
    if (access == working_fitch_leaf_access::stream) {
      if (!cursors_initialized) {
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
        cursors_initialized=true;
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

  template<bool indexed=false>
  bool score(const working_tree& tree, const graph& source, error& err,
             buffer<uint8_t>* mask_cache=nullptr,buffer<uint64_t>* costs=nullptr,
             const buffer<uint64_t>* support_rows=nullptr,buffer<uint64_t>* support_cache=nullptr,
             working_fitch_index_metrics* cache_metrics=nullptr,uint64_t begin=0,
             uint64_t end=__UINT64_MAX__,ogi::stop_token cancellation={},
             buffer<working_fitch_detail::sparse_entry>* sparse_capture=nullptr,
             working_fitch_detail::sparse_support* direct_capture=nullptr) noexcept {
    const auto& order=borrowed_order?*borrowed_order:this->order;
    const auto& dense=borrowed_dense?*borrowed_dense:this->dense;
    const auto& sites=borrowed_sites?*borrowed_sites:this->sites;
    if(end>metrics.active_sites)end=metrics.active_sites;
    [[maybe_unused]] const bool complete_indexed_range=!borrowed_order&&begin==0&&end==metrics.active_sites;
    ++metrics.dp_passes;
    for (; begin < end;) {
      if(cancellation.stop_requested())return fail(err,errc::unsupported,begin,"working Fitch preparation cancelled at a site boundary");
      const auto remaining = end - begin, tile = width < remaining ? width : remaining;
      if (!increase(metrics.tiles, 1, err)) return false;
      if (!project(tree, source, begin, tile, err)) return false;
      {
      timer internal{metrics.internal_dp_ns};
      for (size_t dense_id = order.size(); dense_id-- > 0;) {
        const auto id = order[dense_id]; const auto& node = tree.node_at(id);
        auto* masks = cells.data() + dense_id * size_t(width);
        if (!increase(metrics.node_site_cells, tile, err)) return false;
        const auto remember=[&]() noexcept {
          if constexpr (indexed) if(mask_cache) {
            ogi::magic::memcpy(mask_cache->data()+dense_id*size_t(metrics.active_sites)+size_t(begin),masks,size_t(tile));
            memory.note_copy(tile);
          }
        };
        if (node.kind == node_kind::leaf) {
          if(sparse_capture||direct_capture)for(uint64_t site=0;site<tile;++site){const uint64_t counts[4]{};
            const auto reference=uint8_t(1U<<references[size_t(site)]);
            const bool captured=direct_capture?working_fitch_detail::capture_sparse_direct(*direct_capture,dense_id,begin+site,
                counts,0,masks[size_t(site)],0,reference,true,memory,err):
              working_fitch_detail::capture_sparse(*sparse_capture,dense_id,begin+site,counts,0,
                masks[size_t(site)],0,reference,true,memory,err);
            if(!captured||
               !increase(cache_metrics->sparse_capture_cells,1,err))return false;}
          remember();continue;
        }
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
        if constexpr(indexed) if(support_rows)for(size_t slot=0;slot<support_rows->size();++slot)
          if((*support_rows)[slot]==dense_id){
            const auto bytes=size_t(tile)*4*sizeof(uint64_t);
            ogi::magic::memcpy(support_cache->data()+(slot*size_t(metrics.active_sites)+size_t(begin))*4,support.data(),bytes);
            memory.note_copy(bytes);
            if(!increase(cache_metrics->support_cache_build_cells,tile,err))return false;
            break;
          }
        for (uint64_t site = 0; site < tile; ++site) {
          const auto* counts = support.data() + size_t(site * 4);
          if (id == tree.root()) {
            bool present{}; int32_t base{};
            if (!source.genome_storage.lookup(node.genome, sites[size_t(begin + site)], present, base, err, &metrics.genome)) return false;
            if (!present) base = references[size_t(site)];
            if (base < 0 || base > 3) return fail(err, errc::invalid_graph, id, "working Fitch UA base is not concrete");
            const auto cell=combine_children(counts,node.child_count,base);
            masks[size_t(site)]=cell.mask;
            if (!increase(metrics.score,cell.cost,err) || !increase(metrics.ua_score,cell.cost,err)) return false;
            // The numerical objective is complete before any final capture
            // allocation/store. Preserve that fact on a later failure.
            if constexpr(indexed) if(cache_metrics&&complete_indexed_range&&dense_id==0&&begin+site+1==end)
              cache_metrics->serial_baseline_objective=true;
            if constexpr (indexed) if (!increase((*costs)[dense_id],cell.cost,err)) return false;
            if(sparse_capture||direct_capture){const auto reference=uint8_t(1U<<references[size_t(site)]);
              const bool captured=direct_capture?working_fitch_detail::capture_sparse_direct(*direct_capture,dense_id,begin+site,
                  counts,node.child_count,cell.mask,cell.cost,reference,false,memory,err):
                working_fitch_detail::capture_sparse(*sparse_capture,dense_id,begin+site,counts,
                  node.child_count,cell.mask,cell.cost,reference,false,memory,err);
              if(!captured||!increase(cache_metrics->sparse_capture_cells,1,err))return false;}
          } else {
            const auto cell=combine_children(counts,node.child_count);
            if (!cell.mask) return fail(err, errc::invalid_graph, id, "working Fitch subtree optimum mask is empty");
            masks[size_t(site)]=cell.mask;
            if (!increase(metrics.score,cell.cost,err)) return false;
            if constexpr (indexed) if (!increase((*costs)[dense_id],cell.cost,err)) return false;
            if(sparse_capture||direct_capture){const auto reference=uint8_t(1U<<references[size_t(site)]);
              const bool captured=direct_capture?working_fitch_detail::capture_sparse_direct(*direct_capture,dense_id,begin+site,
                  counts,node.child_count,cell.mask,cell.cost,reference,false,memory,err):
                working_fitch_detail::capture_sparse(*sparse_capture,dense_id,begin+site,counts,
                  node.child_count,cell.mask,cell.cost,reference,false,memory,err);
              if(!captured||!increase(cache_metrics->sparse_capture_cells,1,err))return false;}
          }
        }
        remember();
      }
      }
      begin += tile;
    }
    if constexpr(indexed) if(cache_metrics&&complete_indexed_range)cache_metrics->serial_baseline_objective=true;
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

namespace working_fitch_detail {
void* scan_index::event_leaf_reuse::acquire(void* context,size_t bytes) noexcept {
  auto& self=*static_cast<event_leaf_reuse*>(context);
  return self.memory_.allocate(bytes,self.allocation_error_);
}
void scan_index::event_leaf_reuse::deallocate(void* context,void* data) noexcept {
  static_cast<event_leaf_reuse*>(context)->memory_.deallocate(data);
}
bool scan_index::event_leaf_reuse::take(error& err,ogi::stop_token stop) noexcept {
  if(stop.stop_requested())return fail(err,errc::unsupported,work_,"zero-rebase leaf metadata cancelled");
  if(work_>=limit_)return fail(err,errc::resource_limit,work_,"zero-rebase leaf metadata work limit reached");
  ++work_;return true;
}
uint64_t scan_index::event_leaf_reuse::payload_bytes() const noexcept {
  const auto allocated=ogi::owned_object_array<leaf>::allocation_bytes(leaves_.capacity());
  uint64_t bytes=allocated?uint64_t(*allocated):__UINT64_MAX__;
  bytes=payload_bound(bytes,by_slot_.capacity(),sizeof(uint64_t));
  bytes=payload_bound(bytes,sites_.capacity(),sizeof(int32_t));
  bytes=payload_bound(bytes,references_.capacity(),sizeof(uint8_t));
  for(size_t i=0;i<leaves_.size();++i)bytes=payload_bound(bytes,leaves_[i].cells.capacity(),sizeof(sparse_cell));
  return bytes;
}
bool scan_index::detach_event_leaves(const working_tree& tree,event_leaf_reuse& saved,
    uint64_t max_work,uint64_t& work,error& err,ogi::stop_token stop) noexcept {
  work=0;err={};
  if(saved.attempted_){release();return fail(err,errc::invalid_graph,0,"zero-rebase leaf owner is single-use");}
  saved.attempted_=true;saved.work_=0;saved.limit_=max_work;
  struct account {uint64_t& out;event_leaf_reuse& saved;~account(){out=saved.work_;}} accounting{work,saved};
  const bool done=[&]() noexcept {
    if(&saved.memory_!=&memory_||!ready_||preparing_||tree_!=&tree||!source_||tree.source()!=source_||
        !tree.usable()||tree.trial_pending()||!source_->finalized||!source_->memory||!tree.memory()||
        &memory_==source_->memory||&memory_==tree.memory()||!leaf_allele_counts_ready_||
        !sparse_.initialized()||sparse_.site_count()!=sites_.size()||order_.size()!=tree.live_node_count()||
        dense_.size()!=tree.node_slots()||order_.size()>sparse_.row_capacity()||!physical_leaves_)
      return fail(err,errc::invalid_graph,0,"zero-rebase leaf detach needs the current complete event index and same SCORE");
    ready_=false; // All borrows have ended; no partial capture remains queryable.
    if(tree.root()>=tree.node_slots()||order_.empty()||order_[0]!=tree.root())
      return fail(err,errc::invalid_graph,0,"zero-rebase leaf detach root differs");
    const auto boundary=tree.boundary();
    if(boundary.storage!=&source_->genome_storage||tree.node_at(tree.root()).genome.id!=boundary.genome.id||
        tree.node_at(tree.root()).genome.count!=boundary.genome.count||
        source_->reference_sequence.offset>source_->strings.size()||
        source_->reference_sequence.size>source_->strings.size()-source_->reference_sequence.offset)
      return fail(err,errc::invalid_graph,0,"zero-rebase fixed boundary or reference differs");
    if(physical_leaves_>__SIZE_MAX__||dense_.size()>__SIZE_MAX__/sizeof(uint64_t)||
        !ogi::owned_object_array<event_leaf_reuse::leaf>::allocation_bytes(size_t(physical_leaves_)))
      return fail(err,errc::overflow,physical_leaves_,"zero-rebase leaf metadata extent overflows");
    if(!saved.take(err,stop)||!saved.by_slot_.reserve(dense_.size(),err))return false;
    for(size_t i=0;i<dense_.size();++i){
      if(!saved.take(err,stop)||!saved.by_slot_.push(uint64_t{0},err))return false;
      memory_.note_copy(sizeof(uint64_t));
    }
    saved.allocation_error_={};
    const auto allocated=saved.leaves_.try_allocate(size_t(physical_leaves_),
      {&saved,event_leaf_reuse::acquire,event_leaf_reuse::deallocate});
    if(!allocated){
      if(saved.allocation_error_.code!=errc::none){err=saved.allocation_error_;return false;}
      return fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::resource_limit,
        physical_leaves_,"zero-rebase leaf owner allocation failed");
    }
    for(size_t row=0;row<order_.size();++row){
      if(!saved.take(err,stop))return false;
      const auto id=order_[row];
      if(id>=dense_.size()||dense_[size_t(id)]!=row+1||!tree.node_at(id).active)
        return fail(err,errc::invalid_graph,id,"zero-rebase leaf capture row map differs");
      const auto& node=tree.node_at(id);const auto* value=sparse_.row_at(row);
      if(!value||value->degree!=node.child_count||value->leaf!=(node.kind==node_kind::leaf))
        return fail(err,errc::invalid_graph,id,"zero-rebase leaf capture row kind differs");
      if(!value->leaf)continue;
      if(saved.by_slot_[size_t(id)]||node.source_node>=source_->nodes.size()||
          source_->nodes[node.source_node].kind!=node_kind::leaf||saved.leaves_.size()>=physical_leaves_)
        return fail(err,errc::invalid_graph,id,"zero-rebase leaf capture identity is not unique and concrete");
      if(!saved.take(err,stop))return false;
      const auto placed=saved.leaves_.try_emplace_back(memory_);
      if(!placed)return fail(err,errc::invalid_graph,id,"zero-rebase leaf capture exceeded admitted objects");
      auto& leaf=saved.leaves_[saved.leaves_.size()-1];
      leaf.work=id;leaf.source_node=node.source_node;leaf.genome=node.genome;
      leaf.source_genome=source_->nodes[node.source_node].genome;
      saved.by_slot_[size_t(id)]=saved.leaves_.size();
      memory_.note_copy(3*sizeof(uint64_t)+2*sizeof(genome_handle));
      if(!sparse_.detach_leaf_cells(row,leaf.cells,leaf.append_site,err))return false;
    }
    if(saved.leaves_.size()!=physical_leaves_||!saved.take(err,stop))
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"zero-rebase leaf capture omitted a physical leaf");
    saved.issuer_=this;saved.tree_=&tree;saved.source_=source_;saved.source_memory_=source_->memory;
    saved.work_memory_=tree.memory();
    saved.source_nodes_=source_->nodes.size();saved.source_root_=source_->root;
    saved.reference_offset_=source_->reference_sequence.offset;saved.reference_size_=source_->reference_sequence.size;
    saved.root_=tree.root();saved.boundary_=boundary.genome;
    if(!sparse_.detach_reference_masks(saved.references_,err))return false;
    saved.sites_=ogi::move(sites_);
    memory_.note_copy(5*sizeof(void*)+5*sizeof(uint64_t)+sizeof(genome_handle)+sizeof(buffer<int32_t>));
    return true;
  }();
  release();
  if(!done)return false;
  if(!epoch_)return fail(err,errc::overflow,0,"zero-rebase leaf release exhausted the index epoch");
  saved.released_epoch_=epoch_;saved.captured_=true;err={};return true;
}
void scan_index::release() noexcept {
  if(epoch_)++epoch_; // unsigned wrap to zero permanently exhausts this owner
  ready_=preparing_=false;released_=true; tree_=nullptr; source_=nullptr; score_=ua_score_=0;
  preparation_work_={};preparation_algorithm_={};preparation_started_=0;
  dense_=buffer<uint64_t>{memory_,true}; order_=buffer<uint64_t>{memory_,true};
  parents_=buffer<uint64_t>{memory_,true}; costs_=buffer<uint64_t>{memory_,true};
  sites_=buffer<int32_t>{memory_,true}; masks_=buffer<uint8_t>{memory_,true};
  support_rows_=buffer<uint64_t>{memory_,true};support_cache_=buffer<uint64_t>{memory_,true};
  leaf_allele_counts_=buffer<uint64_t>{memory_,true};leaf_allele_counts_ready_=false;
  leaf_cores_=buffer<leaf_interval>{memory_,true};allele_hulls_=buffer<leaf_interval>{memory_,true};physical_leaves_=0;
  subtree_shapes_=buffer<subtree_shape>{memory_,true};
  leaf_posting_offsets_=buffer<uint64_t>{memory_,true};leaf_posting_ranks_=buffer<uint64_t>{memory_,true};
  region_site_offsets_=buffer<uint64_t>{memory_,true};region_mask_sites_=buffer<uint64_t>{memory_,true};
  sparse_.reset();
  sparse_payload_=sparse_records_=0;
}
bool scan_index::narrow_growth_plan(uint64_t remaining,error& err) noexcept {
  if(!released_||ready_||preparing_||tree_||source_||
      remaining>growth_remaining_||remaining>growth_rows_)
    return fail(err,errc::invalid_graph,remaining,"scan Fitch growth hint needs a released index and cannot increase");
  growth_remaining_=remaining;err={};return true;
}
uint64_t scan_index::retained_payload_bytes() const noexcept {
  auto bytes=payload_bound(masks_.capacity(),sites_.capacity(),sizeof(int32_t));
  const uint64_t counts[]{dense_.capacity(),order_.capacity(),parents_.capacity(),costs_.capacity(),
    support_rows_.capacity(),support_cache_.capacity(),leaf_allele_counts_.capacity(),
    leaf_posting_offsets_.capacity(),leaf_posting_ranks_.capacity(),region_site_offsets_.capacity(),region_mask_sites_.capacity()};
  for (const auto count:counts) bytes=payload_bound(bytes,count,sizeof(uint64_t));
  bytes=payload_bound(bytes,leaf_cores_.capacity(),sizeof(leaf_interval));
  bytes=payload_bound(bytes,allele_hulls_.capacity(),sizeof(leaf_interval));
  bytes=payload_bound(bytes,subtree_shapes_.capacity(),sizeof(subtree_shape));
  bytes=payload_bound(bytes,sparse_payload_,1);
  return bytes;
}
bool scan_index::bind_lane(const working_tree& tree,memory_budget& scratch,query_lane& out,error& err) const noexcept {
  out.scratch_.cohort.region_failed=true;
  out.scratch_.cohort.response_failed=true;
  if (!ready_ || !tree_ || !source_ || !tree_->usable() || tree_->trial_pending() ||
      !tree.usable() || tree.trial_pending() || tree.source()!=source_ || tree_->source()!=source_ ||
      !source_->finalized || &scratch==tree.memory() || &scratch==source_->memory || !scratch.limit())
    return fail(err,errc::invalid_graph,0,"scan Fitch lane needs a restored baseline and private SCORE");
  // Exact restored topology, including inactive history, is the binding.
  // Forked WORK can borrow a DAG or a proper-clade boundary from that SOURCE.
  if (tree.node_slots()!=tree_->node_slots() || tree.edge_slots()!=tree_->edge_slots() ||
      tree.live_node_count()!=order_.size() || tree.live_edge_count()+1!=order_.size() || tree.root()!=tree_->root())
    return fail(err,errc::invalid_graph,0,"scan Fitch lane is not the same fresh runtime-ID baseline");
  const auto left=tree.boundary(),right=tree_->boundary();
  if (left.storage!=right.storage || left.genome.id!=right.genome.id || left.genome.count!=right.genome.count)
    return fail(err,errc::invalid_graph,0,"scan Fitch lane fixed boundary differs");
  // The optimizer's joined lanes borrow MAIN itself. Exact pointer identity
  // needs no fork-table comparison; actual promotion advances its epoch.
  if(&tree!=tree_)for (uint64_t id=0;id<tree.node_slots();++id) {
    const auto& a=tree.node_at(id); const auto& b=tree_->node_at(id);
    if (a.active!=b.active || a.source_node!=b.source_node ||
        a.parent_edge!=b.parent_edge || a.first_child!=b.first_child || a.last_child!=b.last_child ||
        a.child_count!=b.child_count || a.genome.id!=b.genome.id || a.genome.count!=b.genome.count || a.kind!=b.kind)
      return fail(err,errc::invalid_graph,id,"scan Fitch lane node differs from prepared baseline");
  }
  if(&tree!=tree_)for (uint64_t id=0;id<tree.edge_slots();++id) {
    const auto& a=tree.edge_at(id); const auto& b=tree_->edge_at(id);
    if (a.active!=b.active || a.parent!=b.parent || a.child!=b.child || a.previous!=b.previous ||
        a.next!=b.next || ogi::magic::memcmp(&a.weight,&b.weight,sizeof(a.weight)))
      return fail(err,errc::invalid_graph,id,"scan Fitch lane edge differs from prepared baseline");
  }
  if(out.memory_==&scratch){out.scratch_.cohort.retire();out.index_=this;out.tree_=&tree;out.epoch_=epoch_;}
  else{const auto paid=out.scratch_.numeric_budget;query_lane result{*this,tree,scratch};
    result.scratch_.numeric_budget=paid;out=ogi::move(result);}
  err={}; return true;
}
void scan_index::observe_preparation(working_fitch_index_metrics& out,uint64_t concurrent_payload) const noexcept {
  const auto& build=preparation_work_;
  out.active_nodes=build.nodes;out.active_sites=build.active_sites;
  out.baseline_node_site_cells=build.node_site_cells;out.baseline_edge_site_cells=build.edge_site_cells;
  out.baseline_topology_ns=build.topology_ns;out.baseline_discovery_ns=build.discovery_ns;
  out.baseline_dp_lane_ns=build.score_ns;
  out.mask_bytes=masks_.capacity();
  auto bytes=payload_bound(build.workspace_bytes,out.mask_bytes,1);
  bytes=payload_bound(bytes,costs_.capacity(),sizeof(uint64_t));
  bytes=payload_bound(bytes,parents_.capacity(),sizeof(uint64_t));
  out.support_cache_rows=support_rows_.size();
  out.support_cache_bytes=payload_bound(0,support_rows_.capacity(),sizeof(uint64_t));
  out.support_cache_bytes=payload_bound(out.support_cache_bytes,support_cache_.capacity(),sizeof(uint64_t));
  const auto previous_workspace=out.workspace_bytes;
  out.workspace_bytes=payload_bound(bytes,out.support_cache_bytes,1);
  out.sparse_prepared=sparse_.row_capacity()!=0;
  // This runs once at preparation exit, including a failed capture prefix.
  out.sparse_bytes=sparse_.payload_bytes();out.sparse_records=0;
  for(size_t row=0;row<sparse_.row_capacity();++row)
    out.sparse_records=payload_bound(out.sparse_records,sparse_.row_at(row)->cells.size(),1);
  out.workspace_bytes=payload_bound(out.workspace_bytes,out.sparse_bytes,1);
  out.workspace_bytes=payload_bound(out.workspace_bytes,leaf_allele_counts_.capacity(),sizeof(uint64_t));
  out.workspace_bytes=payload_bound(out.workspace_bytes,leaf_cores_.capacity(),sizeof(leaf_interval));
  out.workspace_bytes=payload_bound(out.workspace_bytes,allele_hulls_.capacity(),sizeof(leaf_interval));
  out.workspace_bytes=payload_bound(out.workspace_bytes,subtree_shapes_.capacity(),sizeof(subtree_shape));
  out.workspace_bytes=payload_bound(out.workspace_bytes,leaf_posting_offsets_.capacity(),sizeof(uint64_t));
  out.workspace_bytes=payload_bound(out.workspace_bytes,leaf_posting_ranks_.capacity(),sizeof(uint64_t));
  out.workspace_bytes=payload_bound(out.workspace_bytes,region_site_offsets_.capacity(),sizeof(uint64_t));
  out.workspace_bytes=payload_bound(out.workspace_bytes,region_mask_sites_.capacity(),sizeof(uint64_t));
  // Combine CURRENT external leases with this phase, then take the maximum.
  // Adding them to an already-combined historical peak would count cells twice
  // after they have moved from the saved owner into this sparse index.
  out.workspace_bytes=payload_bound(out.workspace_bytes,concurrent_payload,1);
  if(previous_workspace>out.workspace_bytes)out.workspace_bytes=previous_workspace;
}
void scan_index::refresh_sparse_metrics() noexcept {
  sparse_payload_=sparse_.payload_bytes();sparse_records_=0;
  for(size_t row=0;row<sparse_.row_capacity();++row)
    sparse_records_=payload_bound(sparse_records_,sparse_.row_at(row)->cells.size(),1);
}
bool scan_index::initialize_leaf_allele_counts(const working_tree& tree,working_fitch_index_metrics& observed,
    error& err,ogi::stop_token stop,uint64_t concurrent_payload) noexcept {
  leaf_allele_counts_ready_=false;
  if(!sparse_.initialized()||sparse_.site_count()!=sites_.size()||order_.size()>sparse_.row_capacity()||
      tree.node_slots()!=dense_.size()||!leaf_allele_counts_.empty()||!leaf_cores_.empty()||!allele_hulls_.empty()||!subtree_shapes_.empty()||
      !leaf_posting_offsets_.empty()||!leaf_posting_ranks_.empty()||!region_site_offsets_.empty()||!region_mask_sites_.empty())
    return fail(err,errc::invalid_graph,0,"private-leaf counts need the completed fresh sparse baseline");
  const auto stopped=[&](uint64_t at) noexcept {
    return !stop.stop_requested()||fail(err,errc::unsupported,at,"private-leaf count preparation cancelled");
  };
  const auto base=[](uint8_t mask) noexcept {
    unsigned result{};while(result<4&&mask!=uint8_t(1U<<result))++result;return result;
  };
  buffer<uint64_t> leaf_rows{memory_,true},posting_next{memory_,true};
  struct posting_account {
    const scan_index& owner;working_fitch_index_metrics& out;
    const buffer<uint64_t>& rows;const buffer<uint64_t>& next;
    uint64_t concurrent;bool enabled;
    ~posting_account(){if(enabled){
      auto bytes=payload_bound(concurrent,rows.capacity(),sizeof(uint64_t));
      owner.observe_preparation(out,payload_bound(bytes,next.capacity(),sizeof(uint64_t)));
    }}
  } posting_accounting{*this,observed,leaf_rows,posting_next,concurrent_payload,wide_regions_};
  uint64_t leaves{},extent{};
  if(dense_.capacity()>__SIZE_MAX__/sizeof(leaf_interval))
    return fail(err,errc::overflow,0,"private-clade core plan overflows");
  if(!leaf_cores_.reserve(dense_.capacity(),err)||!leaf_cores_.resize(dense_.size(),err))return false;
  if(wide_regions_){
    uint64_t bytes{};
    if(!checked_mul(dense_.size(),sizeof(subtree_shape),bytes)||bytes>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"wide-region shape extent overflows");
    if(!subtree_shapes_.resize(dense_.size(),err))return false;
    memory_.note_copy(bytes);
  }
  for(size_t row=0;row<order_.size();++row){
    if(!stopped(row))return false;
    const auto id=order_[row];
    if(id>=leaf_cores_.size()||dense_[size_t(id)]!=row+1)
      return fail(err,errc::invalid_graph,id,"private-clade core row identity differs");
    const auto* value=sparse_.row_at(row);const auto& node=tree.node_at(order_[row]);
    if(!value||value->leaf!=(node.kind==node_kind::leaf)||(value->leaf&&value->degree))
      return fail(err,errc::invalid_graph,row,"private-leaf row kind or degree differs");
    leaf_cores_[size_t(id)]={spr_no_id,spr_no_id};memory_.note_copy(sizeof(leaf_interval));
    if(value->leaf&&!checked_add(leaves,1,leaves))return fail(err,errc::overflow,row,"private-leaf count overflows");
  }
  if(!checked_mul(sites_.size(),4,extent)||extent>__SIZE_MAX__/sizeof(uint64_t)||
      extent>__SIZE_MAX__/sizeof(leaf_interval))
    return fail(err,errc::overflow,0,"private-leaf count extent overflows");
  if(wide_regions_){
    uint64_t bytes{};
    if(!checked_mul(leaves,sizeof(uint64_t),bytes)||bytes>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"wide leaf-rank inverse extent overflows");
    if(!leaf_rows.resize(size_t(leaves),err))return false;
    memory_.note_copy(bytes);
  }
  if(!leaf_allele_counts_.resize(size_t(extent),err)||!allele_hulls_.resize(size_t(extent),err))return false;
  for(size_t site=0;site<sites_.size();++site){
    if(!stopped(site))return false;
    const auto reference=base(sparse_.reference(site));
    if(reference==4)return fail(err,errc::invalid_graph,site,"private-leaf reference is not concrete");
    leaf_allele_counts_[site*4+reference]=leaves;memory_.note_copy(sizeof(uint64_t));
    // Reference remains a broad cheap hull; ON-only postings refine it by
    // complement without storing dense reference leaf ranks.
    allele_hulls_[site*4+reference]={0,leaves};memory_.note_copy(sizeof(leaf_interval));
  }
  // The event baseline already consumed each actual leaf genome through its
  // checked EOF/count gate. Its sparse leaf cells are the complete nondefault
  // stream, so reference complements require no dense leaf-by-site scan.
  const auto capture_leaf=[&](size_t row,uint64_t rank) noexcept {
    const auto* value=sparse_.row_at(row);
    if(value->cells.size()>tree.node_at(order_[row]).genome.count)
      return fail(err,errc::invalid_graph,row,"private-leaf sparse events exceed their checked genome stream");
    uint64_t previous=spr_no_id;
    for(const auto& cell:value->cells){
      if(!stopped(cell.site))return false;
      if(cell.site>=sites_.size()||(previous!=spr_no_id&&cell.site<=previous)||cell.cost)
        return fail(err,errc::invalid_graph,cell.site,"private-leaf event coordinates or cost differ");
      previous=cell.site;const auto allele=base(cell.mask),reference=base(sparse_.reference(size_t(cell.site)));
      if(allele==4||reference==4)return fail(err,errc::invalid_graph,cell.site,"private-leaf event is not concrete");
      for(const auto count:cell.counts)if(count)
        return fail(err,errc::invalid_graph,cell.site,"private-leaf event has internal child support");
      if(allele==reference)continue;
      auto& old=leaf_allele_counts_[size_t(cell.site)*4+reference];
      auto& next=leaf_allele_counts_[size_t(cell.site)*4+allele];
      if(!old)return fail(err,errc::invalid_graph,cell.site,"private-leaf reference complement underflows");
      uint64_t added{};if(!checked_add(next,1,added))return fail(err,errc::overflow,cell.site,"private-leaf allele count overflows");
      auto& hull=allele_hulls_[size_t(cell.site)*4+allele];
      if(!next){hull={rank,rank+1};memory_.note_copy(sizeof(leaf_interval));}
      else{hull.last=rank+1;memory_.note_copy(sizeof(uint64_t));}
      --old;next=added;memory_.note_copy(2*sizeof(uint64_t));
    }
    return true;
  };
  // ORDER is only parent-before-child and need not be DFS. Walk actual current
  // adjacency to assign immutable leaf ranks and exact subtree intervals.
  const auto child=[&](uint64_t edge,uint64_t parent,uint64_t& id) noexcept {
    if(edge>=tree.edge_slots())return fail(err,errc::invalid_graph,edge,"private-clade DFS edge is absent");
    const auto& link=tree.edge_at(edge);
    if(!link.active||link.parent!=parent||link.child>=dense_.size()||!dense_[size_t(link.child)])
      return fail(err,errc::invalid_graph,edge,"private-clade DFS edge identity differs");
    if(!tree.node_at(link.child).active||tree.node_at(link.child).parent_edge!=edge)
      return fail(err,errc::invalid_graph,edge,"private-clade DFS child association differs");
    id=link.child;return true;
  };
  auto current=tree.root();uint64_t rank{},entered{},finished{};bool entering=true;
  for(;;){
    if(!stopped(current))return false;
    if(current>=dense_.size()||!dense_[size_t(current)])
      return fail(err,errc::invalid_graph,current,"private-clade DFS node is absent");
    auto& core=leaf_cores_[size_t(current)];const auto& node=tree.node_at(current);
    if(entering){
      if(!node.active||core.first!=spr_no_id||entered>=order_.size())
        return fail(err,errc::invalid_graph,current,"private-clade DFS revisits a node");
      ++entered;core={rank,spr_no_id};memory_.note_copy(sizeof(leaf_interval));
      if(wide_regions_){subtree_shapes_[size_t(current)]={1,0};memory_.note_copy(sizeof(subtree_shape));}
      if(node.kind==node_kind::leaf){
        if(rank>=leaves)return fail(err,errc::invalid_graph,current,"private-clade DFS has excess leaves");
        const auto row=size_t(dense_[size_t(current)]-1);
        if(!capture_leaf(row,rank))return false;
        if(wide_regions_){leaf_rows[size_t(rank)]=row;memory_.note_copy(sizeof(uint64_t));}
        ++rank;
      }else if(node.first_child!=spr_no_id){
        if(!child(node.first_child,current,current))return false;
        entering=true;continue;
      }
    }
    if(core.last!=spr_no_id||finished>=order_.size())
      return fail(err,errc::invalid_graph,current,"private-clade DFS completion repeats");
    ++finished;core.last=rank;memory_.note_copy(sizeof(uint64_t));
    if(current==tree.root())break;
    const auto incoming=node.parent_edge;
    if(incoming>=tree.edge_slots())return fail(err,errc::invalid_graph,current,"private-clade DFS parent edge is absent");
    const auto& link=tree.edge_at(incoming);
    if(!link.active||link.child!=current||link.parent>=dense_.size()||!dense_[size_t(link.parent)])
      return fail(err,errc::invalid_graph,current,"private-clade DFS parent identity differs");
    if(wide_regions_){
      const auto completed=subtree_shapes_[size_t(current)];auto& parent=subtree_shapes_[size_t(link.parent)];
      uint64_t nodes{},height{};
      if(!completed.nodes||!parent.nodes)
        return fail(err,errc::invalid_graph,current,"wide-region postorder shape is absent");
      if(!checked_add(parent.nodes,completed.nodes,nodes)||!checked_add(completed.height,1,height))
        return fail(err,errc::overflow,current,"wide-region postorder shape overflows");
      if(nodes>order_.size()||height>=order_.size())
        return fail(err,errc::invalid_graph,current,"wide-region postorder shape exceeds its tree");
      parent.nodes=nodes;memory_.note_copy(sizeof(uint64_t));
      if(height>parent.height){parent.height=height;memory_.note_copy(sizeof(uint64_t));}
      if(!increase(observed.parent_dependency_visits,1,err))return false;
    }
    if(link.next!=spr_no_id){
      if(!child(link.next,link.parent,current))return false;
      entering=true;
    }else{current=link.parent;entering=false;}
  }
  if(rank!=leaves||entered!=order_.size()||finished!=order_.size())
    return fail(err,errc::invalid_graph,rank,"private-clade DFS does not cover the physical leaves/tree");
  if(wide_regions_&&subtree_shapes_[size_t(tree.root())].nodes!=order_.size())
    return fail(err,errc::invalid_graph,tree.root(),"wide-region root shape does not cover the tree");
  for(size_t site=0;site<sites_.size();++site){
    if(!stopped(site))return false;
    uint64_t sum{};for(unsigned allele=0;allele<4;++allele)
      if(!checked_add(sum,leaf_allele_counts_[site*4+allele],sum))
        return fail(err,errc::overflow,site,"private-leaf allele sum overflows");
    if(sum!=leaves)return fail(err,errc::invalid_graph,site,"private-leaf allele counts do not cover every physical leaf");
  }
  if(wide_regions_){
    uint64_t offsets{},bytes{};
    if(!checked_add(extent,1,offsets)||!checked_mul(offsets,sizeof(uint64_t),bytes)||bytes>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"wide leaf posting offsets overflow");
    if(!leaf_posting_offsets_.resize(size_t(offsets),err))return false;
    memory_.note_copy(bytes);
    if(!posting_next.resize(size_t(extent),err))return false;
    memory_.note_copy(extent*sizeof(uint64_t));
    uint64_t total{};
    for(size_t site=0;site<sites_.size();++site){
      if(!stopped(site))return false;
      const auto reference=base(sparse_.reference(site));
      for(unsigned state=0;state<4;++state){
        const auto at=site*4+state;leaf_posting_offsets_[at]=posting_next[at]=total;
        memory_.note_copy(2*sizeof(uint64_t));
        if(state!=reference&&!checked_add(total,leaf_allele_counts_[at],total))
          return fail(err,errc::overflow,site,"wide leaf posting count overflows");
      }
    }
    leaf_posting_offsets_[size_t(extent)]=total;memory_.note_copy(sizeof(uint64_t));
    if(!checked_mul(total,sizeof(uint64_t),bytes)||bytes>__SIZE_MAX__)
      return fail(err,errc::overflow,total,"wide leaf posting ranks overflow");
    if(!leaf_posting_ranks_.resize(size_t(total),err))return false;
    memory_.note_copy(bytes);
    // Rank-major input makes every fixed slice strictly increasing without a
    // sort. Only checked physical leaf output cells enter this bank, never
    // internal hidden support or the fixed-UA boundary.
    for(uint64_t rank=0;rank<leaves;++rank){
      if(!stopped(rank))return false;
      const auto row=leaf_rows[size_t(rank)];
      if(row>=order_.size())return fail(err,errc::invalid_graph,rank,"wide leaf-rank inverse row is absent");
      const auto* value=sparse_.row_at(size_t(row));
      if(!value||!value->leaf||tree.node_at(order_[size_t(row)]).kind!=node_kind::leaf)
        return fail(err,errc::invalid_graph,rank,"wide leaf-rank inverse is not a physical leaf");
      for(const auto& cell:value->cells){
        if(!stopped(cell.site))return false;
        if(cell.site>=sites_.size())return fail(err,errc::invalid_graph,cell.site,"wide leaf posting site is absent");
        const auto state=base(cell.mask),reference=base(sparse_.reference(size_t(cell.site)));
        if(state==4||reference==4)return fail(err,errc::invalid_graph,cell.site,"wide leaf posting is not concrete");
        if(state==reference)continue;
        const auto at=size_t(cell.site)*4+state;auto& next=posting_next[at];
        const auto first=leaf_posting_offsets_[at],last=leaf_posting_offsets_[at+1];
        if(next<first||next>=last||last>leaf_posting_ranks_.size()||
            (next>first&&leaf_posting_ranks_[size_t(next-1)]>=rank))
          return fail(err,errc::invalid_graph,cell.site,"wide leaf posting slice overflows or repeats a rank");
        leaf_posting_ranks_[size_t(next++)]=rank;memory_.note_copy(2*sizeof(uint64_t));
      }
    }
    for(size_t at=0;at<size_t(extent);++at){
      if(!stopped(at))return false;
      if(posting_next[at]!=leaf_posting_offsets_[at+1])
        return fail(err,errc::invalid_graph,at,"wide leaf posting slice is incomplete");
    }
    uint64_t region_offsets{};
    if(!checked_add(dense_.size(),1,region_offsets)||!checked_mul(region_offsets,sizeof(uint64_t),bytes)||bytes>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"wide region site offsets overflow");
    if(!region_site_offsets_.resize(size_t(region_offsets),err))return false;
    memory_.note_copy(bytes);total=0;
    // Stable NodeIDs can differ from parent-before-child row ordinals. Empty
    // historical slots get empty slices; newly appended IDs have no slice.
    for(size_t id=0;id<dense_.size();++id){
      if(!stopped(id))return false;
      region_site_offsets_[id]=total;memory_.note_copy(sizeof(uint64_t));
      if(!dense_[id])continue;
      const auto row=dense_[id]-1;
      if(row>=order_.size()||order_[size_t(row)]!=id)
        return fail(err,errc::invalid_graph,id,"wide region site row identity differs");
      const auto* value=sparse_.row_at(size_t(row));
      if(!value)return fail(err,errc::invalid_graph,id,"wide region site row is absent");
      uint64_t previous=spr_no_id;
      for(const auto& cell:value->cells){
        if(!stopped(cell.site))return false;
        if(cell.site>=sites_.size()||(previous!=spr_no_id&&cell.site<=previous)||!cell.mask||cell.mask>15)
          return fail(err,errc::invalid_graph,cell.site,"wide region site stream is not ordered or has an invalid mask");
        previous=cell.site;
        if(cell.mask!=sparse_.reference(size_t(cell.site))&&!checked_add(total,1,total))
          return fail(err,errc::overflow,cell.site,"wide region site count overflows");
      }
    }
    region_site_offsets_[dense_.size()]=total;memory_.note_copy(sizeof(uint64_t));
    if(!checked_mul(total,sizeof(uint64_t),bytes)||bytes>__SIZE_MAX__)
      return fail(err,errc::overflow,total,"wide region site pool overflows");
    if(!region_mask_sites_.resize(size_t(total),err))return false;
    memory_.note_copy(bytes);
    for(size_t id=0;id<dense_.size();++id){
      if(!stopped(id))return false;
      auto next=region_site_offsets_[id];const auto last=region_site_offsets_[id+1];
      if(next>last||last>region_mask_sites_.size())
        return fail(err,errc::invalid_graph,id,"wide region site slice exceeds its pool");
      if(dense_[id])for(const auto& cell:sparse_.row_at(size_t(dense_[id]-1))->cells){
        if(!stopped(cell.site))return false;
        if(cell.mask==sparse_.reference(size_t(cell.site)))continue;
        if(next>=last)return fail(err,errc::invalid_graph,id,"wide region site slice overfills");
        region_mask_sites_[size_t(next++)]=cell.site;memory_.note_copy(sizeof(uint64_t));
      }
      if(next!=last)return fail(err,errc::invalid_graph,id,"wide region site slice is incomplete");
    }
  }
  if(!stopped(order_.size()))return false;
  physical_leaves_=leaves;leaf_allele_counts_ready_=true;return true;
}
bool scan_index::invalidate_leaf_cores(const working_tree& tree,const spr_result& move,error& err,ogi::stop_token stop) noexcept {
  if(!leaf_allele_counts_ready_)return true;
  const auto stopped=[&](uint64_t at) noexcept {
    if(!stop.stop_requested())return false;
    fail(err,errc::unsupported,at,"private-clade core invalidation cancelled");return true;
  };
  if(stopped(move.new_parent))return false;
  if(leaf_cores_.size()!=dense_.size()||tree.node_slots()<leaf_cores_.size())
    return fail(err,errc::invalid_graph,0,"private-clade core basis differs before promotion");
  if(tree.node_slots()>leaf_cores_.capacity())
    return fail(err,errc::resource_limit,move.new_parent,"private-clade cores exceed the admitted slot plan");
  if(!leaf_cores_.resize(size_t(tree.node_slots()),err))return false; // Planned new slots only.
  const auto clear=[&](uint64_t id) noexcept {
    if(id>=leaf_cores_.size()||tree.node_at(id).kind==node_kind::leaf)
      return fail(err,errc::invalid_graph,id,"private-clade invalidation reached a leaf/absent slot");
    auto& core=leaf_cores_[size_t(id)];
    if(core.first!=core.last){core={};memory_.note_copy(sizeof(leaf_interval));}
    return true;
  };
  const auto old_path=[&](uint64_t id) noexcept {
    uint64_t visits{};
    while(id!=spr_no_id){
      if(stopped(id))return false;
      if(++visits>order_.size()||id>=dense_.size()||!dense_[size_t(id)])
        return fail(err,errc::invalid_graph,id,"private-clade old ancestor path is invalid");
      const auto row=dense_[size_t(id)]-1;
      if(row>=parents_.size())return fail(err,errc::invalid_graph,id,"private-clade old parent row is absent");
      if(!clear(id))return false;
      id=parents_[size_t(row)];
    }
    return true;
  };
  // Read the COMPLETE old topology before evaluate_sparse can publish any
  // changed parent rows. Numerical mask propagation may stop much earlier.
  if(!old_path(move.old_parent)||!old_path(move.old_destination_parent))return false;
  auto id=move.new_parent;uint64_t visits{};
  while(id!=spr_no_id){
    if(stopped(id))return false;
    if(++visits>tree.live_node_count()||id>=tree.node_slots()||!tree.node_at(id).active)
      return fail(err,errc::invalid_graph,id,"private-clade new ancestor path is invalid");
    if(!clear(id))return false;
    const auto edge=tree.node_at(id).parent_edge;
    if(edge==spr_no_id)break;
    if(edge>=tree.edge_slots()||!tree.edge_at(edge).active||tree.edge_at(edge).child!=id)
      return fail(err,errc::invalid_graph,id,"private-clade new parent edge is invalid");
    id=tree.edge_at(edge).parent;
  }
  return !stopped(move.new_parent);
}
bool scan_index::initialize_sparse(working_fitch_index_metrics& observed,error& err,ogi::stop_token stop) noexcept {
  if(preparation_algorithm_.trial_scoring!=fitch_trial_scoring::sparse)return true;
  auto capacity=costs_.capacity();
  if(capacity<=order_.size()){
    if(order_.size()==__SIZE_MAX__)return fail(err,errc::overflow,0,"sparse Fitch virtual row overflows");
    capacity=order_.size()+1;
  }
  return initialize_sparse_direct(sparse_,*tree_,{order_.data(),order_.size()},{sites_.data(),sites_.size()},
    capacity,memory_,observed,err,stop);
}
bool scan_index::prepare_common(const working_tree& tree,const fitch_options& algorithm,
    working_fitch_leaf_access access,working_fitch_index_metrics& observed,error& err,
    const support_row_plan* requested_rows,bool parallel,ogi::stop_token cancellation,bool event_sparse,event_leaf_reuse* reused) noexcept {
  release();released_=false; observed={};timer elapsed{observed.prepare_ns};preparation_started_=clock_ns();
  auto& build=preparation_work_;
  struct account {
    const scan_index& owner;working_fitch_index_metrics& out;const event_leaf_reuse* reused;
    ~account(){owner.observe_preparation(out,reused?reused->payload_bytes():0);}
  } accounting{*this,observed,reused};
  if(!epoch_)return fail(err,errc::overflow,0,"scan Fitch baseline epoch is exhausted");
  if(algorithm.support_cache_rows>fitch_support_cache_capacity)
    return fail(err,errc::invalid_graph,0,"scan Fitch support cache rows must be 0..16");
  if(algorithm.trial_scoring!=fitch_trial_scoring::sparse&&algorithm.trial_scoring!=fitch_trial_scoring::dense_control)
    return fail(err,errc::invalid_graph,0,"scan Fitch trial scoring mode is invalid");
  if(event_sparse&&(parallel||algorithm.trial_scoring!=fitch_trial_scoring::sparse||!algorithm.direct_sparse_build))
    return fail(err,errc::invalid_graph,0,"event baseline requires the direct serial sparse route");
  if(cancellation.stop_requested())return fail(err,errc::unsupported,0,"scan Fitch preparation cancelled");
  if(requested_rows&&(requested_rows->count>algorithm.support_cache_rows||
      (requested_rows->count&&(!requested_rows->node_ids||
       reinterpret_cast<uintptr_t>(requested_rows->node_ids)%alignof(uint64_t)))))
    return fail(err,errc::invalid_graph,0,"scan Fitch row plan span exceeds requested rows or is invalid");
  const auto* source=tree.source();
  if (!tree.usable() || tree.trial_pending() || !source || !source->finalized || !source->memory || !tree.memory() ||
      &memory_==tree.memory() || &memory_==source->memory || !algorithm.tile_sites ||
      (access!=working_fitch_leaf_access::point && access!=working_fitch_leaf_access::stream))
    return fail(err,errc::invalid_graph,0,"scan Fitch index needs a restored usable baseline and distinct SCORE");
  uint64_t reference_end{};
  if (!checked_add(source->reference_sequence.offset,source->reference_sequence.size,reference_end) ||
      reference_end>source->strings.size() || source->root>=source->nodes.size())
    return fail(err,errc::invalid_graph,0,"scan Fitch frozen reference or UA bounds changed");
  if(reused){
    if(!event_sparse||&reused->memory_!=&memory_||!reused->captured_||reused->consumed_||
        reused->issuer_!=this||reused->tree_!=&tree||reused->source_!=source||reused->source_memory_!=source->memory||
        reused->work_memory_!=tree.memory()||
        reused->released_epoch_==__UINT64_MAX__||epoch_!=reused->released_epoch_+1||
        reused->source_nodes_!=source->nodes.size()||reused->source_root_!=source->root||
        reused->reference_offset_!=source->reference_sequence.offset||reused->reference_size_!=source->reference_sequence.size||
        reused->root_!=tree.root()||reused->by_slot_.size()!=tree.node_slots()||
        reused->boundary_.id!=tree.boundary().genome.id||reused->boundary_.count!=tree.boundary().genome.count||
        tree.boundary().storage!=&source->genome_storage)
      return fail(err,errc::invalid_graph,0,"zero-rebase captured leaf identity or same-provider lease differs");
    reused->consumed_=true;
  }
  workspace scratch{memory_,build,access};
  struct scratch_account {
    const workspace& scratch;working_fitch_metrics& build;bool reused;
    ~scratch_account(){
      if(reused){const auto bytes=scratch.payload_bytes();
        if(bytes>build.workspace_bytes)build.workspace_bytes=bytes;}
    }
  } scratch_accounting{scratch,build,reused!=nullptr};
  uint64_t planned_slots{},planned_rows{},planned_cells{};
  if(growth_remaining_){
    if(!checked_add(tree.node_slots(),growth_remaining_,planned_slots)||
       !checked_add(tree.live_node_count(),growth_remaining_,planned_rows)||
       planned_slots>__SIZE_MAX__/sizeof(uint64_t)||planned_rows>__SIZE_MAX__/sizeof(uint64_t))
      return fail(err,errc::overflow,0,"scan Fitch retained growth metadata overflows");
    if(!scratch.dense.reserve(size_t(planned_slots),err)||!scratch.order.reserve(size_t(planned_slots),err))return false;
  }
  {timer topology_time{build.topology_ns};if(!scratch.topology(tree,*source,err,cancellation))return false;}
  {timer discovery_time{build.discovery_ns};
    if(!reused){if(!scratch.discover(tree,*source,algorithm,err,!parallel&&!event_sparse,cancellation))return false;}
    else{
      if(!reused->take(err,cancellation))return false;
      if(build.leaves!=reused->leaves_.size()||reused->sites_.size()!=reused->references_.size())
        return fail(err,errc::invalid_graph,0,"zero-rebase leaf/site coverage differs");
      build.active_sites=reused->sites_.size();uint64_t admitted{};
      if(build.active_sites>algorithm.max_active_sites)
        return fail(err,errc::resource_limit,0,"working Fitch active-site limit exceeded");
      if(!checked_mul(build.nodes,build.active_sites,admitted))
        return fail(err,errc::overflow,0,"working Fitch one-pass node-site work overflow");
      if(admitted>algorithm.max_node_site_work)
        return fail(err,errc::resource_limit,0,"working Fitch one-pass node-site work limit exceeded");
      scratch.sites=ogi::move(reused->sites_);
      scratch.width=algorithm.tile_sites<build.active_sites?algorithm.tile_sites:build.active_sites;
      memory_.note_copy(sizeof(buffer<int32_t>));if(!scratch.observe(err))return false;
    }
  }
  if (!checked_mul(build.nodes,build.active_sites,observed.mask_cells) || observed.mask_cells>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"scan Fitch mask cell range overflows");
  uint64_t rows[fitch_support_cache_capacity]{},degrees[fitch_support_cache_capacity]{};size_t count{};
  if(algorithm.trial_scoring==fitch_trial_scoring::dense_control&&requested_rows){
    for(size_t i=0;i<requested_rows->count;++i){const auto id=requested_rows->node_ids[i];
      if(id>=scratch.dense.size()||!scratch.dense[size_t(id)]||
         tree.node_at(id).kind==node_kind::leaf||tree.node_at(id).child_count<4)
        return fail(err,errc::invalid_graph,id,"scan Fitch row plan needs active high-degree internal nodes");
      const auto row=scratch.dense[size_t(id)]-1;
      for(size_t j=0;j<count;++j)if(rows[j]==row)
        return fail(err,errc::invalid_graph,id,"scan Fitch row plan repeats a node");
      rows[count++]=row;
    }
  }else if(algorithm.trial_scoring==fitch_trial_scoring::dense_control&&algorithm.support_cache_rows&&build.active_sites){
    for(size_t row=0;row<scratch.order.size();++row){
      const auto degree=tree.node_at(scratch.order[row]).child_count;
      if(degree<4)continue;
      size_t at{};while(at<count&&(degrees[at]>degree||(degrees[at]==degree&&rows[at]<row)))++at;
      if(at>=algorithm.support_cache_rows)continue;
      if(count<algorithm.support_cache_rows)++count;
      for(auto i=count-1;i>at;--i){rows[i]=rows[i-1];degrees[i]=degrees[i-1];}
      rows[at]=row;degrees[at]=degree;
    }
  }
  if(algorithm.trial_scoring==fitch_trial_scoring::dense_control&&algorithm.support_cache_rows&&build.active_sites){
    uint64_t entries{};
    if(!checked_mul(count,build.active_sites,entries)||!checked_mul(entries,4,entries)||entries>__SIZE_MAX__/sizeof(uint64_t))
      return fail(err,errc::overflow,0,"scan Fitch support cache span overflows");
    if(!support_rows_.resize(count,err)||!support_cache_.resize(size_t(entries),err))return false;
    for(size_t i=0;i<count;++i){support_rows_[i]=rows[i];support_planes_[i]=uint8_t(i);}
  }
  if(growth_remaining_){
    if(algorithm.trial_scoring==fitch_trial_scoring::dense_control){
      if(!checked_mul(planned_rows,build.active_sites,planned_cells)||planned_cells>__SIZE_MAX__)
        return fail(err,errc::overflow,0,"scan Fitch retained mask plan overflows");
      if(!masks_.reserve(size_t(planned_cells),err))return false;
    }
    if(!costs_.reserve(size_t(planned_rows),err)||!parents_.reserve(size_t(planned_rows),err))return false;
  }
  const bool direct_sparse=algorithm.trial_scoring==fitch_trial_scoring::sparse&&algorithm.direct_sparse_build;
  observed.direct_sparse_build=direct_sparse;
  if ((!direct_sparse&&!masks_.resize(size_t(observed.mask_cells),err)) || !costs_.resize(size_t(build.nodes),err) ||
      !parents_.resize(size_t(build.nodes),err)) return false;
  observed.baseline_mask_bytes=masks_.capacity();
  for (size_t i=0;i<scratch.order.size();++i) {
    const auto id=scratch.order[i]; const auto edge=tree.node_at(id).parent_edge;
    parents_[i]=edge==spr_no_id?spr_no_id:tree.edge_at(edge).parent;
  }
  buffer<sparse_entry> captured{memory_,true};
  if(direct_sparse&&!parallel&&!event_sparse){
    auto capacity=costs_.capacity();if(capacity<=scratch.order.size()){
      if(scratch.order.size()==__SIZE_MAX__)return fail(err,errc::overflow,0,"direct sparse virtual row overflows");
      capacity=scratch.order.size()+1;
    }
    if(!initialize_sparse_direct(sparse_,tree,{scratch.order.data(),scratch.order.size()},
        {scratch.sites.data(),scratch.sites.size()},capacity,memory_,observed,err,cancellation))return false;
  }
  if(event_sparse){timer dp_time{build.score_ns};
    auto capacity=costs_.capacity();
    if(capacity<=scratch.order.size()){
      if(scratch.order.size()==__SIZE_MAX__)return fail(err,errc::overflow,0,"event sparse virtual row overflows");
      capacity=scratch.order.size()+1;
    }
    if(reused){
      // This local observer retains the initializer's degree/reference and
      // partial sparse-row peak even if it resets support before returning
      // false. Add the concurrently live scratch/lease envelope on BOTH paths.
      working_fitch_index_metrics initialized{};
      const bool initialized_ok=initialize_sparse_direct(sparse_,tree,{scratch.order.data(),scratch.order.size()},
          {scratch.sites.data(),scratch.sites.size()},capacity,memory_,initialized,err,cancellation);
      observed.sparse_bytes=initialized.sparse_bytes;observed.sparse_prepared=initialized.sparse_prepared;
      auto outer=payload_bound(build.workspace_bytes,reused->payload_bytes(),1);
      outer=payload_bound(outer,masks_.capacity(),sizeof(uint8_t));
      outer=payload_bound(outer,costs_.capacity(),sizeof(uint64_t));
      outer=payload_bound(outer,parents_.capacity(),sizeof(uint64_t));
      outer=payload_bound(outer,support_rows_.capacity(),sizeof(uint64_t));
      outer=payload_bound(outer,support_cache_.capacity(),sizeof(uint64_t));
      const auto simultaneous=payload_bound(outer,initialized.workspace_bytes,1);
      if(simultaneous>observed.workspace_bytes)observed.workspace_bytes=simultaneous;
      if(!initialized_ok)return false;
      for(size_t site=0;site<scratch.sites.size();++site){
        if(!reused->take(err,cancellation))return false;
        if(reused->references_[site]!=sparse_.reference(site))
          return fail(err,errc::invalid_graph,site,"zero-rebase exact reference-mask basis differs");
      }
      uint64_t matched{};
      for(size_t row=0;row<scratch.order.size();++row){
        if(!reused->take(err,cancellation))return false;
        const auto id=scratch.order[row];const auto& node=tree.node_at(id);
        if(node.kind!=node_kind::leaf)continue;
        const auto encoded=reused->by_slot_[size_t(id)];
        if(!encoded||encoded>reused->leaves_.size())
          return fail(err,errc::invalid_graph,id,"zero-rebase current leaf is absent or repeated");
        auto& leaf=reused->leaves_[size_t(encoded-1)];
        if(leaf.work!=id||leaf.source_node!=node.source_node||leaf.genome.id!=node.genome.id||
            leaf.genome.count!=node.genome.count||node.source_node>=source->nodes.size()||
            source->nodes[node.source_node].kind!=node_kind::leaf||
            leaf.source_genome.id!=source->nodes[node.source_node].genome.id||
            leaf.source_genome.count!=source->nodes[node.source_node].genome.count)
          return fail(err,errc::invalid_graph,id,"zero-rebase current leaf or Source genome differs");
        if(!sparse_.attach_leaf_cells(row,leaf.cells,leaf.append_site,err))return false;
        reused->by_slot_[size_t(id)]=0;memory_.note_copy(sizeof(uint64_t));++matched;
      }
      if(matched!=reused->leaves_.size())
        return fail(err,errc::invalid_graph,matched,"zero-rebase current leaves do not biject to captured leaves");
      // Leaf buffers moved, not copied. Retire their now-empty temporary owner
      // and identity map before internal growth; the earlier simultaneous
      // observation includes this real allocation overlap.
      if(!reused->take(err,cancellation))return false;
      reused->leaves_.reset();reused->by_slot_=buffer<uint64_t>{memory_,true};
      reused->references_=buffer<uint8_t>{memory_};
      memory_.note_copy(sizeof(buffer<uint64_t>)+sizeof(buffer<uint8_t>));
    }
    if(!build_sparse_event_baseline(sparse_,tree,{scratch.order.data(),scratch.order.size()},
        {scratch.dense.data(),scratch.dense.size()},{scratch.sites.data(),scratch.sites.size()},
        capacity,memory_,costs_,build,observed,err,cancellation,reused!=nullptr))return false;
  }else if(!parallel){timer dp_time{build.score_ns};
    if(!scratch.score<true>(tree,*source,err,direct_sparse?nullptr:&masks_,&costs_,&support_rows_,&support_cache_,&observed,
        0,__UINT64_MAX__,cancellation,!direct_sparse&&algorithm.trial_scoring==fitch_trial_scoring::sparse?&captured:nullptr,
        direct_sparse?&sparse_:nullptr))return false;}
  score_=build.score; ua_score_=build.ua_score;
  dense_=ogi::move(scratch.dense); order_=ogi::move(scratch.order); sites_=ogi::move(scratch.sites);
  tree_=&tree;source_=source;preparation_algorithm_=algorithm;preparation_access_=access;
  if(!parallel){
    timer capture_time{observed.sparse_capture_ns};
    if(!direct_sparse&&!initialize_sparse(observed,err,cancellation))return false;
    for(const auto& entry:captured){
      if(cancellation.stop_requested())return fail(err,errc::unsupported,entry.cell.site,"scan Fitch sparse capture cancelled");
      if(!sparse_.append(entry,err))return false;
    }
    if(algorithm.trial_scoring==fitch_trial_scoring::sparse)masks_=buffer<uint8_t>{memory_,true};
    refresh_sparse_metrics();
  }
  if(event_sparse&&!initialize_leaf_allele_counts(tree,observed,err,cancellation,reused?reused->payload_bytes():0))return false;
  preparing_=parallel;ready_=observed.prepared=!parallel;err={};return true;
}
bool scan_index::prepare(const working_tree& tree,const fitch_options& algorithm,
    working_fitch_leaf_access access,working_fitch_index_metrics& observed,error& err,
    const support_row_plan* rows,ogi::stop_token cancellation) noexcept {
  return prepare_common(tree,algorithm,access,observed,err,rows,false,cancellation);
}
bool scan_index::prepare_sparse_events(const working_tree& tree,const fitch_options& algorithm,
    working_fitch_leaf_access access,working_fitch_index_metrics& observed,error& err,ogi::stop_token cancellation) noexcept {
  return prepare_common(tree,algorithm,access,observed,err,nullptr,false,cancellation,true);
}
bool scan_index::prepare_sparse_events_reusing(const working_tree& tree,const fitch_options& algorithm,
    working_fitch_leaf_access access,event_leaf_reuse& saved,uint64_t max_work,uint64_t& work,
    working_fitch_index_metrics& observed,error& err,ogi::stop_token stop) noexcept {
  saved.work_=0;saved.limit_=max_work;work=0;
  const bool done=prepare_common(tree,algorithm,access,observed,err,nullptr,false,stop,true,&saved);
  work=saved.work_;
  if(!done)release();
  return done;
}
bool scan_index::prepare_begin(const working_tree& tree,const fitch_options& algorithm,
    working_fitch_leaf_access access,working_fitch_index_metrics& observed,error& err,
    const support_row_plan* rows,ogi::stop_token cancellation) noexcept {
  return prepare_common(tree,algorithm,access,observed,err,rows,true,cancellation);
}
bool scan_index::prepare_range(preparation_lane& lane,error& err,ogi::stop_token cancellation) noexcept {
  lane.completed=false;lane.problem={};lane.work={};lane.index={};err={};
  const auto rejected=[&](errc code,const char* message) noexcept {
    fail(err,code,lane.begin,message);lane.problem=err;return false;
  };
  if(!preparing_||ready_||!tree_||!source_||!lane.memory||lane.memory==tree_->memory()||
     lane.memory==source_->memory||lane.begin>lane.end||lane.end>sites_.size())
    return rejected(errc::invalid_graph,"scan Fitch preparation range or private SCORE is invalid");
  if(cancellation.stop_requested())return rejected(errc::unsupported,"scan Fitch preparation range cancelled");
  lane.costs=buffer<uint64_t>{*lane.memory,true};
  lane.sparse_entries=buffer<sparse_entry>{*lane.memory,true};
  auto& work=lane.work;work.nodes=order_.size();work.edges=preparation_work_.edges;
  work.leaves=preparation_work_.leaves;work.active_sites=sites_.size();
  timer elapsed{work.total_ns};workspace scratch{*lane.memory,work,preparation_access_};
  scratch.borrowed_dense=&dense_;scratch.borrowed_order=&order_;scratch.borrowed_sites=&sites_;
  scratch.width=preparation_algorithm_.tile_sites<sites_.size()?preparation_algorithm_.tile_sites:sites_.size();
  if(!scratch.prepare_tiles(err)||!lane.costs.resize(order_.size(),err)){
    lane.problem=err;return false;
  }
  work.workspace_bytes=payload_bound(work.workspace_bytes,lane.costs.capacity(),sizeof(uint64_t));
  timer scoring{work.score_ns};
  const bool direct_sparse=preparation_algorithm_.trial_scoring==fitch_trial_scoring::sparse&&preparation_algorithm_.direct_sparse_build;
  lane.index.direct_sparse_build=direct_sparse;
  lane.completed=scratch.score<true>(*tree_,*source_,err,direct_sparse?nullptr:&masks_,&lane.costs,&support_rows_,
    &support_cache_,&lane.index,lane.begin,lane.end,cancellation,
    preparation_algorithm_.trial_scoring==fitch_trial_scoring::sparse?&lane.sparse_entries:nullptr);
  if(!lane.completed)lane.problem=err;
  return lane.completed;
}
bool scan_index::prepare_finish(preparation_lane* lanes,size_t count,
    working_fitch_index_metrics& observed,error& err,ogi::stop_token cancellation) noexcept {
  if(!preparing_||ready_||!lanes||!count||count>64)
    return fail(err,errc::invalid_graph,0,"scan Fitch preparation finish needs joined ranges");
  err={};observed.prepared=false;
  const auto finish=[&](bool okay) noexcept {
    preparing_=false;ready_=observed.prepared=okay;
    observe_preparation(observed);observed.prepare_ns=clock_ns()-preparation_started_;
    return okay;
  };
  uint64_t next{},score{},ua{},support_cells{};bool complete=true;
  for(size_t i=0;i<count;++i){const auto& lane=lanes[i];
    if(lane.begin!=next||lane.begin>lane.end||lane.end>sites_.size()||
       (lane.begin==lane.end&&sites_.size())){
      fail(err,errc::invalid_graph,i,"scan Fitch preparation ranges must cover sites exactly once");return finish(false);
    }
    next=lane.end;
    if(!increase(preparation_work_.node_site_cells,lane.work.node_site_cells,err)||
       !increase(preparation_work_.edge_site_cells,lane.work.edge_site_cells,err)||
       !increase(support_cells,lane.index.support_cache_build_cells,err))return finish(false);
    if(!increase(preparation_work_.score_ns,lane.work.score_ns,err))return finish(false);
    if(!increase(observed.sparse_capture_cells,lane.index.sparse_capture_cells,err))return finish(false);
    preparation_work_.workspace_bytes=payload_bound(preparation_work_.workspace_bytes,lane.work.workspace_bytes,1);
    if(!lane.completed||lane.problem.code!=errc::none||lane.costs.size()!=order_.size()){
      complete=false;
      if(err.code==errc::none)err=lane.problem.code!=errc::none?lane.problem:
        error{errc::invalid_graph,i,"scan Fitch preparation range did not complete"};
    }
    if(!increase(score,lane.work.score,err)||!increase(ua,lane.work.ua_score,err))return finish(false);
  }
  observed.support_cache_build_cells=support_cells;
  if(next!=sites_.size()){
    fail(err,errc::invalid_graph,next,"scan Fitch preparation ranges leave sites uncovered");return finish(false);
  }
  if(!complete)return finish(false);
  uint64_t expected_nodes{},expected_edges{};
  if(!checked_mul(order_.size(),sites_.size(),expected_nodes)||
     !checked_mul(preparation_work_.edges,sites_.size(),expected_edges)||
     preparation_work_.node_site_cells!=expected_nodes||preparation_work_.edge_site_cells!=expected_edges){
    fail(err,errc::invalid_graph,0,"scan Fitch preparation work differs from the full site plane");return finish(false);
  }
  uint64_t row_total{};
  for(size_t row=0;row<costs_.size();++row){uint64_t value{};
    for(size_t i=0;i<count;++i)if(!increase(value,lanes[i].costs[row],err))return finish(false);
    costs_[row]=value;if(!increase(row_total,value,err))return finish(false);
  }
  if(row_total!=score||costs_.empty()||costs_[0]!=ua){
    fail(err,errc::invalid_graph,0,"scan Fitch preparation row costs disagree with TOTAL or UA");return finish(false);
  }
  score_=preparation_work_.score=score;ua_score_=preparation_work_.ua_score=ua;
  {
    timer capture_time{observed.sparse_capture_ns};
    if(!initialize_sparse(observed,err,cancellation))return finish(false);
    for(size_t i=0;i<count;++i)for(const auto& entry:lanes[i].sparse_entries){
      if(cancellation.stop_requested()){
        fail(err,errc::unsupported,entry.cell.site,"scan Fitch joined sparse capture cancelled");return finish(false);}
      if(!sparse_.append(entry,err))return finish(false);
    }
  }
  if(preparation_algorithm_.trial_scoring==fitch_trial_scoring::sparse)masks_=buffer<uint8_t>{memory_,true};
  refresh_sparse_metrics();
  for(size_t i=0;i<count;++i)lanes[i].costs=buffer<uint64_t>{*lanes[i].memory,true};
  for(size_t i=0;i<count;++i)lanes[i].sparse_entries=buffer<sparse_entry>{*lanes[i].memory,true};
  return finish(true);
}
bool scan_index::baseline(const working_tree& tree,const fitch_options& algorithm,
    working_fitch_leaf_access access,working_fitch_index_metrics& observed,error& err,ogi::stop_token cancellation) noexcept {
  if(!ready_)return prepare(tree,algorithm,access,observed,err,nullptr,cancellation);
  observed={};
  if(algorithm.support_cache_rows>fitch_support_cache_capacity)
    return fail(err,errc::invalid_graph,0,"scan Fitch support cache rows must be 0..16");
  if(tree_!=&tree||!tree.usable()||tree.trial_pending()||tree.source()!=source_||!source_||!source_->finalized||
     algorithm.trial_scoring!=preparation_algorithm_.trial_scoring||
     tree.node_slots()!=dense_.size()||tree.live_node_count()!=order_.size()||
     tree.live_edge_count()+1!=order_.size()||order_.empty()||tree.root()!=order_[0]||!algorithm.tile_sites||
     (access!=working_fitch_leaf_access::point&&access!=working_fitch_leaf_access::stream))
    return fail(err,errc::invalid_graph,0,"scan Fitch cached baseline owner or restored shape differs");
  uint64_t cells{};
  if(sites_.size()>algorithm.max_active_sites||!checked_mul(order_.size(),sites_.size(),cells)||cells>algorithm.max_node_site_work)
    return fail(err,errc::resource_limit,0,"scan Fitch cached baseline exceeds configured work");
  observed.prepared=true;observed.active_nodes=order_.size();observed.active_sites=sites_.size();
  observed.mask_cells=cells;observed.mask_bytes=masks_.capacity();observed.workspace_bytes=retained_payload_bytes();
  observed.support_cache_rows=support_rows_.size();
  observed.support_cache_bytes=payload_bound(support_rows_.capacity()*sizeof(uint64_t),support_cache_.capacity(),sizeof(uint64_t));
  observed.sparse_prepared=sparse_.initialized();observed.sparse_bytes=sparse_payload_;observed.sparse_records=sparse_records_;
  err={};return true;
}
bool scan_index::promote_trial(const working_tree& tree,const spr_result& move,const fitch_options& algorithm,
    uint64_t expected_score,uint64_t expected_ua,working_fitch_index_promotion_metrics& observed,error& err,
    query_lane* retired,ogi::stop_token cancellation) noexcept {
  if(algorithm.trial_scoring!=preparation_algorithm_.trial_scoring)
    return fail(err,errc::invalid_graph,0,"scan Fitch promotion mode differs from its prepared cohort");
  if(!epoch_||epoch_==__UINT64_MAX__)
    return fail(err,errc::overflow,0,"scan Fitch promotion epoch is exhausted");
  if(retired&&(retired->index_||retired->tree_||retired->epoch_||retired->memory_!=&memory_))
    return fail(err,errc::invalid_graph,0,"scan Fitch promotion scratch must be retired and share its SCORE owner");
  if(!growth_rows_&&!support_rows_.empty())
    return fail(err,errc::unsupported,0,"scan Fitch immutable support cache cannot be promoted");
  const bool okay=[&]() noexcept {
    if(!ready_||tree_!=&tree||!tree.usable()||!tree.trial_pending()||tree.source()!=source_||!growth_rows_||
       move.new_parent<dense_.size()||move.new_parent>=tree.node_slots())
      return fail(err,errc::invalid_graph,0,"scan Fitch promotion needs its owning pending replay and growth plan");
    const auto nodes=order_.size();uint64_t rows=nodes,cells{};
    if(!move.suppressed&&!checked_add(rows,1,rows))return fail(err,errc::overflow,0,"scan Fitch promoted row count overflows");
    if(!checked_mul(rows,sites_.size(),cells)||
       (algorithm.trial_scoring==fitch_trial_scoring::dense_control&&cells>masks_.capacity())||rows>costs_.capacity()||
       rows>parents_.capacity()||rows>order_.capacity()||tree.node_slots()>dense_.capacity())
      return fail(err,errc::resource_limit,0,"scan Fitch promotion exceeds its initial growth plan");
    if(move.suppressed&&(move.old_parent>=dense_.size()||!dense_[size_t(move.old_parent)]||
        tree.node_at(move.old_parent).active))
      return fail(err,errc::invalid_graph,move.old_parent,"scan Fitch promotion lost its suppressed row");
    if((algorithm.trial_scoring==fitch_trial_scoring::dense_control&&!masks_.resize(size_t(cells),err))||
       !costs_.resize(size_t(rows),err)||!parents_.resize(size_t(rows),err))return false;
    if(!invalidate_leaf_cores(tree,move,err,cancellation))return false;
    auto& work=observed.work;
    if(tree.live_node_count()>work.active_nodes)work.active_nodes=tree.live_node_count();
    if(sites_.size()>work.active_sites)work.active_sites=sites_.size();
    if(cells>work.mask_cells)work.mask_cells=cells;
    if(masks_.capacity()>work.mask_bytes)work.mask_bytes=masks_.capacity();
    uint64_t score{},ua{};
    if(!evaluate(tree,move,algorithm,memory_,true,observed.work,score,ua,err,this,&observed,
        retired?&retired->scratch_:nullptr,expected_score,expected_ua,cancellation))return false;
    if(score!=expected_score||ua!=expected_ua)
      return fail(err,errc::invalid_graph,move.new_parent,"scan Fitch promoted TOTAL/UA differs from MAIN");
    const auto row=move.suppressed?dense_[size_t(move.old_parent)]-1:uint64_t(nodes);
    uint64_t freed_plane=spr_no_id;
    if(move.suppressed)for(size_t slot=0;slot<support_rows_.size();++slot)if(support_rows_[slot]==row){
      freed_plane=support_planes_[slot];
      const auto last=support_rows_.size()-1;support_rows_[slot]=support_rows_[last];support_planes_[slot]=support_planes_[last];
      if(!support_rows_.resize(last,err))return false;
      ++observed.support_cache_evicted_rows;break;
    }
    if(!dense_.resize(size_t(tree.node_slots()),err))return false; // Planned; no growth/copy.
    if(move.suppressed){dense_[size_t(move.old_parent)]=0;order_[size_t(row)]=move.new_parent;++observed.reused_rows;}
    else{if(!order_.push(move.new_parent,err))return false;++observed.appended_rows;}
    dense_[size_t(move.new_parent)]=row+1;
    const auto parent=[&](uint64_t id) noexcept {
      if(id==spr_no_id||id>=dense_.size()||!dense_[size_t(id)]||!tree.node_at(id).active)return;
      const auto edge=tree.node_at(id).parent_edge;
      const auto value=edge==spr_no_id?spr_no_id:tree.edge_at(edge).parent;
      auto& cached=parents_[size_t(dense_[size_t(id)]-1)];
      if(cached!=value){cached=value;++observed.parent_writes;}
    };
    parent(move.src);parent(move.dst);parent(move.bridge_child);parent(move.new_parent);
    // Selection and rebuild both use the completed promoted topology. Every
    // replacement stays in its original physical plane; other slots may have
    // moved logically without moving their underlying support counts.
    const auto replacement=[&]() noexcept {
      uint64_t selected=spr_no_id,degree{};
      for(size_t candidate=0;candidate<order_.size();++candidate){
        const auto id=order_[candidate];const auto& node=tree.node_at(id);
        if(!node.active||node.kind==node_kind::leaf||node.child_count<4)continue;
        bool cached{};for(const auto row:support_rows_)cached|=row==candidate;
        if(cached)continue;
        if(selected==spr_no_id||node.child_count>degree||
           (node.child_count==degree&&id<order_[size_t(selected)])){
          selected=candidate;degree=node.child_count;
        }
      }
      return selected;
    };
    const auto fill=[&](uint64_t plane,uint64_t selected) noexcept {
        const auto degree=tree.node_at(order_[size_t(selected)]).child_count;
        const auto sites=sites_.size();uint64_t plane_entries{},offset{};
        if(!checked_mul(sites,4,plane_entries)||!checked_mul(plane,plane_entries,offset)||
           offset>support_cache_.size()||plane_entries>support_cache_.size()-offset)
          return fail(err,errc::invalid_graph,plane,"scan Fitch refill exceeds its retained support plane");
        const auto id=order_[size_t(selected)];
        for(size_t site=0;site<sites;++site){
          uint64_t support[4]{},children{};
          for(auto edge=tree.node_at(id).first_child;edge!=spr_no_id;edge=tree.edge_at(edge).next){
            if(edge>=tree.edge_slots()||++children>degree||!tree.edge_at(edge).active||tree.edge_at(edge).parent!=id)
              return fail(err,errc::invalid_graph,edge,"scan Fitch refill child adjacency is invalid");
            const auto child=tree.edge_at(edge).child;
            if(child>=dense_.size()||!dense_[size_t(child)]||!tree.node_at(child).active)
              return fail(err,errc::invalid_graph,child,"scan Fitch refill child has no promoted mask");
            const auto mask=masks_[(size_t(dense_[size_t(child)]-1)*sites)+site];
            if(!increase(work.edge_site_cells,1,err))return false;
            for(unsigned base=0;base<4;++base)support[base]+=uint64_t((mask&(1U<<base))!=0);
          }
          if(children!=degree)return fail(err,errc::invalid_graph,id,"scan Fitch refill degree differs");
          ogi::magic::memcpy(support_cache_.data()+size_t(offset)+site*4,support,sizeof support);
          memory_.note_copy(sizeof support);
          if(!increase(work.support_cache_build_cells,1,err)||!increase(observed.support_cache_write_cells,1,err))return false;
        }
        return true;
    };
    if(freed_plane!=spr_no_id){
      const auto selected=replacement();
      if(selected!=spr_no_id){
        if(support_rows_.size()==support_rows_.capacity())
          return fail(err,errc::invalid_graph,freed_plane,"scan Fitch refill has no retained metadata slot");
        if(!fill(freed_plane,selected))return false;
        support_planes_[support_rows_.size()]=uint8_t(freed_plane);
        if(!support_rows_.push(selected,err))return false; // Freed metadata capacity only.
      }
    }
    // A row that falls below the original admission threshold need not wait
    // for suppression to give useful coverage to an uncached expensive node.
    // Keep it when no such node exists, and never retune admitted degree>=4.
    for(size_t slot=0;slot<support_rows_.size();++slot){
      const auto id=order_[size_t(support_rows_[slot])];
      const auto& node=tree.node_at(id);if(!node.active||node.child_count>=4)continue;
      const auto selected=replacement();if(selected==spr_no_id)continue;
      if(!fill(support_planes_[slot],selected))return false;
      support_rows_[slot]=selected;++observed.support_cache_evicted_rows;
    }
    score_=score;ua_score_=ua;err={};return true;
  }();
  if(!okay)ready_=false;
  else ++epoch_;
  return okay;
}
bool scan_index::score_trial(const working_tree& tree,const spr_result& move,const fitch_options& algorithm,
    working_fitch_index_metrics& observed,uint64_t& score,uint64_t& ua,error& err,ogi::stop_token cancellation) const noexcept {
  if (tree_!=&tree) return fail(err,errc::invalid_graph,0,"scan Fitch query owner differs from baseline");
  if(algorithm.numeric_source_removal)return fail(err,errc::invalid_graph,0,"numeric source query requires a bound cohort lane");
  return evaluate(tree,move,algorithm,memory_,true,observed,score,ua,err,nullptr,nullptr,nullptr,spr_no_id,spr_no_id,cancellation);
}
bool scan_index::query_lane::score_trial(const working_tree& tree,const spr_result& move,const fitch_options& algorithm,
    working_fitch_index_metrics& observed,uint64_t& score,uint64_t& ua,error& err,ogi::stop_token cancellation) const noexcept {
  if (!index_ || !memory_ || tree_!=&tree || epoch_!=index_->epoch_)
    return fail(err,errc::invalid_graph,0,"scan Fitch lane query owner differs from binding");
  if(!algorithm.source_removal_reuse||algorithm.trial_scoring!=fitch_trial_scoring::sparse){
    if(algorithm.numeric_source_removal)return fail(err,errc::invalid_graph,0,"numeric source reuse requires sparse structural cohorts");
    end_source();return score_destination(tree,move,algorithm,observed,score,ua,err,cancellation);
  }
  const auto before=observed.source_prepare_ns,numeric_before=observed.numeric_source_prepare_ns;
  const bool prepared=begin_source(tree,move,algorithm,observed,err,cancellation);
  const auto preparation=payload_bound(observed.source_prepare_ns-before,observed.numeric_source_prepare_ns-numeric_before,1);
  observed.query_ns=payload_bound(observed.query_ns,preparation,1);
  if(!prepared){(void)increase(observed.query_attempts,1,err);return false;}
  return score_destination(tree,move,algorithm,observed,score,ua,err,cancellation);
}
uint64_t scan_index::query_scratch::payload_bytes() const noexcept {
  auto bytes=payload_bound(marked.capacity(),cells.capacity(),1);
  const uint64_t words[]{pending.capacity(),touched.capacity(),queue.capacity(),support.capacity(),row_costs.capacity()};
  for(const auto count:words)bytes=payload_bound(bytes,count,sizeof(uint64_t));
  bytes=payload_bound(bytes,patches.capacity(),sizeof(support_patch));
  bytes=payload_bound(bytes,old_patch_masks.capacity(),1);
  bytes=payload_bound(bytes,sparse_state.capacity(),1);
  const uint64_t sparse_words[]{sparse_heap.capacity(),sparse_visited.capacity(),sparse_heads.capacity()};
  for(const auto count:sparse_words)bytes=payload_bound(bytes,count,sizeof(uint64_t));
  bytes=payload_bound(bytes,sparse_values.capacity(),sizeof(sparse_cell));
  bytes=payload_bound(bytes,sparse_deltas.capacity(),sizeof(sparse_delta));
  bytes=payload_bound(bytes,sparse_updates.capacity(),sizeof(sparse_entry));
  bytes=payload_bound(bytes,cohort.payload_bytes(),1);
  return bytes;
}
bool scan_index::evaluate(const working_tree& tree,const spr_result& move,const fitch_options& algorithm,
    memory_budget& scratch,bool include_cache,working_fitch_index_metrics& observed,
    uint64_t& out_score,uint64_t& out_ua,error& err,scan_index* promotion,
    working_fitch_index_promotion_metrics* promotion_metrics,query_scratch* reusable,
    uint64_t expected_score,uint64_t expected_ua,ogi::stop_token cancellation,const source_cohort* cohort) const noexcept {
  timer elapsed{observed.query_ns};
  if (!increase(observed.query_attempts,1,err)) return false;
  if(algorithm.support_cache_rows>fitch_support_cache_capacity)
    return fail(err,errc::invalid_graph,0,"scan Fitch support cache rows must be 0..16");
  const auto nodes=order_.size(),sites=sites_.size(); uint64_t work{};
  if (!ready_ || tree.source()!=source_ || !tree.usable() || !tree.trial_pending() ||
      algorithm.trial_scoring!=preparation_algorithm_.trial_scoring||
      !algorithm.tile_sites || sites>algorithm.max_active_sites)
    return fail(err,errc::invalid_graph,0,"scan Fitch query needs its own pending trial");
  if (!checked_mul(tree.live_node_count(),sites,work) || work>algorithm.max_node_site_work)
    return fail(err,errc::resource_limit,0,"scan Fitch trial exceeds one-pass node-site work limit");
  if (move.new_parent>=tree.node_slots() || !tree.node_at(move.new_parent).active || move.new_parent<dense_.size())
    return fail(err,errc::invalid_graph,move.new_parent,"scan Fitch graft is not a fresh trial node");
  query_scratch local{scratch};auto& storage=reusable?*reusable:local;
  auto& marked=storage.marked;auto& cells=storage.cells;auto& pending=storage.pending;
  auto& touched=storage.touched;auto& queue=storage.queue;auto& support=storage.support;auto& row_costs=storage.row_costs;
  auto& patches=storage.patches;auto& old_patch_masks=storage.old_patch_masks;
  uint64_t peak_payload{};
  struct account {
    const scan_index& owner; working_fitch_index_metrics& out; bool include_cache;
    query_scratch& storage;memory_budget& memory;uint64_t allocations;uint64_t& peak;
    ~account() {
      auto bytes=storage.payload_bytes();if(peak>bytes)bytes=peak;
      if (bytes>out.query_workspace_bytes) out.query_workspace_bytes=bytes;
      if (include_cache) bytes=payload_bound(bytes,owner.retained_payload_bytes(),1);
      if (bytes>out.workspace_bytes) out.workspace_bytes=bytes;
      out.scratch_allocations=payload_bound(out.scratch_allocations,memory.allocation_count()-allocations,1);
      // Includes inactive suppressed rows omitted from the Kahn queue. Run on
      // every exit, including failed growth after marking a partial closure.
      for(const auto at:storage.touched){storage.marked[size_t(at)]=0;storage.pending[size_t(at)]=0;}
      out.scratch_reset_entries=payload_bound(out.scratch_reset_entries,storage.touched.size(),2);
      storage.touched.clear();storage.queue.clear();storage.patches.clear();storage.old_patch_masks.clear();
    }
  } accounting{*this,observed,include_cache,storage,scratch,scratch.allocation_count(),peak_payload};
  if (nodes==__SIZE_MAX__) return fail(err,errc::overflow,0,"scan Fitch dirty node range overflows");
  const auto limit=nodes+1;
  // Row-keyed scratch follows the index's already admitted fixed growth plan,
  // plus the existing virtual graft row. Stable node IDs use dense_ instead.
  const auto planned_rows=costs_.capacity()>limit?costs_.capacity():limit;
  const auto growth=[&](auto& entries,size_t count,bool resizing) noexcept {
    const auto previous=entries.capacity();
    const bool okay=resizing?entries.resize(count,err):entries.reserve(count,err);
    auto bytes=storage.payload_bytes();
    // buffer growth holds the old allocation until the new one is filled.
    if(entries.capacity()>previous)bytes=payload_bound(bytes,previous,sizeof(*entries.data()));
    if(bytes>peak_payload)peak_payload=bytes;
    return okay;
  };
  const auto initialize=[&](auto& entries) noexcept {
    const auto before=entries.size();
    if(!growth(entries,planned_rows,false)||!growth(entries,limit,true))return false;
    if(entries.size()>before)observed.scratch_initialized_entries=payload_bound(observed.scratch_initialized_entries,entries.size()-before,1);
    return true;
  };
  if(!initialize(marked)||!initialize(pending))return false;
  uint64_t patch_limit{};uint64_t patch_begin[fitch_support_cache_capacity]{},patch_count[fitch_support_cache_capacity]{};
  if(!support_rows_.empty()){
    if(move.removed_count>4||move.new_count>4)
      return fail(err,errc::invalid_graph,0,"scan Fitch support delta has invalid edge counts");
    if(!checked_add(nodes,8,patch_limit)||patch_limit>__SIZE_MAX__/sizeof(support_patch))
      return fail(err,errc::overflow,0,"scan Fitch support delta range overflows");
    for(uint32_t i=0;i<move.removed_count;++i){
      if(move.removed_edges[i]>=tree.edge_slots()||tree.edge_at(move.removed_edges[i]).active)
        return fail(err,errc::invalid_graph,0,"scan Fitch support delta needs removed baseline edges");
      for(uint32_t j=0;j<i;++j)if(move.removed_edges[i]==move.removed_edges[j])
        return fail(err,errc::invalid_graph,0,"scan Fitch support delta repeats a removed edge");
    }
    for(uint32_t i=0;i<move.new_count;++i){
      if(move.new_edges[i]>=tree.edge_slots()||!tree.edge_at(move.new_edges[i]).active)
        return fail(err,errc::invalid_graph,0,"scan Fitch support delta needs active new edges");
      for(uint32_t j=0;j<i;++j)if(move.new_edges[i]==move.new_edges[j])
        return fail(err,errc::invalid_graph,0,"scan Fitch support delta repeats a new edge");
    }
  }
  const auto cache_slot=[&](uint64_t at) noexcept {
    size_t slot{};
    while(slot<support_rows_.size()&&support_rows_[slot]!=at)++slot;
    return slot;
  };
  const auto patch=[&](uint64_t child,uint8_t mode) noexcept {
    if(patches.size()==patches.capacity()){
      const auto capacity=patches.capacity();
      if(capacity>=patch_limit)return fail(err,errc::invalid_graph,0,"scan Fitch support deltas exceed their bound");
      const auto next=capacity?(capacity>patch_limit-capacity?patch_limit:capacity*2):(patch_limit<16?patch_limit:uint64_t{16});
      if(!growth(patches,size_t(next),false))return false;
    }
    return patches.push({child,mode},err);
  };
  const auto touch=[&](uint64_t at) noexcept {
    if(marked[size_t(at)])return true;
    if(touched.size()==touched.capacity()){
      const auto capacity=touched.capacity();
      if(capacity>=limit)return fail(err,errc::invalid_graph,at,"scan Fitch touched range exceeds its baseline");
      const auto next=capacity?(capacity>limit-capacity?limit:capacity*2):(limit<16?limit:size_t(16));
      if(!growth(touched,next,false))return false;
    }
    // A failed append never leaves an unrecorded dirty entry.
    if(!touched.push(at,err))return false;
    marked[size_t(at)]=1;return true;
  };
  const auto key=[&](uint64_t id,uint64_t& out) noexcept {
    if (id==move.new_parent) { out=nodes; return true; }
    if (id>=dense_.size() || !dense_[size_t(id)])
      return fail(err,errc::invalid_graph,id,"scan Fitch trial contains an unknown active node");
    out=dense_[size_t(id)]-1; return true;
  };
  const auto old_path=[&](uint64_t id) noexcept {
    for (size_t steps=0;id!=spr_no_id;++steps) {
      if(!increase(observed.ancestor_visits,1,err))return false;
      if(cancellation.stop_requested()){observed.query_cancelled=true;
        return fail(err,errc::unsupported,id,"Fitch ancestor preparation cancelled");}
      if (steps>nodes || id>=dense_.size() || !dense_[size_t(id)])
        return fail(err,errc::invalid_graph,id,"scan Fitch original ancestor path is invalid");
      const auto at=dense_[size_t(id)]-1;
      if (marked[size_t(at)]) return true;
      if(!touch(at))return false;
      id=parents_[size_t(at)];
    }
    return true;
  };
  const bool prepared_sparse=cohort&&algorithm.trial_scoring==fitch_trial_scoring::sparse&&!promotion;
  if(prepared_sparse){
    if(!cohort->ready||cohort->index!=this||cohort->tree!=&tree||cohort->epoch!=epoch_||
       cohort->src!=move.src||cohort->parent!=move.old_parent||cohort->suppressed!=move.suppressed||
       cohort->bridge!=move.bridge_child||cohort->ancestors.size()!=cohort->parent_rows.size())
      return fail(err,errc::invalid_graph,move.src,"scan Fitch source-removal basis is stale");
    for(const auto row:cohort->ancestors){
      if(cancellation.stop_requested()){observed.query_cancelled=true;
        return fail(err,errc::unsupported,row,"Fitch source dependency preparation cancelled");}
      if(row>=nodes||!touch(row))return false;
    }
    if(!old_path(move.old_destination_parent)||!touch(nodes))return false;
  }else if(!old_path(move.old_parent)||!old_path(move.old_destination_parent))return false;
  for (uint64_t id=prepared_sparse?spr_no_id:move.new_parent,steps=0;id!=spr_no_id;++steps) {
    if(!increase(observed.ancestor_visits,1,err))return false;
    if(cancellation.stop_requested()){observed.query_cancelled=true;
      return fail(err,errc::unsupported,id,"Fitch current ancestor preparation cancelled");}
    uint64_t at{};
    if (steps>tree.live_node_count() || !key(id,at) || !tree.node_at(id).active)
      return fail(err,errc::invalid_graph,id,"scan Fitch current ancestor path is invalid");
    if(!touch(at))return false;
    const auto edge=tree.node_at(id).parent_edge;
    if (edge==spr_no_id) { if (id!=tree.root()) return fail(err,errc::invalid_graph,id,"scan Fitch ancestor misses UA"); break; }
    if (edge>=tree.edge_slots() || !tree.edge_at(edge).active) return fail(err,errc::invalid_graph,edge,"scan Fitch ancestor edge is invalid");
    id=tree.edge_at(edge).parent;
  }
  if(!growth(queue,touched.size(),false))return false;
  uint64_t old_cost{},dirty{};
  // Touched order need not be dense-ID order: integer child support and costs
  // are commutative, and Kahn dependencies still determine bottom-up readiness.
  size_t removal_index{};
  for (const auto at:touched) {
    const bool removal_row=prepared_sparse&&removal_index<cohort->ancestors.size()&&at==cohort->ancestors[removal_index];
    const auto removal_parent=removal_row?cohort->parent_rows[removal_index++]:spr_no_id;
    if (at<nodes && !checked_add(old_cost,costs_[at],old_cost)) return fail(err,errc::overflow,at,"scan Fitch old cost sum overflows");
    const auto id=at==nodes?move.new_parent:order_[at];
    if (!tree.node_at(id).active) {
      if (!move.suppressed || id!=move.old_parent) return fail(err,errc::invalid_graph,id,"scan Fitch unexpected removed baseline node");
      continue;
    }
    if (tree.node_at(id).kind==node_kind::leaf) return fail(err,errc::invalid_graph,id,"scan Fitch dirty path contains a leaf");
    ++dirty; uint64_t children{};const auto slot=cache_slot(at);
    if(prepared_sparse){
      if(!increase(observed.parent_dependency_visits,1,err))return false;
      const auto edge=tree.node_at(id).parent_edge;
      uint64_t parent=spr_no_id;
      if(edge!=spr_no_id){
        if(edge>=tree.edge_slots()||!tree.edge_at(edge).active||tree.edge_at(edge).child!=id||
           !key(tree.edge_at(edge).parent,parent)||!marked[size_t(parent)])
          return fail(err,errc::invalid_graph,id,"scan Fitch sparse current parent dependency is invalid");
      }else if(id!=tree.root())return fail(err,errc::invalid_graph,id,"scan Fitch sparse closure has a second root");
      if(removal_row){
        // A legal destination can itself lie on the cached source closure.
        // Only the actual graft endpoint replaces that baseline parent.
        if(parent!=removal_parent&&!(id==move.dst&&parent==nodes))
          return fail(err,errc::invalid_graph,id,"scan Fitch source dependency changed outside its exact suppression");
      }
      if(parent!=spr_no_id)++pending[size_t(parent)];
      continue;
    }
    if(slot<support_rows_.size()){
      patch_begin[slot]=patches.size();
      for(uint32_t i=0;i<move.removed_count;++i){const auto& edge=tree.edge_at(move.removed_edges[i]);
        if(edge.parent!=id)continue;
        uint64_t child{};if(!key(edge.child,child))return false;
        if(child>=nodes)return fail(err,errc::invalid_graph,edge.child,"scan Fitch removed child is not in the baseline");
        if(!patch(child,0))return false;
      }
    }
    for (auto edge=tree.node_at(id).first_child;edge!=spr_no_id;edge=tree.edge_at(edge).next) {
      if(!increase(observed.topology_edge_visits,1,err))return false;
      if (edge>=tree.edge_slots() || ++children>tree.live_edge_count() || !tree.edge_at(edge).active || tree.edge_at(edge).parent!=id)
        return fail(err,errc::invalid_graph,edge,"scan Fitch dirty adjacency is invalid");
      uint64_t child{}; if (!key(tree.edge_at(edge).child,child)) return false;
      if(!tree.node_at(tree.edge_at(edge).child).active)
        return fail(err,errc::invalid_graph,edge,"scan Fitch dirty child is inactive");
      if (marked[size_t(child)]) ++pending[at];
      if(slot<support_rows_.size()){
        bool added{};for(uint32_t i=0;i<move.new_count;++i)added=added||edge==move.new_edges[i];
        // Added edges already use the current mask; never correct them twice.
        if(added){if(!patch(child,1))return false;}
        else if(marked[size_t(child)]){if(!patch(child,2))return false;}
      }
    }
    if(slot<support_rows_.size())patch_count[slot]=patches.size()-patch_begin[slot];
    if (children!=tree.node_at(id).child_count) return fail(err,errc::invalid_graph,id,"scan Fitch dirty degree differs");
    if (!pending[at] && !queue.push(at,err)) return false;
  }
  if(prepared_sparse)for(const auto at:touched){const auto id=at==nodes?move.new_parent:order_[size_t(at)];
    if(tree.node_at(id).active&&!pending[size_t(at)]&&!queue.push(at,err))return false;}
  for (size_t head=0;head<queue.size();++head) {
    const auto at=queue[head],id=at==nodes?move.new_parent:order_[size_t(at)];
    pending[size_t(at)]=head+1; // Reuse the completed dependency count as tile row.
    const auto edge=tree.node_at(id).parent_edge;
    if (edge==spr_no_id) continue;
    uint64_t parent{};
    if (edge>=tree.edge_slots() || !key(tree.edge_at(edge).parent,parent) || !marked[size_t(parent)] || !pending[size_t(parent)])
      return fail(err,errc::invalid_graph,id,"scan Fitch dirty ancestors are not closed");
    if (!--pending[size_t(parent)] && !queue.push(parent,err)) return false;
  }
  if (queue.size()!=dirty || tree.root()!=order_[0] || !marked[0] || old_cost>score_)
    return fail(err,errc::invalid_graph,0,"scan Fitch dirty topology or baseline costs disagree");
  if (!increase(observed.affected_nodes,dirty,err)) return false;
  if(algorithm.trial_scoring==fitch_trial_scoring::sparse){
    // Keep these lazy: source-search lanes never need pending-trial DP maps.
    // Account old/new allocation overlap here, before evaluate_sparse resizes
    // only the logical live prefix through the virtual graft row.
    if(!growth(storage.sparse_state,planned_rows,false)||!growth(storage.sparse_heads,planned_rows,false)||
       !growth(storage.sparse_values,planned_rows,false)||(promotion&&!growth(row_costs,planned_rows,false)))return false;
    return evaluate_sparse(tree,move,scratch,observed,out_score,out_ua,err,promotion,promotion_metrics,storage,
      expected_score,expected_ua,cancellation,prepared_sparse?cohort:nullptr,algorithm.numeric_source_removal);
  }
  const uint64_t width=algorithm.tile_sites<sites?algorithm.tile_sites:sites; uint64_t cell_count{},support_count{};
  if (!checked_mul(dirty,width,cell_count) || cell_count>__SIZE_MAX__ ||
      !checked_mul(width,4,support_count) || support_count>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"scan Fitch dirty tile workspace overflows");
  if (!growth(cells,size_t(cell_count),true) || !growth(support,size_t(support_count),true)) return false;
  if(promotion){
    if(!promotion_metrics||promotion!=this)return false;
    // Costs accumulate within one dirty pass, never across promotions. This
    // clears only dirty rows, while dense marked/dependency storage survives.
    row_costs.clear();if(!growth(row_costs,queue.size(),true))return false;
    if(!support_rows_.empty()){
      uint64_t snapshots{};
      if(!checked_mul(patches.size(),width,snapshots)||snapshots>__SIZE_MAX__)
        return fail(err,errc::overflow,0,"scan Fitch old support patch tile overflows");
      if(!growth(old_patch_masks,size_t(snapshots),true))return false;
    }
  }
  const auto promoted_row=[&](uint64_t at) noexcept {
    return at==nodes&&move.suppressed?dense_[size_t(move.old_parent)]-1:at;
  };
  uint64_t new_cost{},new_ua{};
  for (uint64_t begin=0;begin<sites;) {
    if(cancellation.stop_requested()){observed.query_cancelled=true;
      return fail(err,errc::unsupported,begin,"dense Fitch control cancelled at a site boundary");}
    const uint64_t tile=width<sites-begin?width:sites-begin;
    // Promotion writes masks bottom-up. Preserve every old contribution before
    // a surviving child or a reused suppressed row can overwrite its mask.
    if(promotion)for(size_t p=0;p<patches.size();++p)if(patches[p].mode!=1){
      const auto child=patches[p].child;
      if(child>=nodes)return fail(err,errc::invalid_graph,child,"scan Fitch old support patch has no baseline row");
      ogi::magic::memcpy(old_patch_masks.data()+p*size_t(width),masks_.data()+size_t(child)*sites+size_t(begin),size_t(tile));
      scratch.note_copy(tile);if(!increase(promotion_metrics->support_cache_old_mask_bytes,tile,err))return false;
    }
    for (size_t row=0;row<queue.size();++row) {
      const auto at=queue[row],id=at==nodes?move.new_parent:order_[size_t(at)];
      const auto& node=tree.node_at(id); auto* output=cells.data()+row*size_t(width);
      if (!increase(observed.node_site_cells,tile,err)) return false;
      const auto slot=cache_slot(at);
      if(slot<support_rows_.size()){
        const auto bytes=size_t(tile)*4*sizeof(uint64_t);
        ogi::magic::memcpy(support.data(),support_cache_.data()+(size_t(support_planes_[slot])*sites+size_t(begin))*4,bytes);scratch.note_copy(bytes);
        if(!increase(observed.support_cache_query_cells,tile,err))return false;
        for(uint64_t i=0;i<patch_count[slot];++i){const auto& delta=patches[size_t(patch_begin[slot]+i)];
          const auto child=delta.child;const bool current=delta.mode!=0,previous=delta.mode!=1;
          const bool changed=current&&marked[size_t(child)];
          if(changed&&(!pending[size_t(child)]||pending[size_t(child)]>row))
            return fail(err,errc::invalid_graph,child,"scan Fitch support child is not before its parent");
          const auto reads=tile*(uint64_t(previous)+uint64_t(current));
          if(!increase(observed.edge_site_cells,reads,err)||!increase(observed.support_cache_delta_cells,reads,err))return false;
          for(uint64_t site=0;site<tile;++site){auto* counts=support.data()+size_t(site*4);
            const auto old_mask=previous?(promotion?old_patch_masks[size_t(patch_begin[slot]+i)*size_t(width)+size_t(site)]:
              masks_[size_t(child)*sites+size_t(begin+site)]):uint8_t{};
            const auto new_mask=current?(changed?cells[(size_t(pending[size_t(child)])-1)*size_t(width)+size_t(site)]:
              masks_[size_t(child)*sites+size_t(begin+site)]):uint8_t{};
            for(unsigned base=0;base<4;++base){
              if(old_mask&(1U<<base)){
                if(!counts[base])return fail(err,errc::invalid_graph,at,"scan Fitch cached child support underflows");
                --counts[base];
              }
              if((new_mask&(1U<<base))&&!increase(counts[base],1,err))return false;
            }
          }
        }
      }else{
      for (uint64_t i=0;i<tile*4;++i) support[size_t(i)]=0;
      for (auto edge=node.first_child;edge!=spr_no_id;edge=tree.edge_at(edge).next) {
        uint64_t child{}; const auto child_id=tree.edge_at(edge).child;
        if (!key(child_id,child)) return false;
        if (!tree.node_at(child_id).active) return fail(err,errc::invalid_graph,child_id,"scan Fitch dirty child is inactive");
        if (!increase(observed.edge_site_cells,tile,err)) return false;
        const bool changed=marked[size_t(child)]!=0;
        if (changed && (!pending[size_t(child)] || pending[size_t(child)]>row))
          return fail(err,errc::invalid_graph,child_id,"scan Fitch dirty child is not before its parent");
        for (uint64_t site=0;site<tile;++site) {
          const auto mask=changed?cells[(size_t(pending[size_t(child)])-1)*size_t(width)+size_t(site)]
            :masks_[size_t(child)*sites+size_t(begin+site)];
          auto* counts=support.data()+size_t(site*4);
          for (unsigned base=0;base<4;++base) counts[base]+=uint64_t((mask&(1U<<base))!=0);
        }
      }
      }
      for (uint64_t site=0;site<tile;++site) {
        int32_t fixed=-1;
        if (id==tree.root()) {
          const auto mask=masks_[size_t(begin+site)];
          if (!mask || (mask&(mask-1))) return fail(err,errc::invalid_graph,id,"scan Fitch cached UA mask is not fixed");
          fixed=int32_t(__builtin_ctz(unsigned(mask)));
        }
        const auto cell=combine_children(support.data()+size_t(site*4),node.child_count,fixed);
        output[size_t(site)]=cell.mask;
        if (!increase(new_cost,cell.cost,err) || (fixed>=0 && !increase(new_ua,cell.cost,err))) return false;
        if(promotion&&!increase(row_costs[row],cell.cost,err))return false;
      }
      if(promotion){
        ogi::magic::memcpy(promotion->masks_.data()+size_t(promoted_row(at))*sites+size_t(begin),output,size_t(tile));
        scratch.note_copy(tile);if(!increase(promotion_metrics->mask_write_bytes,tile,err))return false;
        if(slot<support_rows_.size()){
          const auto bytes=size_t(tile)*4*sizeof(uint64_t);
          ogi::magic::memcpy(promotion->support_cache_.data()+(size_t(support_planes_[slot])*sites+size_t(begin))*4,support.data(),bytes);
          scratch.note_copy(bytes);if(!increase(promotion_metrics->support_cache_write_cells,tile,err))return false;
        }
      }
    }
    begin+=tile;
  }
  uint64_t total{};
  if (!checked_add(score_-old_cost,new_cost,total) || !increase(observed.queries,1,err))
    return fail(err,errc::overflow,0,"scan Fitch candidate score overflows");
  if(promotion)for(size_t row=0;row<queue.size();++row){
    const auto at=queue[row],id=at==nodes?move.new_parent:order_[size_t(at)];
    const auto target=promoted_row(at);promotion->costs_[size_t(target)]=row_costs[row];
    const auto edge=tree.node_at(id).parent_edge;const auto value=edge==spr_no_id?spr_no_id:tree.edge_at(edge).parent;
    if(promotion->parents_[size_t(target)]!=value){promotion->parents_[size_t(target)]=value;++promotion_metrics->parent_writes;}
  }
  out_score=total; out_ua=new_ua; err={}; return true;
}
} // namespace working_fitch_detail

}  // namespace ogi_phylo
