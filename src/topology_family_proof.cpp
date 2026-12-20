#include "topology_family_proof.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::family {
namespace {

// The checker consumes only the validated graph. The comparison sink rejects a
// mismatch, so no index, loop bound or allocation comes from certificate bytes.
// Sets in this implementation are increasing lists of local parent numbers.
// Packed bits exist only while writing the portable representation.
struct row {
  size_t begin, count, gate;
};
// In the compressed binary trie an even link 2*i names row i, an odd link
// 2*i+1 names branch i. Both arrays have elements larger than two bytes.
struct branch {
  size_t parent, child[2];
};
struct rows {
  buffer<row> entries;
  buffer<size_t> parents;
  buffer<branch> branches;
  size_t root{};
  explicit rows(memory_budget& m) noexcept : entries{m, true}, parents{m, true}, branches{m, true} {}
  void clear() noexcept {
    entries.clear();
    parents.clear();
    branches.clear();
    root = 0;
  }
};

struct group {
  size_t begin, count, leaves;
};
struct completed {
  row physical;
  size_t next;
};
struct projection {
  row projected;
  size_t state, first_target;
};

int order(size_t a, size_t b) noexcept { return a < b ? -1 : int(a != b); }

struct checker {
  const family_graph& graph;
  bool support;
  memory_budget& memory;
  topology_bound_meter& work;
  proof_detail::writer wire;
  family_circuit& shapes;
  error& err;

  buffer<uint64_t> nodes{memory, true}, words{memory, true};
  buffer<size_t> heads{memory, true}, realized_by{memory, true};
  buffer<completed> states{memory, true};
  buffer<projection> projections{memory, true};
  buffer<uint64_t> sequence{memory, true};
  buffer<size_t> projected{memory, true}, common{memory, true};
  rows choices{memory}, even{memory}, odd{memory};

  template <class T>
  bool add(buffer<T>& values, const T& value) noexcept {
    if (values.size() == values.capacity() && !work.take(values.size())) return false;
    return work.take() && values.push(value, err);
  }

  template <class Compare>
  bool sort(buffer<uint64_t>& indices, Compare compare) noexcept {
    const auto cmp = [](void* data, uint64_t a, uint64_t b, int& result) noexcept {
      return (*static_cast<Compare*>(data))(a, b, result);
    };
    const auto swap = [](void* data, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(data)->take();
    };
    return ogi::controlled_fallible_sort_u64(indices.data(), indices.size(), cmp, &compare, {&work, swap});
  }

  bool operation(family_circuit& circuit, size_t& a, size_t b, bool product) noexcept {
    if (!add(circuit.gates, {a, b, product})) return false;
    a = circuit.gates.size();
    return true;
  }

  bool credit(family_circuit& circuit, const family_node& node, size_t gate) noexcept {
    if (!support || !node.count || node.clade == graph.nodes[graph.nodes.size() - 1].clade) return true;
    return add(circuit.marks, {gate, node.clade});
  }

  // Reverse the order of both reductions. Every target contributes a route,
  // even when several targets realize exactly the same topology.
  bool physical(family_circuit& routes) noexcept {
    buffer<size_t> gates{memory, true};
    for (const auto& node : graph.nodes) {
      size_t product = 0;
      for (size_t i = node.count; i; --i) {
        const auto& slot = graph.slots[node.begin + i - 1];
        if (!work.take() || !work.take(slot.count)) return false;
        size_t sum = gates[graph.children[slot.begin + slot.count - 1]];
        for (size_t j = slot.count - 1; j; --j)
          if (!operation(routes, sum, gates[graph.children[slot.begin + j - 1]], false)) return false;
        if (i == node.count)
          product = sum;
        else if (!operation(routes, product, sum, true))
          return false;
      }
      if (!credit(routes, node, product) || !add(gates, product)) return false;
    }
    routes.root = gates[gates.size() - 1];
    return true;
  }

  // Each branch tests membership of a parent. Tests increase along a path,
  // so a single forward cursor suffices even for multiword owner sets.
  size_t* descend(rows& table, const size_t* parents, size_t count, size_t stop) noexcept {
    size_t* link = &table.root;
    size_t i = 0;
    if (!work.take(count)) return nullptr;
    while (*link & 1) {
      if (!work.take()) return nullptr;
      auto& split = table.branches[*link / 2];
      if (split.parent >= stop) break;
      while (i < count && parents[i] < split.parent) ++i;
      link = &split.child[i < count && parents[i] == split.parent];
    }
    return link;
  }

  // Return the identical row if present, otherwise index the new row. The
  // first parent on which two sets differ determines the insertion point.
  // Reacquire the link after growing the buffer of branches.
  bool locate(rows& table, const size_t* parents, size_t count, size_t proposed, size_t& found) noexcept {
    const auto* leaf = descend(table, parents, count, SIZE_MAX);
    if (!leaf || !work.take(count)) return false;
    found = *leaf / 2;
    const auto& other = table.entries[found];
    const auto* prior = table.parents.data() + other.begin;
    size_t i = 0;
    while (i < count && i < other.count && parents[i] == prior[i]) ++i;
    if (i == count && i == other.count) return true;
    const bool present = i == other.count || (i < count && parents[i] < prior[i]);
    const size_t pivot = present ? parents[i] : prior[i];
    if (!add(table.branches, {pivot, {}})) return false;
    auto* link = descend(table, parents, count, pivot);
    if (!link) return false;
    const auto index = table.branches.size() - 1;
    table.branches[index].child[present] = 2 * proposed;
    table.branches[index].child[!present] = *link;
    *link = 2 * index + 1;
    found = proposed;
    return true;
  }

  // Retain direct comparison for small groups. Index larger tables separately
  // so the order of the rows, gates and wire events stays first occurrence.
  bool combine(rows& table, const size_t* parents, size_t count, size_t gate) noexcept {
    const size_t size = table.entries.size();
    if (size < 16) {
      for (auto& entry : table.entries) {
        if (!work.take()) return false;
        if (count != entry.count) continue;
        if (!work.take(count)) return false;
        size_t i = 0;
        while (i < count && table.parents[entry.begin + i] == parents[i]) ++i;
        if (i == count) return operation(shapes, entry.gate, gate, false);
      }
    } else {
      size_t found{};
      // The initial root already refers to row zero. Build once, even if the
      // next several calls merge into one of the first sixteen rows.
      if (table.branches.empty()) {
        for (size_t i = 1; i < size; ++i) {
          const auto& r = table.entries[i];
          if (!locate(table, table.parents.data() + r.begin, r.count, i, found)) return false;
        }
      }
      if (!locate(table, parents, count, size, found)) return false;
      if (found != size) return operation(shapes, table.entries[found].gate, gate, false);
    }
    if (!add(table.entries, {table.parents.size(), count, gate})) return false;
    for (size_t i = 0; i < count; ++i)
      if (!add(table.parents, parents[i])) return false;
    return true;
  }

  bool mask(const size_t* set, size_t count) noexcept {
    if (!work.take(words.size()) || !work.take(count)) return false;
    for (auto& w : words) w = 0;
    for (size_t i = 0; i < count; ++i) words[set[i] / 64] |= uint64_t{1} << (set[i] % 64);
    return wire.list(words.data(), words.size());
  }

  bool report(const rows& table, char tag) noexcept {
    size_t i = 0;
    for (const auto& entry : table.entries)
      if (!wire.event(tag, i++, entry.gate) || !mask(table.parents.data() + entry.begin, entry.count))
        return false;
    return true;
  }

  // Test each completed child class of this clade against all parent slots.
  // A match is existential for each parent. Scan the actual realizing nodes
  // of the state, independently of any inverse node-to-state index.
  bool find_owners(group g, size_t slot_index, size_t clade) noexcept {
    projections.clear();
    projected.clear();
    sequence.clear();
    for (size_t link = heads[clade]; link; link = states[link - 1].next) {
      const auto child = states[link - 1].physical;
      const size_t start = projected.size();
      size_t offset = 0, first = SIZE_MAX;
      for (size_t i = 0; i < g.count; ++i) {
        const auto& node = graph.nodes[nodes[g.begin + i]];
        const auto& slot = graph.slots[node.begin + slot_index];
        if (!work.take()) return false;
        for (size_t j = 0; j < slot.count; ++j) {
          if (!work.take(child.count)) return false;
          const auto target = graph.children[slot.begin + j];
          size_t p = 0;
          while (p < child.count && realized_by[child.begin + p] != target) ++p;
          if (p == child.count) continue;
          if (first == SIZE_MAX) first = offset + j;
          if (!add(projected, i)) return false;
          break;
        }
        offset += slot.count;
      }
      if (first == SIZE_MAX) continue;
      if (!add(sequence, uint64_t(projections.size())) ||
          !add(projections, {{start, projected.size() - start, child.gate}, link - 1, first}))
        return false;
    }
    // Wire order is first accepting target, then most recently completed
    // state. This is purely a serialization rule, independent of set equality.
    if (!sort(sequence, [&](uint64_t a, uint64_t b, int& cmp) noexcept {
          const auto& x = projections[a];
          const auto& y = projections[b];
          cmp = order(x.first_target, y.first_target);
          if (!cmp) cmp = order(y.state, x.state);
          return work.take();
        }))
      return false;
    choices.clear();
    for (const auto index : sequence) {
      const auto& p = projections[index];
      const size_t* set = projected.data() + p.projected.begin;
      if (!wire.event('O', p.state, p.projected.gate) || !mask(set, p.projected.count) ||
          !combine(choices, set, p.projected.count, p.projected.gate))
        return false;
    }
    return report(choices, 'C');
  }

  bool advance(const rows& prefix, bool initial, rows& next) noexcept {
    next.clear();
    for (size_t i = 0; i < prefix.entries.size(); ++i) {
      const auto& a = prefix.entries[i];
      for (size_t j = 0; j < choices.entries.size(); ++j) {
        const auto& b = choices.entries[j];
        common.clear();
        // Merge two sorted parent lists. The empty intersection still earns a
        // T record, proving the entire Cartesian product was considered.
        size_t l = 0, r = 0;
        while (l < a.count && r < b.count) {
          if (!work.take()) return false;
          const size_t x = prefix.parents[a.begin + l], y = choices.parents[b.begin + r];
          if (x == y && !add(common, x)) return false;
          if (x <= y) ++l;
          if (y <= x) ++r;
        }
        if (!wire.event('T', i, j) || !mask(common.data(), common.size())) return false;
        ++shapes.products;
        if (common.empty()) continue;
        size_t gate = initial ? b.gate : a.gate;
        if (!initial && !operation(shapes, gate, b.gate, true)) return false;
        if (!combine(next, common.data(), common.size(), gate)) return false;
      }
    }
    if (next.entries.empty()) return fail(err, errc::invalid_graph, 0, "missing compatible topology prefix");
    if (next.entries.size() > shapes.max_prefix) shapes.max_prefix = next.entries.size();
    return report(next, 'B');
  }

  bool visit(group g, bool ua) noexcept {
    const auto& node = graph.nodes[nodes[g.begin]];
    if (!wire.event('P', node.clade, node.count, g.count) || !wire.list(nodes.data() + g.begin, g.count))
      return false;
    if (g.count > shapes.max_partition_nodes) shapes.max_partition_nodes = g.count;
    if (!work.take(g.count) || !words.resize((g.count - 1) / 64 + 1, err)) return false;
    even.clear();
    if (!even.parents.resize(g.count, err) || !add(even.entries, {0, g.count, 0})) return false;
    for (size_t i = 0; i < g.count; ++i) even.parents[i] = i;
    for (size_t k = 0; k < node.count; ++k) {
      const auto clade = graph.slots[node.begin + k].clade;
      if (!wire.event('S', k, clade)) return false;
      for (size_t i = 0; i < g.count; ++i) {
        const auto parent = nodes[g.begin + i];
        const auto& slot = graph.slots[graph.nodes[parent].begin + k];
        if (!wire.event('I', parent, slot.count) ||
            !wire.list(graph.children.data() + slot.begin, slot.count))
          return false;
      }
      if (!find_owners(g, k, clade) || !advance(k % 2 ? odd : even, !k, k % 2 ? even : odd)) return false;
    }
    const auto& final = node.count % 2 ? odd : even;
    if (ua) {
      if (final.entries.size() != 1) return fail(err, errc::invalid_graph, 0, "invalid UA transitions");
      shapes.root = final.entries[0].gate;
      return true;
    }
    for (const auto& x : final.entries) {
      const auto* set = final.parents.data() + x.begin;
      if (!wire.event('D', states.size(), x.gate) || !mask(set, x.count) || !credit(shapes, node, x.gate) ||
          !add(states, {{realized_by.size(), x.count, x.gate}, heads[node.clade]}))
        return false;
      heads[node.clade] = states.size();
      for (size_t i = 0; i < x.count; ++i)
        if (!add(realized_by, size_t(nodes[g.begin + set[i]]))) return false;
    }
    shapes.states = states.size();
    return true;
  }

  bool partition_order(size_t a, size_t b, int& cmp) noexcept {
    if (!work.take()) return false;
    const auto& x = graph.nodes[a];
    const auto& y = graph.nodes[b];
    cmp = order(x.clade, y.clade);
    if (!cmp) cmp = order(x.count, y.count);
    for (size_t i = 0; !cmp && i < x.count; ++i) {
      if (!work.take()) return false;
      cmp = order(graph.slots[x.begin + i].clade, graph.slots[y.begin + i].clade);
    }
    return true;
  }

  bool run() noexcept {
    if (!wire.start() || !wire.event('H', support, graph.nodes.size(), graph.slots.size(),
                                     graph.children.size(), graph.clades))
      return false;
    if (!work.take(graph.clades) || !heads.resize(graph.clades, err)) return false;
    // Sort exact signatures. The certificate orders groups by cardinality,
    // breaking ties by descending least physical node, and members descending.
    const size_t ua = graph.nodes.size() - 1;
    for (size_t v = 0; v < ua; ++v)
      if (!add(nodes, uint64_t(v))) return false;
    if (!sort(nodes, [&](uint64_t a, uint64_t b, int& cmp) noexcept {
          if (!partition_order(a, b, cmp)) return false;
          if (!cmp) cmp = order(b, a);
          return true;
        }))
      return false;
    buffer<group> groups{memory, true};
    buffer<uint64_t> schedule{memory, true};
    for (size_t i = 0; i < ua;) {
      size_t j = i + 1;
      while (j < ua) {
        int cmp{};
        if (!partition_order(nodes[i], nodes[j], cmp)) return false;
        if (cmp) break;
        ++j;
      }
      const size_t offset = graph.nodes[nodes[i]].clade * graph.words;
      size_t leaves = 0;
      if (!work.take(graph.words)) return false;
      for (size_t w = 0; w < graph.words; ++w)
        leaves += size_t(__builtin_popcountll(graph.masks[offset + w]));
      if (!add(schedule, uint64_t(groups.size())) || !add(groups, {i, j - i, leaves})) return false;
      i = j;
    }
    if (!sort(schedule, [&](uint64_t a, uint64_t b, int& cmp) noexcept {
          const auto x = groups[a], y = groups[b];
          cmp = order(x.leaves, y.leaves);
          if (!cmp) cmp = order(nodes[y.begin + y.count - 1], nodes[x.begin + x.count - 1]);
          return work.take();
        }))
      return false;
    for (const auto id : schedule)
      if (!visit(groups[id], false)) return false;
    if (!add(nodes, uint64_t(ua)) || !visit({ua, 1, 0}, true)) return false;
    return wire.event('Z', shapes.root, shapes.states, shapes.products, shapes.gates.size(),
                      shapes.max_prefix, shapes.max_partition_nodes);
  }
};

}  // namespace

bool check_counts(const family_graph& graph, bool support, memory_budget& memory, topology_bound_meter& work,
                  ogi::io::byte_sink sink, family_circuit& shapes, family_circuit& routes,
                  error& err) noexcept {
  if (graph.nodes.size() < 2 || graph.nodes[graph.nodes.size() - 1].count != 1)
    return fail(err, errc::invalid_graph, 0, "expected unary topology UA");
  family_circuit distinct{memory}, physical{memory};
  checker independent{graph, support, memory, work, {work, sink}, distinct, err};
  if (!independent.run() || !independent.physical(physical) || !work.take(0)) return false;
  shapes = static_cast<family_circuit&&>(distinct);
  routes = static_cast<family_circuit&&>(physical);
  return true;
}

}  // namespace matsen::family
