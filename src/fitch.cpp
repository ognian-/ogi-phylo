#include <ogi_phylo/fitch.hpp>
#include <ogi/type_traits.hpp>
#include "fitch_verify_internal.hpp"
#include "fitch_generate_internal.hpp"

namespace ogi_phylo {
namespace {

void elapsed_add(uint64_t& value, uint64_t amount) noexcept {
  value = amount > __UINT64_MAX__ - value ? __UINT64_MAX__ : value + amount;
}
struct timer {
  uint64_t& elapsed;
  uint64_t started{clock_ns()};
  ~timer() { elapsed_add(elapsed, clock_ns() - started); }
};
bool increase(uint64_t& value, uint64_t amount, error& err) noexcept {
  if (!checked_add(value, amount, value))
    return fail(err, errc::overflow, 0, "Fitch observation or score overflow");
  return true;
}
void add_genome_work(genome_work& total, const genome_work& part) noexcept {
  elapsed_add(total.branch_visits, part.branch_visits); elapsed_add(total.leaf_visits, part.leaf_visits);
  elapsed_add(total.shared_subtrees_skipped, part.shared_subtrees_skipped);
  elapsed_add(total.shared_entries_skipped, part.shared_entries_skipped);
}
struct aggregate_projection_work {
  genome_work& total;
  const fitch_projection_metrics& leaves;
  const fitch_projection_metrics* candidate{};
  ~aggregate_projection_work() {
    add_genome_work(total, leaves.genome);
    if (candidate) add_genome_work(total, candidate->genome);
  }
};
int32_t reference_base(const graph& g, int32_t position) noexcept {
  switch (g.strings[g.reference_sequence.offset + uint64_t(position - 1)]) {
    case 'A': case 'a': return 0;
    case 'C': case 'c': return 1;
    case 'G': case 'g': return 2;
    case 'T': case 't': return 3;
    default: return 0; // The same concrete projection as normal reconstruction.
  }
}
bool same_text_ref(text_ref left, text_ref right) noexcept {
  return left.offset == right.offset && left.size == right.size;
}
bool same_weight(float left, float right) noexcept {
  return ogi::bit_cast<uint32_t>(left) == ogi::bit_cast<uint32_t>(right);
}
bool same_node_payload(const node& left, const node& right) noexcept {
  return left.source_id == right.source_id && left.kind == right.kind &&
    same_text_ref(left.label, right.label) && same_text_ref(left.compat_sample, right.compat_sample) &&
    left.compat_sample_present == right.compat_sample_present &&
    left.samples_begin == right.samples_begin && left.sample_count == right.sample_count &&
    left.annotations_begin == right.annotations_begin && left.annotation_count == right.annotation_count &&
    left.outgoing_begin == right.outgoing_begin && left.outgoing_count == right.outgoing_count &&
    left.incoming_begin == right.incoming_begin && left.incoming_count == right.incoming_count;
}
bool options_valid(const load_options& options, const fitch_options& algorithm,
                   const graph& source, error& err) noexcept {
  if (!options.memory || !options.workers || options.workers > 256 || !algorithm.tile_sites)
    return fail(err, errc::resource_limit, 0, "Fitch needs a private budget, workers and positive tile width");
  if (algorithm.genome_access != fitch_genome_access::point && algorithm.genome_access != fitch_genome_access::stream &&
      algorithm.genome_access != fitch_genome_access::stream_events && algorithm.genome_access != fitch_genome_access::stream_bulk)
    return fail(err, errc::invalid_graph, 0, "Fitch genome projection policy is invalid");
  if (algorithm.emission != fitch_emission::two_pass && algorithm.emission != fitch_emission::transition_journal)
    return fail(err, errc::invalid_graph, 0, "Fitch emission policy is invalid");
  if (options.memory == source.memory)
    return fail(err, errc::invalid_graph, 0, "Fitch query budget must be distinct from the frozen source budget");
  if (source.nodes.size() > options.max_nodes || source.edges.size() > options.max_edges)
    return fail(err, errc::resource_limit, 0, "Fitch source exceeds graph limits");
  return true;
}

struct projection_cursor {
  genome_cursor cursor{};
  genome_entry lookahead{};
  uint64_t node{};
  bool ready{};
};
using transition = fitch_generate_detail::transition;
bool advance(projection_cursor& cursor, const genome_store& storage,
             fitch_projection_metrics& observed, error& err) noexcept {
  if (!increase(observed.cursor_advances, 1, err)) return false;
  cursor.ready = storage.next(cursor.cursor, cursor.lookahead, &observed.genome);
  return !cursor.ready || increase(observed.cursor_entries, 1, err);
}
bool start_cursor(projection_cursor& cursor, const graph& source, uint64_t node,
                  fitch_projection_metrics& observed, error& err) noexcept {
  cursor.node = node; cursor.cursor = source.genome_storage.begin(source.nodes[node].genome);
  return increase(observed.cursor_initializations, 1, err) && advance(cursor, source.genome_storage, observed, err);
}
bool project_cursor(projection_cursor& cursor, const genome_store& storage, int32_t position,
                    int32_t reference, int32_t& base, fitch_projection_metrics& observed,
                    error& err) noexcept {
  if (!increase(observed.cells, 1, err)) return false;
  while (cursor.ready && cursor.lookahead.position < position)
    if (!advance(cursor, storage, observed, err)) return false;
  base = reference;
  if (cursor.ready && cursor.lookahead.position == position) {
    base = cursor.lookahead.base;
    if (!advance(cursor, storage, observed, err)) return false;
  }
  return true;
}

struct workspace {
  memory_budget& memory;
  buffer<uint8_t> bitmap;
  buffer<int32_t> sites;
  const buffer<int32_t>* borrowed_sites{};
  const buffer<int32_t>& positions() const noexcept { return borrowed_sites ? *borrowed_sites : sites; }
  buffer<uint8_t> cells;
  buffer<uint64_t> support;
  buffer<uint8_t> references;
  buffer<uint8_t> reference_masks;
  buffer<uint64_t> edge_counts;
  buffer<projection_cursor> leaf_cursors, candidate_cursors;
  buffer<transition> journal;
  fitch_genome_access access{fitch_genome_access::point};
  uint64_t width{};
  uint64_t& peak;

  workspace(memory_budget& budget, uint64_t& observed) noexcept
      : memory{budget}, bitmap{budget, true}, sites{budget, true}, cells{budget, true},
        support{budget, true}, references{budget, true}, reference_masks{budget, true}, edge_counts{budget, true},
        leaf_cursors{budget, true}, candidate_cursors{budget, true}, journal{budget, true}, peak{observed} {}

  bool observe(error& err) noexcept {
    uint64_t bytes{}, amount{};
    if (!checked_add(uint64_t(bitmap.capacity()), uint64_t(cells.capacity()), bytes) ||
        !checked_add(bytes, uint64_t(references.capacity()), bytes) ||
        !checked_add(bytes, uint64_t(reference_masks.capacity()), bytes) ||
        !checked_mul(uint64_t(sites.capacity()), sizeof(int32_t), amount) ||
        !checked_add(bytes, amount, bytes) ||
        !checked_mul(uint64_t(support.capacity()), sizeof(uint64_t), amount) ||
        !checked_add(bytes, amount, bytes) ||
        !checked_mul(uint64_t(edge_counts.capacity()), sizeof(uint64_t), amount) ||
        !checked_add(bytes, amount, bytes) ||
        !checked_mul(uint64_t(leaf_cursors.capacity()), sizeof(projection_cursor), amount) ||
        !checked_add(bytes, amount, bytes) ||
        !checked_mul(uint64_t(candidate_cursors.capacity()), sizeof(projection_cursor), amount) ||
        !checked_add(bytes, amount, bytes) ||
        !checked_mul(uint64_t(journal.capacity()), sizeof(transition), amount) ||
        !checked_add(bytes, amount, bytes))
      return fail(err, errc::overflow, 0, "Fitch workspace accounting overflow");
    if (bytes > peak) peak = bytes;
    return true;
  }

  bool discover(const graph& source, bool fixed_boundary, const fitch_options& algorithm,
                uint64_t& active_sites, error& err) noexcept {
    // Division first avoids a reference_length+7 overflow. Validated mutation
    // positions are positive int32 values, but the raw reference may be longer.
    const auto reference_size = source.reference_sequence.size;
    const auto bitmap_bytes = reference_size / 8 + uint64_t(reference_size % 8 != 0);
    if (bitmap_bytes > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "Fitch site bitmap size overflow");
    auto prepared = bitmap.resize(size_t(bitmap_bytes), err);
    if (!observe(err) || !prepared) return false;
    auto include = [&](int32_t position, uint64_t origin) noexcept {
      if (position <= 0 || uint64_t(position) > reference_size)
        return fail(err, errc::invalid_graph, origin, "frozen Fitch source site position changed");
      const auto offset = uint64_t(position - 1);
      const auto bit = uint8_t(1U << (offset % 8));
      auto& byte = bitmap[size_t(offset / 8)];
      if (!(byte & bit)) {
        byte |= bit;
        if (!increase(active_sites, 1, err)) return false;
        if (active_sites > algorithm.max_active_sites)
          return fail(err, errc::resource_limit, origin, "Fitch active-site limit exceeded");
      }
      return true;
    };
    for (uint64_t i = 0; i < source.mutations.size(); ++i)
      if (!include(source.mutations[i].position, i)) return false;
    if (fixed_boundary) {
      auto cursor = source.genome_storage.begin(source.nodes[source.root].genome); genome_entry entry{};
      while (source.genome_storage.next(cursor, entry)) if (!include(entry.position, source.root)) return false;
    }
    uint64_t work{}, actual_work{};
    if (!checked_mul(source.nodes.size(), active_sites, work) ||
        !checked_mul(work, 2, actual_work))
      return fail(err, errc::overflow, 0, "Fitch node-site work overflow");
    if (work > algorithm.max_node_site_work)
      return fail(err, errc::resource_limit, 0, "Fitch one-pass node-site work limit exceeded");
    if (active_sites > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "Fitch active-site list size overflow");
    prepared = sites.reserve(size_t(active_sites), err);
    if (!observe(err) || !prepared) return false;
    // No byte beyond INT32_MAX can contain a set bit: mutation positions have
    // this signed domain. Still retain the full checked bitmap charge above.
    const auto scanned = reference_size < uint64_t(__INT32_MAX__) ? reference_size : uint64_t(__INT32_MAX__);
    for (uint64_t offset = 0; offset < scanned; ++offset)
      if ((bitmap[size_t(offset / 8)] & (1U << (offset % 8))) &&
          !sites.push(int32_t(offset + 1), err)) return false;
    if (sites.size() != active_sites)
      return fail(err, errc::invalid_graph, 0, "Fitch active-site discovery count changed");
    bitmap = buffer<uint8_t>{memory, true};
    return true;
  }

  bool prepare(const graph& source, const fitch_options& algorithm, uint64_t leaves,
               fitch_projection_metrics& leaf_projection, fitch_projection_metrics* candidate_projection,
               error& err) noexcept {
    access = algorithm.genome_access;
    width = algorithm.tile_sites < uint64_t(positions().size()) ? algorithm.tile_sites : uint64_t(positions().size());
    uint64_t cell_count{}, support_count{};
    if (!checked_mul(source.nodes.size(), width, cell_count) || cell_count > __SIZE_MAX__ ||
        !checked_mul(width, 4, support_count) || support_count > __SIZE_MAX__ ||
        source.edges.size() > __SIZE_MAX__ || width > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "Fitch tile or edge workspace size overflow");
    const auto prepared = cells.resize(size_t(cell_count), err) && support.resize(size_t(support_count), err) &&
      references.resize(size_t(width), err) && edge_counts.resize(size_t(source.edges.size()), err);
    if (!observe(err) || !prepared) return false;
    if (access == fitch_genome_access::point || positions().empty()) return true;
    if (leaves > __SIZE_MAX__ || source.nodes.size() > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "Fitch projection cursor count overflow");
    leaf_projection.cursor_record_bytes = sizeof(projection_cursor);
    auto allocated = leaf_cursors.resize(size_t(leaves), err);
    leaf_projection.cursor_capacity = leaf_cursors.capacity();
    if (!checked_mul(leaf_projection.cursor_capacity, sizeof(projection_cursor), leaf_projection.cursor_workspace_bytes))
      return fail(err, errc::overflow, 0, "Fitch leaf cursor payload overflow");
    if (!observe(err) || !allocated) return false;
    if (access == fitch_genome_access::stream_bulk && leaves) {
      allocated = reference_masks.resize(size_t(width), err);
      leaf_projection.reference_template_bytes = reference_masks.capacity();
      if (!observe(err) || !allocated) return false;
    }
    if (!candidate_projection) return true;
    candidate_projection->cursor_record_bytes = sizeof(projection_cursor);
    allocated = candidate_cursors.resize(size_t(source.nodes.size()), err);
    candidate_projection->cursor_capacity = candidate_cursors.capacity();
    if (!checked_mul(candidate_projection->cursor_capacity, sizeof(projection_cursor), candidate_projection->cursor_workspace_bytes))
      return fail(err, errc::overflow, 0, "Fitch candidate cursor payload overflow");
    return observe(err) && allocated;
  }

  bool start_leaves(const graph& source, fitch_projection_metrics& observed, error& err, uint64_t first = 0) noexcept {
    if (access == fitch_genome_access::point || positions().empty()) return true;
    size_t leaf{};
    for (uint64_t id = 0; id < source.nodes.size(); ++id)
      if (id != source.root && source.nodes[id].kind == node_kind::leaf) {
        if (leaf == leaf_cursors.size()) return fail(err, errc::invalid_graph, id, "Fitch source leaf count changed");
        auto& cursor = leaf_cursors[leaf++];
        if (!start_cursor(cursor, source, id, observed, err)) return false;
        while (first < positions().size() && cursor.ready && cursor.lookahead.position < positions()[size_t(first)])
          if (!advance(cursor, source.genome_storage, observed, err)) return false;
      }
    return leaf == leaf_cursors.size() || fail(err, errc::invalid_graph, 0, "Fitch source leaf count changed");
  }

  bool project_leaves(const graph& source, uint64_t begin, uint64_t tile,
                      fitch_projection_metrics& observed, error& err) noexcept {
    timer projected{observed.tile_projection_ns};
    if (access == fitch_genome_access::stream_bulk) {
      if (leaf_cursors.empty()) return true;
      for (uint64_t site = 0; site < tile; ++site)
        reference_masks[size_t(site)] = uint8_t(1U << references[size_t(site)]);
      const auto first = positions()[size_t(begin)], last = positions()[size_t(begin + tile - 1)];
      for (size_t leaf = 0; leaf < leaf_cursors.size(); ++leaf) {
        auto& cursor = leaf_cursors[leaf]; auto* masks = cells.data() + size_t(cursor.node * width);
        memcpy(masks, reference_masks.data(), size_t(tile));
        if (!increase(observed.reference_fill_cells, tile, err) ||
            !increase(observed.reference_fill_bytes, tile, err)) return false;
        uint64_t confirmed{};
        while (cursor.ready && cursor.lookahead.position <= last) {
          const auto entry = cursor.lookahead;
          if (entry.position < first)
            return fail(err, errc::invalid_graph, cursor.node, "Fitch bulk leaf entry precedes active tile");
          // Active coordinates need not be contiguous. Search ONLY this tile;
          // never silently skip an entry absent from the frozen active set.
          uint64_t low = confirmed, high = tile;
          while (low < high) {
            const auto middle = low + (high - low) / 2;
            if (positions()[size_t(begin + middle)] < entry.position) low = middle + 1; else high = middle;
          }
          // Ordered lookahead proves the preceding initialized gap really is
          // reference, even if this next entry itself fails validation below.
          if (!increase(observed.cells, low - confirmed, err)) return false;
          if (low == tile || positions()[size_t(begin + low)] != entry.position)
            return fail(err, errc::invalid_graph, cursor.node, "Fitch bulk leaf entry is outside active sites");
          if (entry.base < 0 || entry.base > 3)
            return fail(err, errc::invalid_graph, cursor.node, "Fitch bulk leaf base is not concrete");
          masks[size_t(low)] = uint8_t(1U << uint32_t(entry.base));
          if (!increase(observed.sparse_overrides, 1, err) || !increase(observed.cells, 1, err)) return false;
          confirmed = low + 1;
          if (!advance(cursor, source.genome_storage, observed, err)) return false;
        }
        // EOF or a strictly later lookahead confirms the remaining tile gap.
        if (!increase(observed.cells, tile - confirmed, err)) return false;
        if (begin + tile == positions().size() && cursor.ready)
          return fail(err, errc::invalid_graph, cursor.node, "Fitch bulk leaf has entries after active sites");
      }
      return true;
    }
    for (size_t leaf = 0; leaf < leaf_cursors.size(); ++leaf) {
      auto& cursor = leaf_cursors[leaf]; auto* masks = cells.data() + size_t(cursor.node * width);
      for (uint64_t site = 0; site < tile; ++site) {
        int32_t base{};
        if (!project_cursor(cursor, source.genome_storage, positions()[size_t(begin + site)], references[size_t(site)],
                            base, observed, err)) return false;
        if (base < 0 || base > 3)
          return fail(err, errc::invalid_graph, cursor.node, "Fitch streamed leaf base is not concrete");
        masks[size_t(site)] = uint8_t(1U << uint32_t(base));
      }
    }
    return true;
  }

  bool start_candidates(const graph& candidate, fitch_projection_metrics& observed, error& err, uint64_t first = 0) noexcept {
    if (access == fitch_genome_access::point || positions().empty()) return true;
    for (uint64_t id = 0; id < candidate.nodes.size(); ++id) {
      auto& cursor = candidate_cursors[size_t(id)];
      if (!start_cursor(cursor, candidate, id, observed, err)) return false;
      while (first < positions().size() && cursor.ready && cursor.lookahead.position < positions()[size_t(first)])
        if (!advance(cursor, candidate.genome_storage, observed, err)) return false;
    }
    return true;
  }

  bool reserve_journal(uint64_t source_bound, uint64_t limit, fitch_journal_metrics& observed,
                       error& err) noexcept {
    observed.limit = limit; observed.record_bytes = sizeof(transition);
    const auto capacity = source_bound < limit ? source_bound : limit;
    uint64_t bytes{};
    if (!checked_mul(capacity, sizeof(transition), bytes) || bytes > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "Fitch transition journal size overflow");
    const bool prepared = journal.reserve(size_t(capacity), err);
    observed.capacity = journal.capacity();
    if (!checked_mul(observed.capacity, sizeof(transition), observed.workspace_bytes))
      return fail(err, errc::overflow, 0, "Fitch transition journal payload overflow");
    return observe(err) && prepared;
  }

  bool contains(int32_t position) const noexcept {
    size_t low{}, high{positions().size()};
    while (low < high) {
      const auto middle = low + (high - low) / 2;
      if (positions()[middle] < position) low = middle + 1; else high = middle;
    }
    return low < positions().size() && positions()[low] == position;
  }

  void release_dp() noexcept {
    bitmap = buffer<uint8_t>{memory, true}; sites = buffer<int32_t>{memory, true};
    cells = buffer<uint8_t>{memory, true}; support = buffer<uint64_t>{memory, true};
    references = buffer<uint8_t>{memory, true}; reference_masks = buffer<uint8_t>{memory, true};
    leaf_cursors = buffer<projection_cursor>{memory, true}; candidate_cursors = buffer<projection_cursor>{memory, true};
  }
  void release() noexcept {
    release_dp(); edge_counts = buffer<uint64_t>{memory, true}; journal = buffer<transition>{memory, true};
  }
};

struct kernel_observations {
  uint64_t& tiles;
  uint64_t& node_site_cells;
  uint64_t& edge_site_cells;
  uint64_t* leaf_lookups;
  genome_work& genome;
  fitch_projection_metrics& leaf_projection;
  // Only events verification requests this hook. Account actual selected
  // cells individually, but call visit_node only for nonreference states.
  uint64_t* sparse_candidate_cells{};
};

// A complete DP pass includes bottom-up optimum masks and top-down concrete
// reconstruction. Each (node,site)/(edge,site) is counted ONCE per complete
// pass, not again for the other traversal. Tiles and both traversals are real.
template<class VisitNode, class VisitChange>
bool run_pass(const graph& source, bool fixed_boundary, workspace& scratch, kernel_observations observed,
              uint64_t& score, uint64_t& ua_score, VisitNode visit_node,
              VisitChange visit_change, error& err, uint64_t first = 0, uint64_t last = __UINT64_MAX__,
              ogi::stop_token stop = {}) noexcept {
  const auto& sites = scratch.positions();
  if (last > sites.size()) last = sites.size();
  if (first > last) return fail(err,errc::invalid_graph,0,"Fitch tile range is invalid");
  uint64_t optimum{}, ua_optimum{};
  if (!scratch.start_leaves(source, observed.leaf_projection, err, first)) return false;
  for (uint64_t begin = first; begin < last;) {
    if (stop.stop_requested()) return fail(err,errc::unsupported,0,"Fitch verification cancelled at a tile boundary");
    const auto remaining = last - begin;
    const auto width = scratch.width < remaining ? scratch.width : remaining;
    if (!increase(observed.tiles, 1, err)) return false;
    for (uint64_t site = 0; site < width; ++site)
      scratch.references[size_t(site)] = uint8_t(reference_base(source, sites[size_t(begin + site)]));
    if (scratch.access != fitch_genome_access::point &&
        !scratch.project_leaves(source, begin, width, observed.leaf_projection, err)) return false;
    for (uint64_t ti = source.nodes.size(); ti-- > 0;) {
      const auto id = source.topological[ti]; const auto& n = source.nodes[id];
      auto* masks = scratch.cells.data() + size_t(id * scratch.width);
      if (!increase(observed.node_site_cells, width, err)) return false;
      if (id != source.root && n.kind == node_kind::leaf) {
        if (scratch.access != fitch_genome_access::point) {
          if (observed.leaf_lookups && !increase(*observed.leaf_lookups, width, err)) return false;
          continue;
        }
        for (uint64_t site = 0; site < width; ++site) {
          bool present{}; int32_t base{};
          if (observed.leaf_lookups && !increase(*observed.leaf_lookups, 1, err)) return false;
          if (!increase(observed.leaf_projection.cells, 1, err) ||
              !increase(observed.leaf_projection.point_lookups, 1, err)) return false;
          if (!source.genome_storage.lookup(n.genome, sites[size_t(begin + site)],
                                            present, base, err, &observed.leaf_projection.genome)) return false;
          if (!present) base = scratch.references[size_t(site)];
          masks[size_t(site)] = uint8_t(1U << uint32_t(base));
        }
        continue;
      }
      for (uint64_t site = 0; site < width * 4; ++site) scratch.support[size_t(site)] = 0;
      for (uint64_t j = 0; j < n.outgoing_count; ++j) {
        const auto child = source.edges[source.outgoing[n.outgoing_begin + j]].child;
        const auto* child_masks = scratch.cells.data() + size_t(child * scratch.width);
        for (uint64_t site = 0; site < width; ++site) {
          const auto mask = child_masks[size_t(site)];
          auto* counts = scratch.support.data() + size_t(site * 4);
          counts[0] += uint64_t((mask & 1U) != 0); counts[1] += uint64_t((mask & 2U) != 0);
          counts[2] += uint64_t((mask & 4U) != 0); counts[3] += uint64_t((mask & 8U) != 0);
        }
      }
      for (uint64_t site = 0; site < width; ++site) {
        const auto* counts = scratch.support.data() + size_t(site * 4);
        if (id == source.root) {
          int32_t base = scratch.references[size_t(site)];
          if (fixed_boundary) {
            bool present{}; int32_t boundary{};
            if (!source.genome_storage.lookup(n.genome, sites[size_t(begin + site)],
                                               present, boundary, err, &observed.genome)) return false;
            if (present) base = boundary;
          }
          masks[size_t(site)] = uint8_t(1U << base);
          const auto cost = n.outgoing_count - counts[base];
          if (!increase(optimum, cost, err) || !increase(ua_optimum, cost, err)) return false;
        } else {
          uint64_t maximum{}; uint8_t mask{};
          for (unsigned base = 0; base < 4; ++base) if (counts[base] > maximum) maximum = counts[base];
          for (unsigned base = 0; base < 4; ++base) if (counts[base] == maximum) mask |= uint8_t(1U << base);
          if (!mask || !n.outgoing_count)
            return fail(err, errc::invalid_graph, id, "frozen Fitch source inner topology changed");
          masks[size_t(site)] = mask;
          if (!increase(optimum, n.outgoing_count - maximum, err)) return false;
        }
      }
    }
    for (uint64_t ti = 0; ti < source.nodes.size(); ++ti) {
      const auto id = source.topological[ti]; const auto& n = source.nodes[id];
      auto* masks = scratch.cells.data() + size_t(id * scratch.width);
      const auto edge_id = id == source.root ? uint64_t{0} : source.incoming[n.incoming_begin];
      const auto parent = id == source.root ? source.root : source.edges[edge_id].parent;
      const auto* parent_bases = scratch.cells.data() + size_t(parent * scratch.width);
      if (id != source.root && !increase(observed.edge_site_cells, width, err)) return false;
      for (uint64_t site = 0; site < width; ++site) {
        const auto parent_base = id == source.root ? scratch.references[size_t(site)] : parent_bases[size_t(site)];
        const auto mask = masks[size_t(site)]; uint8_t base{};
        if (id != source.root && (mask & (1U << parent_base))) base = parent_base;
        else while (base < 4 && !(mask & (1U << base))) ++base;
        if (base > 3) return fail(err, errc::invalid_graph, id, "empty Fitch optimum mask");
        masks[size_t(site)] = base;
        const auto position = sites[size_t(begin + site)];
        if (observed.sparse_candidate_cells && !increase(*observed.sparse_candidate_cells, 1, err)) return false;
        if ((!observed.sparse_candidate_cells || base != scratch.references[size_t(site)]) &&
            !visit_node(id, position, int32_t(base))) return false;
        if (id != source.root && base != parent_base) {
          if (!increase(score, 1, err) ||
              (parent == source.root && !increase(ua_score, 1, err)) ||
              !visit_change(edge_id, position, int32_t(parent_base), int32_t(base))) return false;
        }
      }
    }
    begin += width;
  }
  if (score != optimum || ua_score != ua_optimum)
    return fail(err, errc::invalid_graph, 0, "Fitch reconstruction disagrees with minimum score");
  return true;
}

template<class Visit>
bool source_scores(const graph& source, uint64_t& score, uint64_t& ua_score,
                   genome_work& work, error& err, Visit visit) noexcept {
  for (uint64_t i = 0; i < source.edges.size(); ++i) {
    const auto& e = source.edges[i]; genome_difference_cursor cursor{};
    if (!source.genome_storage.begin_difference(source.nodes[e.parent].genome,
                                                source.nodes[e.child].genome, cursor, err)) return false;
    genome_difference difference{};
    while (source.genome_storage.next_difference(cursor, difference, &work)) {
      const auto reference = reference_base(source, difference.position);
      const auto parent = difference.left_present ? difference.left_base : reference;
      const auto child = difference.right_present ? difference.right_base : reference;
      if (parent != child && (!increase(score, 1, err) ||
          (e.parent == source.root && !increase(ua_score, 1, err)) ||
          !visit(difference.position, e.parent == source.root))) return false;
    }
  }
  return true;
}

bool source_scores(const graph& source, uint64_t& score, uint64_t& ua_score,
                   genome_work& work, error& err) noexcept {
  return source_scores(source,score,ua_score,work,err,[](int32_t,bool) noexcept { return true; });
}

bool copied_payload(const graph& source, uint64_t& bytes, error& err) noexcept {
  auto add = [&](uint64_t count, uint64_t size) {
    uint64_t amount{};
    return checked_mul(count, size, amount) && checked_add(bytes, amount, bytes);
  };
  if (!add(source.nodes.size(), sizeof(node)) || !add(source.edges.size(), sizeof(edge)) ||
      !add(source.strings.size(), sizeof(uint8_t)) || !add(source.samples.size(), sizeof(text_ref)) ||
      !add(source.annotations.size(), sizeof(text_ref)))
    return fail(err, errc::overflow, 0, "Fitch copied payload size overflow");
  return true;
}

}  // namespace

bool tree_fitch::initialize(const graph& source, const load_options& options, error& err) noexcept {
  if (source_) return fail(err, errc::invalid_graph, 0, "tree Fitch owner initialized twice");
  if (!options.memory || !options.workers || options.workers > 256)
    return fail(err, errc::resource_limit, 0, "invalid Fitch source validation budget or workers");
  if (source.nodes.size() > __SIZE_MAX__ || source.edges.size() > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "Fitch runtime ID range overflow");
  validation_metrics checked{};
  if (!validate_semantics(source, options, err, &checked)) return false;
  if (!checked.tree_fast_path || source.edges.size() != source.nodes.size() - 1)
    return fail(err, errc::unsupported, 0, "Fitch requires a single-parent tree with one edge per clade");
  source_ = &source;
  fixed_boundary_ = options.root_boundary.storage != nullptr;
  return true;
}

bool tree_fitch::reassign(graph& output, const load_options& requested, const fitch_options& algorithm,
                          fitch_metrics& metrics, error& err) const noexcept {
  metrics = {}; timer total{metrics.total_ns};
  aggregate_projection_work projection_work{metrics.genome, metrics.leaf_projection};
  if (!source_ || !source_->finalized || output.memory || output.finalized || output.nodes.size() || output.edges.size())
    return fail(err, errc::invalid_graph, 0, "Fitch reassignment needs a usable source and fresh output");
  const auto& source = *source_;
  auto options = requested;
  options.root_boundary = fixed_boundary_
    ? root_genome_boundary{&source.genome_storage, source.nodes[source.root].genome}
    : root_genome_boundary{};
  if (!options_valid(options, algorithm, source, err)) return false;
  metrics.nodes = source.nodes.size(); metrics.edges = source.edges.size();
  for (uint64_t i = 0; i < source.nodes.size(); ++i) metrics.leaves += source.nodes[i].kind == node_kind::leaf;
  workspace scratch{*options.memory, metrics.workspace_bytes};
  const bool journal = algorithm.emission == fitch_emission::transition_journal;
  {
    timer discovery{metrics.discovery_ns};
    if (!scratch.discover(source, fixed_boundary_, algorithm, metrics.active_sites, err) ||
        !scratch.prepare(source, algorithm, metrics.leaves, metrics.leaf_projection, nullptr, err) ||
        !source_scores(source, metrics.source_score, metrics.source_ua_score, metrics.genome, err)) return false;
    if (journal && !scratch.reserve_journal(metrics.source_score, algorithm.max_journal_entries, metrics.journal, err)) return false;
  }
  const auto ignore_node = [](uint64_t, int32_t, int32_t) { return true; };
  auto count_change = [&](uint64_t edge_id, int32_t position, int32_t parent, int32_t child) {
    if (journal) {
      if (scratch.journal.size() == scratch.journal.capacity()) {
        if (algorithm.max_journal_entries < metrics.source_score)
          return fail(err, errc::resource_limit, edge_id, "Fitch transition journal entry limit exceeded");
        return fail(err, errc::invalid_graph, edge_id, "Fitch transitions exceed source endpoint witness");
      }
      // Reserve happened once above; this push cannot grow. Four concrete base
      // values fit losslessly in bytes; the journal is synthesized query work,
      // not a copied-source payload or a node/site assignment matrix.
      if (!scratch.journal.push({edge_id, position, uint8_t(parent), uint8_t(child)}, err)) return false;
      metrics.journal.entries = scratch.journal.size();
    }
    return increase(scratch.edge_counts[size_t(edge_id)], 1, err);
  };
  {
    timer count{metrics.count_ns}; ++metrics.dp_passes;
    kernel_observations observed{metrics.tiles, metrics.node_site_cells, metrics.edge_site_cells,
                                 &metrics.leaf_lookups, metrics.genome, metrics.leaf_projection};
    if (!run_pass(source, fixed_boundary_, scratch, observed, metrics.score, metrics.ua_score, ignore_node, count_change, err)) return false;
    if (metrics.score > metrics.source_score)
      return fail(err, errc::invalid_graph, 0, "Fitch minimum exceeds source endpoint score");
  }
  metrics.mutations = metrics.alleles = metrics.score;
  // Journal emission never queries DP again. Keep only per-edge counts and
  // sparse transitions live while the final owned graph is acquired/copied.
  if (journal) scratch.release_dp();
  {
    timer emit{metrics.emit_ns};
    graph_plan plan{.nodes = source.nodes.size(), .edges = source.edges.size(),
      .mutations = metrics.mutations, .alleles = metrics.alleles, .strings = source.strings.size(),
      .samples = source.samples.size(), .annotations = source.annotations.size()};
    uint64_t payload_bytes{};
    if (!copied_payload(source, payload_bytes, err) || !output.initialize(plan, options, err)) return false;
    output.format = source.format; output.reference_id = source.reference_id;
    output.reference_sequence = source.reference_sequence; output.newick = {};
    for (uint64_t i = 0; i < plan.strings; ++i) output.strings[i] = source.strings[i];
    for (uint64_t i = 0; i < plan.samples; ++i) output.samples[i] = source.samples[i];
    for (uint64_t i = 0; i < plan.annotations; ++i) output.annotations[i] = source.annotations[i];
    for (uint64_t i = 0; i < plan.nodes; ++i) {
      output.nodes[i] = source.nodes[i]; auto& n = output.nodes[i]; n.genome = {};
      n.incoming_begin = n.incoming_count = n.outgoing_begin = n.outgoing_count = 0;
    }
    uint64_t offset{};
    for (uint64_t i = 0; i < plan.edges; ++i) {
      output.edges[i] = source.edges[i]; auto& e = output.edges[i];
      e.mutation_begin = offset; e.mutation_count = scratch.edge_counts[size_t(i)];
      if (!increase(offset, e.mutation_count, err)) return false;
      scratch.edge_counts[size_t(i)] = 0;
    }
    if (offset != plan.mutations)
      return fail(err, errc::invalid_graph, 0, "Fitch edge counts disagree with exact plan");
    // Logical copied table/record payload, not synthesized mutation bytes or
    // a hardware traffic estimate. The budget ledger is charged exactly once.
    metrics.payload_copied_bytes = payload_bytes;
    output.metrics.copied_bytes = metrics.payload_copied_bytes;
    options.memory->note_copy(metrics.payload_copied_bytes);
    auto emit_change = [&](uint64_t edge_id, int32_t position, int32_t parent, int32_t child) {
      const auto& e = output.edges[edge_id]; auto& used = scratch.edge_counts[size_t(edge_id)];
      if (used >= e.mutation_count)
        return fail(err, errc::invalid_graph, edge_id, "Fitch emission exceeds planned edge mutations");
      const auto id = e.mutation_begin + used++;
      output.mutations[id] = {.position = position, .parent = parent,
        .reference = reference_base(source, position), .has_reference = true,
        .alleles_begin = id, .allele_count = 1, .chromosome = {}};
      output.alleles[id] = child;
      return true;
    };
    uint64_t emitted{}, emitted_ua{};
    if (journal) {
      // Tiles/sites were visited monotonically, so encounter order is already
      // ascending within EACH edge. Prefix offsets scatter directly into the
      // identical canonical edge-major arrays without sorting or a second DP.
      for (const auto& change : scratch.journal) {
        if (change.edge >= source.edges.size())
          return fail(err, errc::invalid_graph, change.edge, "Fitch journal edge is outside the source");
        const auto& edge = output.edges[change.edge]; const auto used = scratch.edge_counts[size_t(change.edge)];
        if (used && output.mutations[edge.mutation_begin + used - 1].position >= change.position)
          return fail(err, errc::invalid_graph, change.edge, "Fitch journal edge positions are not ascending");
        if (!emit_change(change.edge, change.position, change.parent, change.child)) return false;
        ++metrics.journal.scattered_records;
        if (!increase(emitted, 1, err) ||
            (source.edges[change.edge].parent == source.root && !increase(emitted_ua, 1, err))) return false;
      }
      if (metrics.journal.entries != metrics.score || metrics.journal.scattered_records != metrics.score)
        return fail(err, errc::invalid_graph, 0, "Fitch journal records disagree with exact score");
    } else {
      ++metrics.dp_passes;
      kernel_observations observed{metrics.tiles, metrics.node_site_cells, metrics.edge_site_cells,
                                   &metrics.leaf_lookups, metrics.genome, metrics.leaf_projection};
      if (!run_pass(source, fixed_boundary_, scratch, observed, emitted, emitted_ua, ignore_node, emit_change, err)) return false;
    }
    if (emitted != metrics.score || emitted_ua != metrics.ua_score)
      return fail(err, errc::invalid_graph, 0, "Fitch count and emission scores disagree");
    for (uint64_t i = 0; i < plan.edges; ++i)
      if (scratch.edge_counts[size_t(i)] != output.edges[i].mutation_count)
        return fail(err, errc::invalid_graph, i, "Fitch emission differs from planned edge count");
    // The DP/list/count roots do not overlap reconstruction's own scratch.
    scratch.release();
  }
  timer finalize{metrics.finalize_ns};
  return finalize_graph(output, options, err);
}

bool tree_fitch::verify(const graph& candidate, const load_options& requested, const fitch_options& algorithm,
                        error& err, fitch_validation_metrics* statistics) const noexcept {
  fitch_validation_metrics local{}; if (statistics) *statistics = {};
  auto& metrics = statistics ? *statistics : local; timer total{metrics.total_ns};
  aggregate_projection_work projection_work{metrics.genome, metrics.leaf_projection, &metrics.candidate_projection};
  if (!source_ || !source_->finalized)
    return fail(err, errc::invalid_graph, 0, "Fitch verification needs a usable frozen source");
  const auto& source = *source_;
  auto options = requested;
  options.root_boundary = fixed_boundary_
    ? root_genome_boundary{&source.genome_storage, source.nodes[source.root].genome}
    : root_genome_boundary{};
  if (!options_valid(options, algorithm, source, err)) return false;
  validation_metrics semantics{};
  {
    timer semantic_checks{metrics.semantics_ns};
    const auto valid = validate_semantics(candidate, options, err, &semantics);
    metrics.genome = {semantics.genome_branch_visits, semantics.genome_leaf_visits,
      semantics.genome_shared_subtrees_skipped, semantics.genome_shared_entries_skipped};
    if (!valid) return false;
  }
  timer policy{metrics.policy_ns};
  if (!semantics.tree_fast_path || candidate.nodes.size() != source.nodes.size() ||
      candidate.edges.size() != source.edges.size() || candidate.root != source.root ||
      candidate.format != source.format || candidate.newick.offset || candidate.newick.size ||
      !same_text_ref(candidate.reference_id, source.reference_id) ||
      !same_text_ref(candidate.reference_sequence, source.reference_sequence) ||
      candidate.strings.size() != source.strings.size() || candidate.samples.size() != source.samples.size() ||
      candidate.annotations.size() != source.annotations.size())
    return fail(err, errc::invalid_graph, 0, "Fitch output metadata, tree geometry or copied tables changed");
  metrics.nodes = candidate.nodes.size(); metrics.edges = candidate.edges.size();
  for (uint64_t i = 0; i < source.strings.size(); ++i)
    if (source.strings[i] != candidate.strings[i])
      return fail(err, errc::invalid_graph, i, "Fitch copied string bytes changed");
  for (uint64_t i = 0; i < source.samples.size(); ++i)
    if (!same_text_ref(source.samples[i], candidate.samples[i]))
      return fail(err, errc::invalid_graph, i, "Fitch copied sample table changed");
  for (uint64_t i = 0; i < source.annotations.size(); ++i)
    if (!same_text_ref(source.annotations[i], candidate.annotations[i]))
      return fail(err, errc::invalid_graph, i, "Fitch copied annotation table changed");
  for (uint64_t i = 0; i < source.nodes.size(); ++i) {
    if (!same_node_payload(source.nodes[i], candidate.nodes[i]))
      return fail(err, errc::invalid_graph, i, "Fitch node payload, provenance or adjacency changed");
    if (source.nodes[i].kind == node_kind::leaf) {
      ++metrics.leaves; int order{};
      if (!source.genome_storage.compare(source.nodes[i].genome, candidate.genome_storage,
                                         candidate.nodes[i].genome, order, err, &metrics.genome)) return false;
      if (order) return fail(err, errc::invalid_graph, i, "Fitch output changed a leaf genome");
    }
  }
  workspace scratch{*options.memory, metrics.workspace_bytes};
  if (!scratch.discover(source, fixed_boundary_, algorithm, metrics.active_sites, err) ||
      !scratch.prepare(source, algorithm, metrics.leaves, metrics.leaf_projection, &metrics.candidate_projection, err)) return false;
  uint64_t mutation_offset{};
  for (uint64_t i = 0; i < source.edges.size(); ++i) {
    const auto& expected = source.edges[i]; const auto& e = candidate.edges[i];
    if (e.source_id != expected.source_id || e.parent != expected.parent || e.child != expected.child ||
        e.clade != expected.clade || !same_weight(e.weight, expected.weight) || e.mutation_begin != mutation_offset)
      return fail(err, errc::invalid_graph, i, "Fitch edge geometry, provenance, weight or mutation layout changed");
    if (!increase(mutation_offset, e.mutation_count, err)) return false;
    int32_t previous{};
    for (uint64_t j = 0; j < e.mutation_count; ++j) {
      const auto id = e.mutation_begin + j; const auto& m = candidate.mutations[id];
      if (m.position <= previous || !scratch.contains(m.position) || !m.has_reference ||
          m.reference != reference_base(source, m.position) || m.allele_count != 1 || m.alleles_begin != id ||
          m.chromosome.offset || m.chromosome.size)
        return fail(err, errc::invalid_graph, id, "Fitch mutation is not canonical or has an unexpected site");
      previous = m.position;
    }
  }
  if (mutation_offset != candidate.mutations.size() || mutation_offset != candidate.alleles.size())
    return fail(err, errc::invalid_graph, 0, "Fitch mutation tables have unreferenced or missing records");
  // Checking only discovered positions would miss extra sparse ancestral data.
  for (uint64_t i = 0; i < candidate.nodes.size(); ++i) {
    auto cursor = candidate.genome_storage.begin(candidate.nodes[i].genome); genome_entry entry{};
    while (candidate.genome_storage.next(cursor, entry))
      if (!scratch.contains(entry.position))
        return fail(err, errc::invalid_graph, i, "Fitch output genome has an extra sparse site");
  }
  auto check_node = [&](uint64_t id, int32_t position, int32_t expected) {
    bool present{}; int32_t actual{};
    if (algorithm.genome_access == fitch_genome_access::stream_events || algorithm.genome_access == fitch_genome_access::stream_bulk) {
      auto& cursor = scratch.candidate_cursors[size_t(id)];
      if (!increase(metrics.candidate_projection.event_comparisons, 1, err)) return false;
      // Full semantics above proves canonical sparse genomes, so reference
      // values cannot be hidden entries. Never skip unmatched earlier entries:
      // this is equality of complete ordered NONREFERENCE event sequences.
      if (!cursor.ready || cursor.lookahead.position != position || cursor.lookahead.base != expected)
        return fail(err, errc::invalid_graph, id, "Fitch output nonreference event differs from optimum assignment");
      return advance(cursor, candidate.genome_storage, metrics.candidate_projection, err);
    } else if (algorithm.genome_access == fitch_genome_access::stream) {
      if (!project_cursor(scratch.candidate_cursors[size_t(id)], candidate.genome_storage, position,
                          reference_base(source, position), actual, metrics.candidate_projection, err)) return false;
    } else {
      if (!increase(metrics.candidate_projection.cells, 1, err) ||
          !increase(metrics.candidate_projection.point_lookups, 1, err)) return false;
      if (!candidate.genome_storage.lookup(candidate.nodes[id].genome, position,
                                           present, actual, err, &metrics.candidate_projection.genome)) return false;
      if (!present) actual = reference_base(source, position);
    }
    if (actual != expected)
      return fail(err, errc::invalid_graph, id, "Fitch output violates deterministic optimum assignment");
    return true;
  };
  auto check_change = [&](uint64_t edge_id, int32_t position, int32_t parent, int32_t child) {
    const auto& e = candidate.edges[edge_id]; auto& used = scratch.edge_counts[size_t(edge_id)];
    if (used >= e.mutation_count)
      return fail(err, errc::invalid_graph, edge_id, "Fitch output is missing an endpoint mutation");
    const auto id = e.mutation_begin + used++; const auto& m = candidate.mutations[id];
    if (m.position != position || m.parent != parent || candidate.alleles[m.alleles_begin] != child)
      return fail(err, errc::invalid_graph, id, "Fitch canonical mutation differs from endpoint genomes");
    return true;
  };
  if (!scratch.start_candidates(candidate, metrics.candidate_projection, err)) return false;
  kernel_observations observed{metrics.tiles, metrics.node_site_cells, metrics.edge_site_cells,
                               nullptr, metrics.genome, metrics.leaf_projection};
  if (algorithm.genome_access == fitch_genome_access::stream_events || algorithm.genome_access == fitch_genome_access::stream_bulk)
    observed.sparse_candidate_cells = &metrics.candidate_projection.cells;
  if (!run_pass(source, fixed_boundary_, scratch, observed, metrics.score, metrics.ua_score, check_node, check_change, err)) return false;
  if (algorithm.genome_access == fitch_genome_access::stream_events || algorithm.genome_access == fitch_genome_access::stream_bulk) {
    // Includes UA and nodes with ZERO expected events. Zero-site queries have
    // no cursors; full semantics/canonical/extra-site checks still ran above.
    for (const auto& cursor : scratch.candidate_cursors)
      if (cursor.ready)
        return fail(err, errc::invalid_graph, cursor.node, "Fitch output has unmatched nonreference assignment events");
  }
  for (uint64_t i = 0; i < candidate.edges.size(); ++i)
    if (scratch.edge_counts[size_t(i)] != candidate.edges[i].mutation_count)
      return fail(err, errc::invalid_graph, i, "Fitch output has extra endpoint mutations");
  if (metrics.score != candidate.mutations.size())
    return fail(err, errc::invalid_graph, 0, "Fitch verified score differs from canonical mutation count");
  return true;
}

namespace fitch_verify_detail {
void prepared::bind(const tree_fitch& owner) noexcept {
  source = owner.source_; fixed_boundary = owner.fixed_boundary_;
}
void prepared::release() noexcept {
  ready = false;
  for (auto& lane : expected) {
    lane.nodes = buffer<uint64_t>{}; lane.edges = buffer<uint64_t>{};
  }
  sites = buffer<int32_t>{memory,true};
}
bool prepare(const tree_fitch& owner, const graph& candidate, const load_options& requested,
    const fitch_options& algorithm, prepared& plan, fitch_validation_metrics& metrics, error& err) noexcept {
  plan.release(); plan.bind(owner); plan.candidate = &candidate; plan.algorithm = algorithm;
  metrics = {}; timer total{metrics.total_ns};
  if (!plan.source || !plan.source->finalized)
    return fail(err, errc::invalid_graph, 0, "Fitch verification needs a usable frozen source");
  const auto& source = *plan.source;
  auto options = requested; options.memory = &plan.memory;
  options.root_boundary = plan.fixed_boundary
    ? root_genome_boundary{&source.genome_storage, source.nodes[source.root].genome}
    : root_genome_boundary{};
  if (!options_valid(options, algorithm, source, err)) return false;
  validation_metrics semantics{};
  {
    timer semantic_checks{metrics.semantics_ns};
    const auto valid = validate_semantics(candidate, options, err, &semantics);
    metrics.genome = {semantics.genome_branch_visits, semantics.genome_leaf_visits,
      semantics.genome_shared_subtrees_skipped, semantics.genome_shared_entries_skipped};
    if (!valid) return false;
  }
  timer policy{metrics.policy_ns};
  if (!semantics.tree_fast_path || candidate.nodes.size() != source.nodes.size() ||
      candidate.edges.size() != source.edges.size() || candidate.root != source.root ||
      candidate.format != source.format || candidate.newick.offset || candidate.newick.size ||
      !same_text_ref(candidate.reference_id, source.reference_id) ||
      !same_text_ref(candidate.reference_sequence, source.reference_sequence) ||
      candidate.strings.size() != source.strings.size() || candidate.samples.size() != source.samples.size() ||
      candidate.annotations.size() != source.annotations.size())
    return fail(err, errc::invalid_graph, 0, "Fitch output metadata, tree geometry or copied tables changed");
  metrics.nodes = candidate.nodes.size(); metrics.edges = candidate.edges.size();
  for (uint64_t i = 0; i < source.strings.size(); ++i)
    if (source.strings[i] != candidate.strings[i])
      return fail(err, errc::invalid_graph, i, "Fitch copied string bytes changed");
  for (uint64_t i = 0; i < source.samples.size(); ++i)
    if (!same_text_ref(source.samples[i], candidate.samples[i]))
      return fail(err, errc::invalid_graph, i, "Fitch copied sample table changed");
  for (uint64_t i = 0; i < source.annotations.size(); ++i)
    if (!same_text_ref(source.annotations[i], candidate.annotations[i]))
      return fail(err, errc::invalid_graph, i, "Fitch copied annotation table changed");
  for (uint64_t i = 0; i < source.nodes.size(); ++i) {
    if (!same_node_payload(source.nodes[i], candidate.nodes[i]))
      return fail(err, errc::invalid_graph, i, "Fitch node payload, provenance or adjacency changed");
    if (source.nodes[i].kind == node_kind::leaf) {
      ++metrics.leaves; int order{};
      if (!source.genome_storage.compare(source.nodes[i].genome, candidate.genome_storage,
                                         candidate.nodes[i].genome, order, err, &metrics.genome)) return false;
      if (order) return fail(err, errc::invalid_graph, i, "Fitch output changed a leaf genome");
    }
  }
  workspace scratch{*options.memory, metrics.workspace_bytes};
  if (!scratch.discover(source, plan.fixed_boundary, algorithm, metrics.active_sites, err)) return false;
  uint64_t mutation_offset{};
  for (uint64_t i = 0; i < source.edges.size(); ++i) {
    const auto& expected = source.edges[i]; const auto& e = candidate.edges[i];
    if (e.source_id != expected.source_id || e.parent != expected.parent || e.child != expected.child ||
        e.clade != expected.clade || !same_weight(e.weight, expected.weight) || e.mutation_begin != mutation_offset)
      return fail(err, errc::invalid_graph, i, "Fitch edge geometry, provenance, weight or mutation layout changed");
    if (!increase(mutation_offset, e.mutation_count, err)) return false;
    int32_t previous{};
    for (uint64_t j = 0; j < e.mutation_count; ++j) {
      const auto id = e.mutation_begin + j; const auto& m = candidate.mutations[id];
      if (m.position <= previous || !scratch.contains(m.position) || !m.has_reference ||
          m.reference != reference_base(source, m.position) || m.allele_count != 1 || m.alleles_begin != id ||
          m.chromosome.offset || m.chromosome.size)
        return fail(err, errc::invalid_graph, id, "Fitch mutation is not canonical or has an unexpected site");
      previous = m.position;
    }
  }
  if (mutation_offset != candidate.mutations.size() || mutation_offset != candidate.alleles.size())
    return fail(err, errc::invalid_graph, 0, "Fitch mutation tables have unreferenced or missing records");
  // Checking only discovered positions would miss extra sparse ancestral data.
  for (uint64_t i = 0; i < candidate.nodes.size(); ++i) {
    auto cursor = candidate.genome_storage.begin(candidate.nodes[i].genome); genome_entry entry{};
    while (candidate.genome_storage.next(cursor, entry))
      if (!scratch.contains(entry.position))
        return fail(err, errc::invalid_graph, i, "Fitch output genome has an extra sparse site");
  }
  plan.sites = static_cast<buffer<int32_t>&&>(scratch.sites);
  plan.leaves = metrics.leaves;
  plan.width = algorithm.tile_sites < plan.sites.size() ? algorithm.tile_sites : plan.sites.size();
  plan.tiles = plan.width ? 1 + (plan.sites.size() - 1) / plan.width : 0;
  plan.ready = true; return true;
}
bool run_lane(prepared& plan, size_t index, fitch_verify_lane& lane, ogi::stop_token stop) noexcept {
  auto* memory = lane.memory; const auto first_tile = lane.first_tile, tile_count = lane.tile_count;
  lane = {.memory=memory,.first_tile=first_tile,.tile_count=tile_count,.status=fitch_job_status::running};
  auto& metrics = lane.validation; auto& err = lane.problem;
  struct lane_observation {
    fitch_verify_lane& lane; uint64_t started{clock_ns()}; bool succeeded{};
    ~lane_observation() {
      lane.total_ns = clock_ns()-started; lane.validation.total_ns = lane.total_ns;
      if (succeeded) lane.status = fitch_job_status::succeeded;
      else if (lane.status != fitch_job_status::cancelled) lane.status = fitch_job_status::failed;
    }
  } observation{lane};
  if (!plan.ready || !plan.source || !plan.candidate || !memory || index >= 64 ||
      memory == &plan.memory || memory == plan.source->memory || memory == plan.candidate->memory)
    return fail(err,errc::invalid_graph,0,"Fitch verification lane needs an independent prepared range");
  uint64_t last_tile{}, first{}, last{};
  if (!checked_add(first_tile,tile_count,last_tile) || last_tile > plan.tiles ||
      !checked_mul(first_tile,plan.width,first) || !checked_mul(last_tile,plan.width,last))
    return fail(err,errc::overflow,0,"Fitch verification tile range overflow");
  if (last > plan.sites.size()) last = plan.sites.size();
  const auto cancelled = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    lane.status = fitch_job_status::cancelled;
    fail(err,errc::unsupported,0,"Fitch verification cancelled at a tile boundary"); return true;
  };
  if (cancelled()) return false;
  if (!tile_count) { observation.succeeded = true; return true; }
  const auto& source = *plan.source; const auto& candidate = *plan.candidate;
  metrics.nodes = source.nodes.size(); metrics.edges = source.edges.size(); metrics.leaves = plan.leaves;
  metrics.active_sites = last-first;
  timer policy{metrics.policy_ns};
  aggregate_projection_work projection_work{metrics.genome,metrics.leaf_projection,&metrics.candidate_projection};
  auto& counts = plan.expected[index]; uint64_t scratch_peak{};
  struct workspace_observation {
    fitch_validation_metrics& metrics; expected_counts& counts; uint64_t& scratch;
    ~workspace_observation() {
      metrics.workspace_bytes = scratch;
      elapsed_add(metrics.workspace_bytes,uint64_t(counts.nodes.capacity())*sizeof(uint64_t));
      elapsed_add(metrics.workspace_bytes,uint64_t(counts.edges.capacity())*sizeof(uint64_t));
    }
  } workspace_report{metrics,counts,scratch_peak};
  counts.nodes = buffer<uint64_t>{*memory,true}; counts.edges = buffer<uint64_t>{*memory,true};
  if (source.nodes.size()>__SIZE_MAX__ || source.edges.size()>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"Fitch verification count workspace overflow");
  if (!counts.nodes.resize(size_t(source.nodes.size()),err) || !counts.edges.resize(size_t(source.edges.size()),err)) return false;
  workspace scratch{*memory,scratch_peak}; scratch.borrowed_sites = &plan.sites;
  if (!scratch.prepare(source,plan.algorithm,plan.leaves,metrics.leaf_projection,&metrics.candidate_projection,err)) return false;
  for (uint64_t i=0;i<candidate.edges.size();++i) {
    const auto& edge = candidate.edges[i]; uint64_t low{}, high=edge.mutation_count;
    while (low<high) {
      const auto middle=low+(high-low)/2;
      if (candidate.mutations[edge.mutation_begin+middle].position < plan.sites[size_t(first)]) low=middle+1;
      else high=middle;
    }
    scratch.edge_counts[size_t(i)] = low;
  }
  auto check_node = [&](uint64_t id,int32_t position,int32_t expected) noexcept {
    bool present{}; int32_t actual{};
    if (plan.algorithm.genome_access==fitch_genome_access::stream_events ||
        plan.algorithm.genome_access==fitch_genome_access::stream_bulk) {
      auto& cursor=scratch.candidate_cursors[size_t(id)];
      if (!increase(metrics.candidate_projection.event_comparisons,1,err)) return false;
      if (!cursor.ready || cursor.lookahead.position!=position || cursor.lookahead.base!=expected)
        return fail(err,errc::invalid_graph,id,"Fitch output nonreference event differs from optimum assignment");
      if (!advance(cursor,candidate.genome_storage,metrics.candidate_projection,err)) return false;
    } else {
      if (plan.algorithm.genome_access==fitch_genome_access::stream) {
        if (!project_cursor(scratch.candidate_cursors[size_t(id)],candidate.genome_storage,position,
                            reference_base(source,position),actual,metrics.candidate_projection,err)) return false;
      } else {
        if (!increase(metrics.candidate_projection.cells,1,err) ||
            !increase(metrics.candidate_projection.point_lookups,1,err) ||
            !candidate.genome_storage.lookup(candidate.nodes[id].genome,position,present,actual,err,
                                              &metrics.candidate_projection.genome)) return false;
        if (!present) actual=reference_base(source,position);
      }
      if (actual!=expected)
        return fail(err,errc::invalid_graph,id,"Fitch output violates deterministic optimum assignment");
    }
    return expected==reference_base(source,position) || increase(counts.nodes[size_t(id)],1,err);
  };
  auto check_change = [&](uint64_t edge_id,int32_t position,int32_t parent,int32_t child) noexcept {
    const auto& edge=candidate.edges[edge_id]; auto& used=scratch.edge_counts[size_t(edge_id)];
    if (used>=edge.mutation_count)
      return fail(err,errc::invalid_graph,edge_id,"Fitch output is missing an endpoint mutation");
    const auto id=edge.mutation_begin+used++; const auto& mutation=candidate.mutations[id];
    if (mutation.position!=position || mutation.parent!=parent || candidate.alleles[mutation.alleles_begin]!=child)
      return fail(err,errc::invalid_graph,id,"Fitch canonical mutation differs from endpoint genomes");
    return increase(counts.edges[size_t(edge_id)],1,err);
  };
  if (!scratch.start_candidates(candidate,metrics.candidate_projection,err,first)) return false;
  kernel_observations observed{metrics.tiles,metrics.node_site_cells,metrics.edge_site_cells,
                               nullptr,metrics.genome,metrics.leaf_projection};
  if (plan.algorithm.genome_access==fitch_genome_access::stream_events ||
      plan.algorithm.genome_access==fitch_genome_access::stream_bulk)
    observed.sparse_candidate_cells=&metrics.candidate_projection.cells;
  // The shared pass checks cancellation between tiles, never inside a DP tile.
  if (!run_pass(source,plan.fixed_boundary,scratch,observed,metrics.score,metrics.ua_score,
                check_node,check_change,err,first,last,stop)) {
    if (stop.stop_requested() && err.code==errc::unsupported) lane.status=fitch_job_status::cancelled;
    return false;
  }
  observation.succeeded=true; return true;
}
bool finish(prepared& plan,const fitch_verify_lane* lanes,size_t count,
    fitch_validation_metrics& metrics,error& err) noexcept {
  if (!plan.ready || !lanes || !count || count>64)
    return fail(err,errc::invalid_graph,0,"Fitch verification finish needs joined lanes");
  metrics.score=metrics.ua_score=0;
  uint64_t next_tile{};
  for (size_t lane=0;lane<count;++lane) if (lanes[lane].tile_count) {
    if (lanes[lane].first_tile!=next_tile ||
        !checked_add(next_tile,lanes[lane].tile_count,next_tile) || next_tile>plan.tiles)
      return fail(err,errc::invalid_graph,lane,"Fitch verification ranges do not partition all tiles");
    if (lanes[lane].status!=fitch_job_status::succeeded ||
        plan.expected[lane].nodes.size()!=plan.candidate->nodes.size() ||
        plan.expected[lane].edges.size()!=plan.candidate->edges.size())
      return fail(err,errc::invalid_graph,lane,"Fitch verification range did not complete");
    if (!increase(metrics.score,lanes[lane].validation.score,err) ||
        !increase(metrics.ua_score,lanes[lane].validation.ua_score,err)) return false;
  }
  if (next_tile!=plan.tiles)
    return fail(err,errc::invalid_graph,0,"Fitch verification ranges do not cover all tiles");
  for (uint64_t node=0;node<plan.candidate->nodes.size();++node) {
    uint64_t expected{};
    for (size_t lane=0;lane<count;++lane) if (lanes[lane].tile_count &&
        !increase(expected,plan.expected[lane].nodes[size_t(node)],err)) return false;
    if (expected!=plan.candidate->nodes[node].genome.count)
      return fail(err,errc::invalid_graph,node,"Fitch output has unmatched nonreference assignment events");
  }
  for (uint64_t edge=0;edge<plan.candidate->edges.size();++edge) {
    uint64_t expected{};
    for (size_t lane=0;lane<count;++lane) if (lanes[lane].tile_count &&
        !increase(expected,plan.expected[lane].edges[size_t(edge)],err)) return false;
    if (expected!=plan.candidate->edges[edge].mutation_count)
      return fail(err,errc::invalid_graph,edge,"Fitch output has extra endpoint mutations");
  }
  return metrics.score==plan.candidate->mutations.size() ||
    fail(err,errc::invalid_graph,0,"Fitch verified score differs from canonical mutation count");
}
} // namespace fitch_verify_detail

namespace fitch_generate_detail {
void prepared::bind(const tree_fitch& owner) noexcept {
  source=owner.source_; fixed_boundary=owner.fixed_boundary_;
}
void prepared::release() noexcept {
  ready=false;
  for(auto& lane:lanes) {
    lane.edge_counts=buffer<uint64_t>{}; lane.journal=buffer<transition>{};
  }
  sites=buffer<int32_t>{memory,true};
  edge_counts=buffer<uint64_t>{memory,true};
}
bool prepare(const tree_fitch& owner,const load_options& requested,const fitch_options& algorithm,
    size_t count,prepared& plan,fitch_metrics& metrics,error& err) noexcept {
  plan.release(); plan.bind(owner); plan.output_options=requested; plan.algorithm=algorithm; plan.lane_count=count;
  metrics={}; timer total{metrics.total_ns}; timer discovery{metrics.discovery_ns};
  plan.leaves=plan.width=plan.tiles=plan.source_score=plan.source_ua_score=0;
  for(size_t i=0;i<64;++i) plan.first_tiles[i]=plan.tile_counts[i]=plan.source_scores[i]=plan.source_ua_scores[i]=0;
  if(!plan.source || !plan.source->finalized || !count || count>64)
    return fail(err,errc::invalid_graph,0,"parallel Fitch generation needs a frozen source and 1..64 lanes");
  const auto& source=*plan.source;
  auto& options=plan.output_options;
  options.root_boundary=plan.fixed_boundary
    ? root_genome_boundary{&source.genome_storage,source.nodes[source.root].genome}:root_genome_boundary{};
  if(!options_valid(options,algorithm,source,err))return false;
  if(&plan.memory==source.memory || options.memory==&plan.memory)
    return fail(err,errc::invalid_graph,0,"parallel Fitch generation needs distinct source, controller and output budgets");
  if(algorithm.emission!=fitch_emission::transition_journal)
    return fail(err,errc::unsupported,0,"parallel Fitch generation requires transition journal emission");
  metrics.nodes=source.nodes.size();metrics.edges=source.edges.size();
  for(uint64_t node=0;node<source.nodes.size();++node) metrics.leaves+=source.nodes[node].kind==node_kind::leaf;
  plan.leaves=metrics.leaves;
  workspace scratch{plan.memory,metrics.workspace_bytes};
  if(!scratch.discover(source,plan.fixed_boundary,algorithm,metrics.active_sites,err))return false;
  if(source.edges.size()>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"Fitch generation coordinator edge count overflow");
  if(!plan.edge_counts.resize(size_t(source.edges.size()),err))return false;
  uint64_t list_bytes{},count_bytes{},workspace_bytes{};
  if(!checked_mul(scratch.sites.capacity(),sizeof(int32_t),list_bytes) ||
      !checked_mul(plan.edge_counts.capacity(),sizeof(uint64_t),count_bytes) ||
      !checked_add(list_bytes,count_bytes,workspace_bytes))
    return fail(err,errc::overflow,0,"Fitch generation coordinator workspace overflow");
  if(workspace_bytes>metrics.workspace_bytes)metrics.workspace_bytes=workspace_bytes;
  plan.width=algorithm.tile_sites<scratch.sites.size()?algorithm.tile_sites:scratch.sites.size();
  plan.tiles=plan.width?1+(scratch.sites.size()-1)/plan.width:0;
  const auto base=plan.tiles/count,remainder=plan.tiles%count; uint64_t first{};
  size_t active{};
  for(size_t i=0;i<count;++i) {
    plan.first_tiles[i]=first;plan.tile_counts[i]=base+uint64_t(i<remainder);
    first+=plan.tile_counts[i];if(plan.tile_counts[i])++active;
  }
  const auto partition=[&](int32_t position,bool ua) noexcept {
    if(!active || position<scratch.sites[0] || position>scratch.sites[scratch.sites.size()-1])
      return fail(err,errc::invalid_graph,0,"Fitch source endpoint position is outside active generation ranges");
    size_t low{},high=active;
    while(low<high) {
      const auto middle=low+(high-low)/2;
      const auto ordinal=plan.first_tiles[middle]*plan.width;
      if(scratch.sites[size_t(ordinal)]<=position)low=middle+1;else high=middle;
    }
    const auto lane=low-1;
    return increase(plan.source_scores[lane],1,err) && (!ua || increase(plan.source_ua_scores[lane],1,err));
  };
  if(!source_scores(source,metrics.source_score,metrics.source_ua_score,metrics.genome,err,partition))return false;
  plan.source_score=metrics.source_score;plan.source_ua_score=metrics.source_ua_score;
  metrics.journal.limit=algorithm.max_journal_entries;metrics.journal.record_bytes=sizeof(transition);
  plan.sites=static_cast<buffer<int32_t>&&>(scratch.sites);plan.ready=true;return true;
}
bool run_lane(prepared& plan,size_t index,fitch_generate_lane& lane,ogi::stop_token stop) noexcept {
  auto* memory=lane.memory;const auto first_tile=lane.first_tile,tile_count=lane.tile_count;
  lane={.memory=memory,.first_tile=first_tile,.tile_count=tile_count,.status=fitch_job_status::running};
  auto& metrics=lane.generation;auto& err=lane.problem;
  struct lane_account {
    fitch_generate_lane& lane;uint64_t started{clock_ns()};bool succeeded{};
    ~lane_account() {
      lane.total_ns=clock_ns()-started;lane.generation.total_ns=lane.total_ns;
      if(succeeded)lane.status=fitch_job_status::succeeded;
      else if(lane.status!=fitch_job_status::cancelled)lane.status=fitch_job_status::failed;
    }
  } account{lane};
  if(!plan.ready || !plan.source || !memory || index>=plan.lane_count ||
      first_tile!=plan.first_tiles[index] || tile_count!=plan.tile_counts[index] ||
      memory==&plan.memory || memory==plan.source->memory || memory==plan.output_options.memory)
    return fail(err,errc::invalid_graph,0,"Fitch generation lane needs an independent prepared range");
  const auto cancelled=[&]() noexcept {
    if(!stop.stop_requested())return false;
    lane.status=fitch_job_status::cancelled;
    fail(err,errc::unsupported,0,"Fitch generation cancelled at a tile boundary");return true;
  };
  if(cancelled())return false;
  if(!tile_count){account.succeeded=true;return true;}
  uint64_t last_tile{},first{},last{};
  if(!checked_add(first_tile,tile_count,last_tile) || last_tile>plan.tiles ||
      !checked_mul(first_tile,plan.width,first) || !checked_mul(last_tile,plan.width,last))
    return fail(err,errc::overflow,0,"Fitch generation tile range overflow");
  if(last>plan.sites.size())last=plan.sites.size();
  const auto& source=*plan.source;
  metrics.nodes=source.nodes.size();metrics.edges=source.edges.size();metrics.leaves=plan.leaves;
  metrics.active_sites=last-first;metrics.source_score=plan.source_scores[index];
  metrics.source_ua_score=plan.source_ua_scores[index];
  aggregate_projection_work projection_work{metrics.genome,metrics.leaf_projection};
  workspace scratch{*memory,metrics.workspace_bytes};scratch.borrowed_sites=&plan.sites;
  struct retain {
    workspace& scratch;lane_storage& storage;
    ~retain() {
      storage.edge_counts=static_cast<buffer<uint64_t>&&>(scratch.edge_counts);
      storage.journal=static_cast<buffer<transition>&&>(scratch.journal);
    }
  } retained{scratch,plan.lanes[index]};
  {
    timer setup{metrics.discovery_ns};
    if(!scratch.prepare(source,plan.algorithm,plan.leaves,metrics.leaf_projection,nullptr,err) ||
        !scratch.reserve_journal(metrics.source_score,plan.algorithm.max_journal_entries,metrics.journal,err))return false;
  }
  const auto ignore_node=[](uint64_t,int32_t,int32_t) noexcept {return true;};
  const auto record=[&](uint64_t edge,int32_t position,int32_t parent,int32_t child) noexcept {
    if(scratch.journal.size()==scratch.journal.capacity()) {
      if(plan.algorithm.max_journal_entries<metrics.source_score)
        return fail(err,errc::resource_limit,edge,"Fitch transition journal entry limit exceeded");
      return fail(err,errc::invalid_graph,edge,"Fitch transitions exceed source endpoint witness");
    }
    if(!scratch.journal.push({edge,position,uint8_t(parent),uint8_t(child)},err))return false;
    metrics.journal.entries=scratch.journal.size();
    return increase(scratch.edge_counts[size_t(edge)],1,err);
  };
  {
    timer count{metrics.count_ns};++metrics.dp_passes;
    kernel_observations observed{metrics.tiles,metrics.node_site_cells,metrics.edge_site_cells,
      &metrics.leaf_lookups,metrics.genome,metrics.leaf_projection};
    if(!run_pass(source,plan.fixed_boundary,scratch,observed,metrics.score,metrics.ua_score,
                 ignore_node,record,err,first,last,stop)) {
      if(stop.stop_requested() && err.code==errc::unsupported) {
        lane.status=fitch_job_status::cancelled;
        fail(err,errc::unsupported,0,"Fitch generation cancelled at a tile boundary");
      }
      return false;
    }
    if(metrics.score>metrics.source_score)
      return fail(err,errc::invalid_graph,0,"Fitch minimum exceeds range source endpoint score");
  }
  account.succeeded=true;return true;
}
bool materialize(prepared& plan,const fitch_generate_lane* lanes,size_t count,graph& output,
    fitch_metrics& metrics,error& err,ogi::stop_token stop) noexcept {
  if(!plan.ready || !plan.source || !lanes || count!=plan.lane_count || !count || count>64 ||
      output.memory || output.finalized || output.nodes.size() || output.edges.size())
    return fail(err,errc::invalid_graph,0,"Fitch generation materialization needs joined lanes and fresh output");
  const auto& source=*plan.source;
  const auto options=plan.output_options;
  metrics.score=metrics.ua_score=metrics.journal.entries=0;
  metrics.source_score=plan.source_score;metrics.source_ua_score=plan.source_ua_score;
  const auto cancelled=[&]() noexcept {
    if(!stop.stop_requested())return false;
    fail(err,errc::unsupported,0,"Fitch generation cancelled during materialization");return true;
  };
  if(cancelled())return false;
  for(size_t i=0;i<count;++i) {
    if(lanes[i].first_tile!=plan.first_tiles[i] || lanes[i].tile_count!=plan.tile_counts[i])
      return fail(err,errc::invalid_graph,i,"Fitch generation lane range changed after preparation");
    if(!plan.tile_counts[i])continue;
    if(lanes[i].status!=fitch_job_status::succeeded || plan.lanes[i].edge_counts.size()!=source.edges.size() ||
        plan.lanes[i].journal.size()!=lanes[i].generation.journal.entries)
      return fail(err,errc::invalid_graph,i,"Fitch generation range did not complete");
    if(!increase(metrics.score,lanes[i].generation.score,err) ||
        !increase(metrics.ua_score,lanes[i].generation.ua_score,err) ||
        !increase(metrics.journal.entries,plan.lanes[i].journal.size(),err))return false;
  }
  // Private reservations are bounded per range, not divided evenly by cap.
  // Only this checked global SUM decides whether any owned output may begin.
  if(metrics.journal.entries>plan.algorithm.max_journal_entries)
    return fail(err,errc::resource_limit,0,"Fitch transition journal global entry limit exceeded");
  if(metrics.score!=metrics.journal.entries || metrics.score>plan.source_score)
    return fail(err,errc::invalid_graph,0,"Fitch generation journal disagrees with exact score");
  uint64_t total{};
  for(uint64_t edge=0;edge<source.edges.size();++edge) {
    uint64_t expected{};
    for(size_t lane=0;lane<count;++lane) if(plan.tile_counts[lane] &&
        !increase(expected,plan.lanes[lane].edge_counts[size_t(edge)],err))return false;
    plan.edge_counts[size_t(edge)]=expected;
    if(!increase(total,expected,err))return false;
  }
  if(total!=metrics.score)
    return fail(err,errc::invalid_graph,0,"Fitch generation edge counts disagree with exact score");
  metrics.mutations=metrics.alleles=metrics.score;
  {
    timer emit{metrics.emit_ns};
    graph_plan target{.nodes=source.nodes.size(),.edges=source.edges.size(),
      .mutations=metrics.mutations,.alleles=metrics.alleles,.strings=source.strings.size(),
      .samples=source.samples.size(),.annotations=source.annotations.size()};
    uint64_t payload_bytes{};
    if(!copied_payload(source,payload_bytes,err) || !output.initialize(target,options,err))return false;
    output.format=source.format;output.reference_id=source.reference_id;
    output.reference_sequence=source.reference_sequence;output.newick={};
    for(uint64_t i=0;i<target.strings;++i)output.strings[i]=source.strings[i];
    for(uint64_t i=0;i<target.samples;++i)output.samples[i]=source.samples[i];
    for(uint64_t i=0;i<target.annotations;++i)output.annotations[i]=source.annotations[i];
    for(uint64_t i=0;i<target.nodes;++i) {
      output.nodes[i]=source.nodes[i];auto& node=output.nodes[i];node.genome={};
      node.incoming_begin=node.incoming_count=node.outgoing_begin=node.outgoing_count=0;
    }
    uint64_t offset{};
    for(uint64_t i=0;i<target.edges;++i) {
      output.edges[i]=source.edges[i];auto& edge=output.edges[i];
      edge.mutation_begin=offset;edge.mutation_count=plan.edge_counts[size_t(i)];
      if(!increase(offset,edge.mutation_count,err))return false;
      plan.edge_counts[size_t(i)]=0;
    }
    if(offset!=target.mutations)
      return fail(err,errc::invalid_graph,0,"Fitch generation prefix differs from exact plan");
    metrics.payload_copied_bytes=payload_bytes;output.metrics.copied_bytes=payload_bytes;
    options.memory->note_copy(payload_bytes);
    uint64_t emitted{},emitted_ua{};
    for(size_t lane=0;lane<count;++lane) {
      if(cancelled())return false;
      for(const auto& change:plan.lanes[lane].journal) {
        if(change.edge>=target.edges)
          return fail(err,errc::invalid_graph,change.edge,"Fitch journal edge is outside the source");
        const auto& edge=output.edges[change.edge];auto& used=plan.edge_counts[size_t(change.edge)];
        if(used>=edge.mutation_count)
          return fail(err,errc::invalid_graph,change.edge,"Fitch emission exceeds planned edge mutations");
        if(used && output.mutations[edge.mutation_begin+used-1].position>=change.position)
          return fail(err,errc::invalid_graph,change.edge,"Fitch journal edge positions are not ascending");
        const auto id=edge.mutation_begin+used++;
        output.mutations[id]={.position=change.position,.parent=change.parent,
          .reference=reference_base(source,change.position),.has_reference=true,
          .alleles_begin=id,.allele_count=1,.chromosome={}};
        output.alleles[id]=change.child;
        if(!increase(metrics.journal.scattered_records,1,err) || !increase(emitted,1,err) ||
            (edge.parent==source.root && !increase(emitted_ua,1,err)))return false;
      }
    }
    if(emitted!=metrics.score || emitted_ua!=metrics.ua_score || metrics.journal.scattered_records!=metrics.score)
      return fail(err,errc::invalid_graph,0,"Fitch generation scatter disagrees with exact score");
    for(uint64_t edge=0;edge<target.edges;++edge)
      if(plan.edge_counts[size_t(edge)]!=output.edges[edge].mutation_count)
        return fail(err,errc::invalid_graph,edge,"Fitch generation scatter differs from planned edge count");
  }
  // Graph tables are now owned. No generation roots overlap finalizer scratch.
  plan.release();
  if(cancelled())return false;
  timer finalize{metrics.finalize_ns};
  return finalize_graph(output,options,err);
}
} // namespace fitch_generate_detail

}  // namespace ogi_phylo
