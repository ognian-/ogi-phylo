#include "topology_family.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::family {
namespace {

template <class T>
int compare(T a, T b) noexcept {
  return a < b ? -1 : int(a != b);
}

template <class Compare>
bool sort_ids(uint64_t* ids, size_t count, topology_bound_meter& work, Compare by) noexcept {
  const auto cmp = [](void* data, uint64_t a, uint64_t b, int& result) noexcept {
    return (*static_cast<Compare*>(data))(a, b, result);
  };
  const auto swap = [](void* data, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<topology_bound_meter*>(data)->take();
  };
  return ogi::controlled_fallible_sort_u64(ids, count, cmp, &by, {&work, swap});
}

bool rank_tips(const graph& g, bool node_ids, buffer<uint64_t>& tips, topology_bound_meter& work,
               error& err) noexcept {
  for (const auto i : tips) {
    if (!work.take()) return false;
    const auto& n = g.nodes[i];
    if (n.sample_count > 1) return fail(err, errc::invalid_graph, i, "condensed tips are unsupported");
    const auto name = n.sample_count ? g.samples[n.samples_begin] : text_ref{};
    if (node_ids && name.size)
      return fail(err, errc::invalid_graph, i, "node-id identity requires all tips to be unnamed");
    if (!node_ids && !name.size) return fail(err, errc::invalid_graph, i, "each tip needs one nonempty name");
  }
  const auto by_identity = [&](uint64_t a, uint64_t b, int& result) noexcept {
    if (!work.take()) return false;
    if (node_ids) {
      result = compare(g.nodes[a].source_id, g.nodes[b].source_id);
      return true;
    }
    const auto x = g.samples[g.nodes[a].samples_begin], y = g.samples[g.nodes[b].samples_begin];
    for (uint64_t j = 0; j < x.size && j < y.size; ++j) {
      if (!work.take()) return false;
      result = compare(g.strings[x.offset + j], g.strings[y.offset + j]);
      if (result) return true;
    }
    result = compare(x.size, y.size);
    return true;
  };
  if (!sort_ids(tips.data(), tips.size(), work, by_identity)) return false;
  for (size_t i = 1; i < tips.size(); ++i) {
    int result{};
    if (!by_identity(tips[i - 1], tips[i], result)) return false;
    if (!result) return fail(err, errc::invalid_graph, tips[i], "duplicate tip identity");
  }
  return true;
}

struct raw_node {
  size_t begin{}, end{}, pending{}, post{};
};

struct reader {
  const graph& g;
  topology_bound_meter& work;
  error& err;
  family_graph& out;
  memory_budget& memory;
  buffer<raw_node> rows{memory, true};
  buffer<uint64_t> edges{memory, true}, order{memory, true}, masks{memory, true};
  size_t slot_count{};

  // Native decoding has not finalized adjacency. Build a private edge
  // permutation and run Kahn's algorithm from the unique source.
  bool index() noexcept {
    if (g.format != source_format::native || g.finalized || !g.edges.size() ||
        g.metrics.native_clade_groups_repaired || g.metrics.native_clade_edges_reassigned)
      return fail(err, errc::invalid_graph, 0, "expected a nonempty unrepaired native DAG");
    if (g.nodes.size() > SIZE_MAX || g.edges.size() > SIZE_MAX)
      return fail(err, errc::overflow, 0, "topology input dimensions overflow");
    if (!work.take(g.nodes.size()) || !rows.resize(g.nodes.size(), err) || !work.take(g.edges.size()) ||
        !edges.resize(g.edges.size(), err) || !order.reserve(rows.size(), err) ||
        !out.tips.reserve(rows.size(), err))
      return false;
    for (size_t i = 0; i < edges.size(); ++i) {
      if (!work.take()) return false;
      const auto& e = g.edges[i];
      if (e.parent >= rows.size() || e.child >= rows.size())
        return fail(err, errc::invalid_graph, i, "invalid native edge endpoint");
      ++rows[e.parent].end;
      ++rows[e.child].pending;
    }
    size_t cursor{};
    for (size_t i = 0; i < rows.size(); ++i) {
      if (!work.take()) return false;
      auto& row = rows[i];
      if (!row.pending && !order.push(i, err)) return false;
      if (!row.end && !out.tips.push(i, err)) return false;
      cursor += row.end;
      row.begin = row.end = cursor;
    }
    if (order.size() != 1) return fail(err, errc::invalid_graph, 0, "expected exactly one native DAG root");
    for (size_t i = 0; i < edges.size(); ++i) {
      if (!work.take()) return false;
      edges[--rows[g.edges[i].parent].begin] = i;
    }
    for (size_t i = 0; i < order.size(); ++i) {
      if (!work.take()) return false;
      auto& row = rows[order[i]];
      row.post = rows.size() - 1 - i;
      for (size_t j = row.begin; j < row.end; ++j) {
        if (!work.take()) return false;
        const auto child = g.edges[edges[j]].child;
        if (!--rows[child].pending && !order.push(child, err)) return false;
      }
    }
    return order.size() == rows.size() ||
           fail(err, errc::invalid_graph, 0, "native DAG contains a cycle or unreachable nodes");
  }

  uint64_t* mask(size_t i) noexcept { return masks.data() + i * out.words; }

  bool validate() noexcept {
    out.words = 1 + (out.tips.size() - 1) / 64;
    uint64_t extent{};
    if (!checked_mul(rows.size(), out.words, extent) || extent > SIZE_MAX)
      return fail(err, errc::overflow, 0, "topology mask dimensions overflow");
    if (!work.take(extent) || !masks.resize(extent, err)) return false;
    for (size_t rank = 0; rank < out.tips.size(); ++rank) {
      if (!work.take()) return false;
      mask(out.tips[rank])[rank / 64] = uint64_t{1} << (rank % 64);
    }
    const auto by_raw_slot = [&](uint64_t a, uint64_t b, int& result) noexcept {
      if (!work.take()) return false;
      const auto& x = g.edges[a];
      const auto& y = g.edges[b];
      result = x.clade == y.clade ? compare(x.child, y.child) : compare(x.clade, y.clade);
      return true;
    };
    for (size_t k = order.size(); k-- > 0;) {
      if (!work.take()) return false;
      const auto i = order[k];
      const auto& row = rows[i];
      if (!sort_ids(edges.data() + row.begin, row.end - row.begin, work, by_raw_slot)) return false;
      const auto before = slot_count;
      for (size_t j = row.begin; j < row.end;) {
        const auto& first = g.edges[edges[j++]];
        ++slot_count;
        const auto* part = mask(first.child);
        if (!work.take(out.words)) return false;
        for (size_t w = 0; w < out.words; ++w) {
          if (mask(i)[w] & part[w])
            return fail(err, errc::invalid_graph, i, "native slots have overlapping tip sets");
          mask(i)[w] |= part[w];
        }
        while (j < row.end && g.edges[edges[j]].clade == first.clade) {
          if (!work.take(out.words)) return false;
          const auto child = g.edges[edges[j]].child;
          if (child == g.edges[edges[j - 1]].child)
            return fail(err, errc::invalid_graph, i, "duplicate native slot choice");
          for (size_t w = 0; w < out.words; ++w)
            if (mask(child)[w] != part[w])
              return fail(err, errc::invalid_graph, i, "native slot alternatives span different tips");
          ++j;
        }
      }
      if ((slot_count - before == 1) != (k == 0))
        return fail(err, errc::invalid_graph, i, "only the native UA must have exactly one slot");
    }
    for (size_t w = 0; w < out.words; ++w) {
      if (!work.take()) return false;
      const size_t bits = out.tips.size() - w * 64;
      const auto expected = bits >= 64 ? UINT64_MAX : (uint64_t{1} << bits) - 1;
      if (mask(order[0])[w] != expected)
        return fail(err, errc::invalid_graph, w, "native UA does not cover all tips");
    }
    return true;
  }

  // Intern by exact numeric mask order. Every strict subset gets a smaller
  // ID, even when two physical parents of one clade have different partitions.
  bool intern() noexcept {
    const auto by_mask = [&](uint64_t a, uint64_t b, int& result) noexcept {
      for (size_t w = out.words; w-- > 0;) {
        if (!work.take()) return false;
        result = compare(mask(a)[w], mask(b)[w]);
        if (result) break;
      }
      return true;
    };
    if (!sort_ids(order.data(), order.size(), work, by_mask) || !work.take(rows.size()) ||
        !out.nodes.resize(rows.size(), err))
      return false;
    for (size_t i = 0; i < order.size(); ++i) {
      int different{1};
      if (i && !by_mask(order[i - 1], order[i], different)) return false;
      if (different) ++out.clades;
      out.nodes[rows[order[i]].post].clade = out.clades - 1;
    }
    if (!out.masks.reserve(out.clades * out.words, err)) return false;
    for (const auto id : order) {
      if (!work.take()) return false;
      if (out.nodes[rows[id].post].clade * out.words == out.masks.size()) {
        if (!work.take(out.words)) return false;
        for (size_t w = 0; w < out.words; ++w)
          if (!out.masks.push(mask(id)[w], err)) return false;
      }
    }
    return true;
  }

  bool emit() noexcept {
    if (!out.slots.reserve(slot_count, err) || !out.children.reserve(edges.size(), err)) return false;
    for (size_t i = 0; i < rows.size(); ++i) {
      if (!work.take()) return false;
      order[rows[i].post] = i;
    }
    // Validation proved a bijection between each parent's raw slot keys
    // and child clades. Only now is regrouping by clade safe.
    const auto by_clade = [&](uint64_t a, uint64_t b, int& result) noexcept {
      if (!work.take()) return false;
      const auto x = rows[g.edges[a].child].post, y = rows[g.edges[b].child].post;
      result = compare(out.nodes[x].clade, out.nodes[y].clade);
      if (!result) result = compare(x, y);
      return true;
    };
    for (const auto i : order) {
      if (!work.take()) return false;
      const auto& row = rows[i];
      if (!sort_ids(edges.data() + row.begin, row.end - row.begin, work, by_clade)) return false;
      auto& node = out.nodes[row.post];
      node.begin = out.slots.size();
      for (size_t j = row.begin; j < row.end; ++j) {
        if (!work.take()) return false;
        const auto child = rows[g.edges[edges[j]].child].post;
        const auto clade = out.nodes[child].clade;
        if (!node.count || out.slots[out.slots.size() - 1].clade != clade) {
          if (!out.slots.push({clade, out.children.size(), 0}, err)) return false;
          ++node.count;
        }
        if (!out.children.push(child, err)) return false;
        ++out.slots[out.slots.size() - 1].count;
      }
    }
    return true;
  }
};

}  // namespace

bool intake(const graph& g, bool node_ids, memory_budget& memory, topology_bound_meter& work,
            family_graph& out, error& err) noexcept {
  family_graph result{memory};
  reader input{g, work, err, result, memory};
  if (!input.index() || !rank_tips(g, node_ids, result.tips, work, err) || !input.validate() ||
      !input.intern() || !input.emit())
    return false;
  out = static_cast<family_graph&&>(result);
  return true;
}

}  // namespace matsen::family
