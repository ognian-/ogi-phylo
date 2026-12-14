#include "topology_certify_near_floor_basis.hpp"

#include "topology_certify_network_catalog.hpp"

namespace matsen::topology_network_detail {
namespace {

// One machine word for an edge mask. A larger graph, many unpinned
// occurrences or a long cut list falls back to ordinary symbolic search.
constexpr size_t max_free = 4;
constexpr size_t max_cuts = 128;

struct unit_edge { size_t a{}, b{}; };
struct rank_entry { uint64_t mask{}; bool connected{}; };
struct menu { const uint64_t* cut{}; size_t begin{}, count{}; };

struct basis_search {
  occurrence_view graph;
  topology_bound_meter& work;
  topology_near_floor_report& report;
  error& err;
  buffer<unit_edge> edges;
  buffer<rank_entry> ranks;
  buffer<menu> menus;
  buffer<uint64_t> masks;
  buffer<size_t> order, restrictive;
  uint64_t full{}, free{};

  basis_search(occurrence_view view, memory_budget& memory, topology_bound_meter& meter,
               topology_near_floor_report& target, error& problem) noexcept
      : graph{view}, work{meter}, report{target}, err{problem}, edges{memory, true}, ranks{memory, true},
        menus{memory, true}, masks{memory, true}, order{memory, true}, restrictive{memory, true} {}

  // Reuse only within this graph. A mask's rank is independent of which
  // cut or pair of cuts produced it. Isolated occurrences count too.
  bool spans(uint64_t mask, bool& result) noexcept {
    for (const auto& entry : ranks) {
      if (!work.take()) return false;
      if (entry.mask == mask) {
        result = entry.connected;
        return true;
      }
    }
    if (!work.take(graph.count)) return false;
    ++report.basis_ranks;
    size_t parent[64];
    for (size_t i = 0; i < graph.count; ++i) parent[i] = i;
    size_t components = graph.count;
    for (auto active = mask; active && components > 1; active &= active - 1) {
      if (!work.take()) return false;
      auto [a, b] = edges[__builtin_ctzll(active)];
      while (parent[a] != a) {
        if (!work.take()) return false;
        a = parent[a];
      }
      while (parent[b] != b) {
        if (!work.take()) return false;
        b = parent[b];
      }
      if (a == b) continue;
      parent[a] = b;
      --components;
    }
    result = components == 1;
    return ranks.size() >= 512 || push(ranks, {mask, result}, work, err);
  }

  bool setup(bool& applicable) noexcept {
    applicable = false;
    if (graph.count > 64 || graph.count < 2) return true;
    for (size_t i = 0; i < graph.count; ++i) {
      if (!work.take(graph.words)) return false;
      bool fixed = false;
      for (size_t j = 0; j < graph.words; ++j) fixed |= bool(graph.fixed[i * graph.words + j]);
      if (!fixed || i == graph.first_clone || i == graph.second_clone) free |= uint64_t{1} << i;
    }
    const auto unpinned = size_t(__builtin_popcountll(free));
    if (unpinned > max_free) return true;
    for (size_t i = 0; i < graph.count; ++i) {
      for (size_t j = i + 1; j < graph.count; ++j) {
        if (!work.take()) return false;
        if (hamming(graph.genomes[i], graph.genomes[j]) != 1) continue;
        if (edges.size() == 64) return true;
        if (!push(edges, {i, j}, work, err)) return false;
      }
    }
    ++report.basis_families;
    if (report.basis_max_unpinned < unpinned) report.basis_max_unpinned = unpinned;
    full = edges.size() == 64 ? UINT64_MAX : (uint64_t{1} << edges.size()) - 1;
    if (!spans(full, applicable)) return false;
    return applicable || fail(err, errc::invalid_graph, graph.count, "disconnected occurrence graph");
  }

  bool allow(menu& row, uint64_t hub, uint64_t inside) noexcept {
    if (!work.take(edges.size())) return false;
    uint64_t mask = 0;
    for (size_t i = 0; i < edges.size(); ++i) {
      const auto [a, b] = edges[i];
      const auto endpoints = (uint64_t{1} << a) | (uint64_t{1} << b);
      if ((hub & endpoints) || !(inside & endpoints) || !(~inside & endpoints)) mask |= uint64_t{1} << i;
    }
    bool connected{};
    if (!spans(mask, connected)) return false;
    if (!connected) return true;
    size_t i = row.begin;
    while (i < masks.size() && masks[i] < mask) {
      if (!work.take()) return false;
      ++i;
    }
    if (i < masks.size() && masks[i] == mask) return true;
    if (!work.take(masks.size() - i) || !push(masks, mask, work, err)) return false;
    for (size_t j = masks.size() - 1; j > i; --j) masks[j] = masks[j - 1];
    masks[i] = mask;
    ++row.count;
    return true;
  }

  // In any tree compatible with the split, the two minimal subtrees
  // connecting names within each side share at most one vertex. An
  // edge in both would cross the split. Give the exceptional vertex
  // both colors, even if it is named.
  bool generate(menu& row) noexcept {
    uint64_t forced = 0;
    size_t mixed = absent;
    bool need_inside = false, need_outside = false;
    for (size_t i = 0; i < graph.count; ++i) {
      if (!work.take(graph.words)) return false;
      bool in = false, out = false;
      for (size_t j = 0; j < graph.words; ++j) {
        auto names = graph.fixed[i * graph.words + j];
        if (i == graph.first_clone) names |= graph.free_names[j];
        in |= bool(names & row.cut[j]);
        out |= bool(names & ~row.cut[j]);
      }
      if (i == graph.first_clone || i == graph.second_clone) {
        need_inside |= in;
        need_outside |= out;
      } else if (in && out) {
        if (mixed != absent) return true; // Two forced exceptions. Empty menu.
        mixed = i;
      } else if (in) {
        forced |= uint64_t{1} << i;
      }
    }
    const auto copies = graph.first_clone == absent ? 0 :
        (uint64_t{1} << graph.first_clone) | (uint64_t{1} << graph.second_clone);
    for (size_t i = 0; i < graph.count; ++i) {
      if (mixed != absent && i != mixed) continue;
      const auto hub = uint64_t{1} << i;
      const auto varying = free & ~hub;
      uint64_t chosen = 0;
      do {
        if (!work.take()) return false;
        ++report.basis_assignments;
        const auto inside = forced | chosen;
        // A repeated word may have names on either copy. Relax their
        // actual placements independently across cuts, never across graphs.
        if ((!need_inside || ((inside | hub) & copies)) &&
            (!need_outside || ((~inside | hub) & copies)) && !allow(row, hub, inside)) return false;
        chosen = (chosen - varying) & varying;
      } while (chosen);
    }
    return true;
  }

  bool compare(const uint64_t* a, const uint64_t* b, int& cmp) noexcept {
    for (size_t i = graph.words; i; --i) {
      if (!work.take()) return false;
      if (a[i - 1] == b[i - 1]) continue;
      cmp = a[i - 1] < b[i - 1] ? -1 : 1;
      return true;
    }
    cmp = 0;
    return true;
  }

  bool lookup(const uint64_t* cut, size_t& index) noexcept {
    for (index = 0; index < menus.size(); ++index) {
      int cmp{};
      if (!compare(menus[index].cut, cut, cmp)) return false;
      if (!cmp) return true;
    }
    menu row{cut, masks.size(), 0};
    return generate(row) && push(menus, row, work, err);
  }

  bool prove(topology_network_scope scope, size_t& arity) noexcept {
    arity = 0;
    if (!scope.required_count || scope.required_count > max_cuts) return true;
    const auto cut = [&](size_t i) noexcept { return scope.required + i * graph.words; };
    if (!work.take(scope.required_count) || !order.resize(scope.required_count, err)) return false;
    for (size_t i = 0; i < order.size(); ++i) {
      auto j = i;
      while (j) {
        int cmp{};
        if (!compare(cut(order[j - 1]), cut(i), cmp)) return false;
        if (cmp <= 0) break;
        order[j] = order[j - 1];
        --j;
      }
      order[j] = i;
    }
    restrictive.clear();
    for (const auto i : order) {
      size_t id{};
      if (!lookup(cut(i), id)) return false;
      const auto& row = menus[id];
      if (!row.count) { arity = 1; return true; }
      if (masks[row.begin + row.count - 1] != full && !push(restrictive, id, work, err)) return false;
    }
    // A realizing tree must span an intersection, not merely each
    // individual graph. One connected intersection keeps the pair open.
    for (size_t i = 0; i < restrictive.size(); ++i) {
      const auto& a = menus[restrictive[i]];
      for (size_t j = i + 1; j < restrictive.size(); ++j) {
        const auto& b = menus[restrictive[j]];
        bool connected = false;
        for (size_t x = 0; x < a.count && !connected; ++x)
          for (size_t y = 0; y < b.count && !connected; ++y)
            if (!spans(masks[a.begin + x] & masks[b.begin + y], connected)) return false;
        if (!connected) { arity = 2; return true; }
      }
    }
    return true;
  }
};

} // namespace

bool veto_cut_basis(const cut_basis_request& request, occurrence_view graph, memory_budget& memory,
                    topology_bound_meter& work, topology_near_floor_report& report, bool& veto,
                    error& err) noexcept {
  veto = false;
  basis_search search{graph, memory, work, report, err};
  bool applicable{};
  if (!search.setup(applicable)) return false;
  if (!applicable) return true;
  size_t common{}, singles{}, pairs{};
  if (!search.prove(request.common, common)) return false;
  for (size_t i = 0; i < request.count; ++i) {
    if (!work.take()) return false;
    if (request.outcomes[i] != topology_near_floor_outcome::open) continue;
    size_t arity = common;
    if (!arity && !search.prove(request.scopes[i], arity)) return false;
    if (!arity) return true; // Some open scope still needs the symbolic checker.
    if (arity == 1) ++singles;
    else ++pairs;
  }
  ++report.basis_vetoes;
  report.basis_singles += singles;
  report.basis_pairs += pairs;
  veto = true;
  return true;
}

} // namespace matsen::topology_network_detail
