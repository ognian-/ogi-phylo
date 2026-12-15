#include "larch3_root.hpp"

#include <larch3/leaf_set.hpp>
#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {

// Cover IDs and production IDs are private to the builder. A production
// partitions one named cover into disjoint nonempty child covers. All
// aliases of that partition contribute their observed outgoing choices.
struct cover {
  leaf_set_handle leaves{};
  uint64_t minimum{}, next{none}, first{none};
};
struct production {
  row_span parts{};
  uint64_t cover{}, next{none}, first_edge{none}, rank{none};
};
struct history { uint64_t production{}, next{none}; };
struct mapping { uint64_t cover{none}, production{none}; };

struct builder {
  problem& p;
  memory_budget& memory{p.memory};
  plateau_detail::meter& work{p.work};
  error& err{p.err};
  storage_pool pool{};
  leaf_set_store names{};
  leaf_set_workspace frontier{memory};
  buffer<leaf_set_handle> operands{memory, true};
  buffer<cover> sets{memory, true};
  buffer<uint64_t> buckets{memory, true}, slots{memory, true};
  buffer<production> rules{memory, true};
  buffer<history> edges{memory, true};
  uint64_t root{none};

  // All donors share one exact Patricia store keyed by terminal rank.
  // The grammar retains handles only. A comb extending one tip at a time
  // changes at most one path of rank bits per extension.
  bool intern(leaf_set_handle key, uint64_t minimum, uint64_t& id) noexcept {
    if (!work.take()) return false;
    if (sets.size() >= buckets.size()) {
      const auto count = sets.empty() ? 1024 : sets.size() * 2;
      if (!work.take(count + sets.size()) || !buckets.resize(count, err)) return false;
      for (auto& head : buckets) head = none;
      for (size_t i = 0; i < sets.size(); ++i) {
        auto& head = buckets[sets[i].leaves.id % count];
        sets[i].next = head;
        head = i;
      }
    }
    auto& head = buckets[key.id % buckets.size()];
    for (auto k = head; k != none; k = sets[k].next) {
      if (!work.take()) return false;
      if (names.exact_equal(sets[k].leaves, key)) { id = k; return true; }
    }
    id = sets.size();
    if (!sets.push({key, minimum, head}, err)) return false;
    head = id;
    return true;
  }

  // A single multiway union avoids constructing a succession of
  // intermediate covers at wide nodes. Binary joins need no workspace.
  bool combine(const buffer<uint64_t>& parts, uint64_t& id) noexcept {
    if (!work.take(parts.size())) return false;
    leaf_set_handle key{};
    bool overlap{}, ok{};
    const auto& metrics = names.metrics();
    const auto visits = metrics.union_node_visits + metrics.multiway_node_visits;
    const auto bytes = names.index_bytes();
    if (parts.size() == 2) {
      ok = names.unite(sets[parts[0]].leaves, sets[parts[1]].leaves, key, overlap, err);
    } else {
      if (parts.size() > frontier.capacity()) {
        const auto twice = 2 * frontier.capacity();
        const auto count = twice < parts.size() ? parts.size() : twice;
        if (!work.take(64 * count) || !frontier.reserve(count, err)) return false;
      }
      operands.clear();
      for (auto part : parts) if (!operands.push(sets[part].leaves, err)) return false;
      ok = names.unite_many(operands.data(), operands.size(), frontier, key, overlap, err);
    }
    // Include visits and index growth even on failed unions.
    if (!work.take(metrics.union_node_visits + metrics.multiway_node_visits - visits) ||
        !work.take((names.index_bytes() - bytes) / sizeof(uint64_t)) || !ok) return false;
    if (overlap) return p.invalid("root grammar child covers overlap");
    return intern(key, sets[parts[0]].minimum, id);
  }

  bool insert(mapping& out, const buffer<uint64_t>& parts) noexcept {
    auto& head = sets[out.cover].first;
    for (auto k = head; k != none; k = rules[k].next) {
      if (!work.take()) return false;
      const auto prior = rules[k].parts;
      if (prior.count != parts.size()) continue;
      if (!work.take(prior.count)) return false;
      size_t i = 0;
      while (i < prior.count && slots[prior.begin + i] == parts[i]) ++i;
      if (i == prior.count) { out.production = k; return true; }
    }
    out.production = rules.size();
    if (!rules.push({{slots.size(), parts.size()}, out.cover, head}, err)) return false;
    head = out.production;
    for (auto part : parts) if (!slots.push(part, err)) return false;
    return true;
  }

  bool add(const graph& g, const buffer<uint64_t>& leaves) noexcept {
    buffer<mapping> mapped{memory, true};
    buffer<uint64_t> parts{memory, true};
    if (leaves.size() != p.leaves.size() || g.topological.size() != g.nodes.size())
      return p.invalid("inconsistent root grammar input");
    if (!work.take(g.nodes.size()) || !mapped.resize(g.nodes.size(), err)) return false;
    for (size_t i = 0; i < leaves.size(); ++i) {
      const auto v = leaves[i];
      if (v >= g.nodes.size() || g.nodes[v].kind != node_kind::leaf || mapped[v].cover != none)
        return p.invalid("invalid root grammar leaf rank");
      leaf_set_handle single{};
      if (!names.singleton(i, single, err) || !intern(single, i, mapped[v].cover)) return false;
    }
    for (size_t pos = g.topological.size(); pos; --pos) {
      const auto u = g.topological[pos - 1];
      const auto& parent = g.nodes[u];
      if (parent.kind == node_kind::leaf) continue;
      if (!work.take(1 + 2 * parent.outgoing_count)) return false;
      parts.clear();
      for (size_t j = 0; j < parent.outgoing_count; ++j) {
        const auto& edge = g.edges[g.outgoing[parent.outgoing_begin + j]];
        const auto child = mapped[edge.child].cover;
        if (child == none) return p.invalid("root grammar child without cover");
        if (edge.clade == parts.size()) {
          if (!parts.push(child, err)) return false;
        } else if (edge.clade >= parts.size() || parts[edge.clade] != child) {
          return p.invalid("root grammar alternatives disagree on the named cover");
        }
      }
      if (u == g.root) {
        if (parts.size() != 1 || sets[parts[0]].leaves.count != leaves.size() ||
            (root != none && root != parts[0])) return p.invalid("root grammar UA cover mismatch");
        root = parts[0];
        continue;
      }
      if (parts.size() < 2) return fail(err, errc::unsupported, u, "unary root grammar partition");
      // Sibling covers are disjoint, so their first ranks decide lexical order.
      if (!work.take(20 * parts.size())) return false;
      ogi::sort(parts.begin(), parts.end(), [&](auto a, auto b) {
        return sets[a].minimum < sets[b].minimum;
      });
      if (!combine(parts, mapped[u].cover) || !insert(mapped[u], parts)) return false;
      auto& head = rules[mapped[u].production].first_edge;
      for (size_t j = 0; j < parent.outgoing_count; ++j) {
        const auto& edge = g.edges[g.outgoing[parent.outgoing_begin + j]];
        const auto child = mapped[edge.child].production;
        if (child == none) continue; // A singleton slot has one mandatory terminal.
        // The child's cover identifies exactly one slot under this partition.
        if (!edges.push({child, head}, err)) return false;
        head = edges.size() - 1;
      }
    }
    return work.take(0);
  }

  // D1 ranks compare tuples of covers, each itself a sorted tuple of
  // terminal ranks. Distinct covers can share long prefixes. Charge those
  // comparisons as they happen and allow a failed meter to abort the sort.
  bool before(uint64_t a, uint64_t b, bool& less) noexcept {
    const auto x = rules[a].parts, y = rules[b].parts;
    for (size_t j = 0; j < x.count && j < y.count; ++j) {
      if (!work.take()) return false;
      const auto u = slots[x.begin + j], v = slots[y.begin + j];
      if (u == v) continue;
      if (sets[u].minimum != sets[v].minimum) {
        less = sets[u].minimum < sets[v].minimum;
        return true;
      }
      const auto visits = names.metrics().comparison_node_visits;
      less = names.compare(sets[u].leaves, sets[v].leaves) < 0;
      return work.take(names.metrics().comparison_node_visits - visits);
    }
    less = x.count < y.count;
    return true;
  }

  bool rank(buffer<uint64_t>& ids) noexcept {
    buffer<uint64_t> tmp{memory, true};
    const auto n = rules.size();
    if (!work.take(2 * n) || !ids.resize(n, err) || !tmp.resize(n, err)) return false;
    for (size_t i = 0; i < n; ++i) ids[i] = i;
    for (size_t step = 1; step < n; step *= 2) {
      if (!work.take(n)) return false;
      for (size_t pos = 0; pos < n; pos += 2 * step) {
        const size_t middle = pos + step < n ? pos + step : n;
        const size_t end = pos + 2 * step < n ? pos + 2 * step : n;
        size_t left = pos, right = middle;
        for (size_t i = pos; i < end; ++i) {
          bool less = right == end;
          if (!less && left < middle && !before(ids[left], ids[right], less)) return false;
          tmp[i] = less ? ids[left++] : ids[right++];
        }
      }
      ogi::swap(ids, tmp);
    }
    for (size_t i = 0; i < n; ++i) rules[ids[i]].rank = i;
    return true;
  }

  bool finish() noexcept {
    if (root == none || rules.empty()) return p.invalid("empty root grammar");
    buffer<uint64_t> ids{memory, true}, seen{memory, true}, sizes{memory, true};
    const auto n = rules.size(), total = n + p.leaves.size();
    if (!rank(ids) || !work.take(4 * total + sets.size()) || !seen.resize(n, err) ||
        !sizes.resize(total, err) || !p.nodes.resize(total, err) || !p.order.resize(total, err)) return false;
    for (auto& parent : seen) parent = none;
    for (size_t i = 0; i < total; ++i) p.order[i] = i;
    for (size_t i = 0; i < p.leaves.size(); ++i) {
      p.nodes[n + i].rank = i;
      sizes[n + i] = 1;
    }
    // Sort the per-cover chains once, so every occurrence of that cover
    // receives the same choices in the same canonical order.
    for (auto& set : sets) set.first = none;
    for (size_t i = n; i; --i) {
      auto& rule = rules[ids[i - 1]];
      auto& set = sets[rule.cover];
      sizes[rule.rank] = set.leaves.count;
      rule.next = set.first;
      set.first = ids[i - 1];
    }
    // Only UA children can cover the entire leaf set, since all other
    // partitions split strictly. Every donor's UA spans this exact cover.
    for (auto k = sets[root].first; k != none; k = rules[k].next)
      if (!p.roots.push(rules[k].rank, err)) return false;
    if (p.roots.empty()) return p.invalid("root grammar has no root partition");
    uint64_t marks = 0;
    for (size_t i = 0; i < n; ++i) {
      const auto& rule = rules[ids[i]];
      for (auto e = rule.first_edge; e != none; e = edges[e].next) {
        if (!work.take()) return false;
        seen[edges[e].production] = i;
      }
      p.nodes[i].slots = {p.slots.size(), rule.parts.count};
      for (size_t j = 0; j < rule.parts.count; ++j) {
        if (!work.take()) return false;
        const auto& part = sets[slots[rule.parts.begin + j]];
        const auto begin = p.alternatives.size();
        bool supported = false;
        if (part.leaves.count == 1) {
          if (!p.alternatives.push({n + part.minimum}, err)) return false;
          supported = true;
        } else {
          for (auto k = part.first; k != none; k = rules[k].next) {
            if (!work.take()) return false;
            const auto mark = seen[k] == i ? none : marks++;
            supported |= mark == none;
            if (!p.alternatives.push({rules[k].rank, mark}, err)) return false;
          }
        }
        if (!supported) return p.invalid("root grammar slot without historical choice");
        if (!p.slots.push({begin, p.alternatives.size() - begin}, err)) return false;
      }
    }
    if (!work.take(20 * total)) return false;
    ogi::sort(p.order.begin(), p.order.end(), [&](auto a, auto b) {
      return sizes[a] != sizes[b] ? sizes[a] < sizes[b] : a < b;
    });
    p.stats.partitions = n;
    p.stats.roots = p.roots.size();
    p.stats.marks = marks;
    return work.take(0);
  }
};
} // namespace

bool grammar(problem& p, const graph* const* graphs, const buffer<uint64_t>* const* leaves,
             size_t count) noexcept {
  if (!graphs || !leaves || !count || p.leaves.size() < 2) return p.invalid("missing root grammar inputs");
  builder b{p};
  if (!p.work.take(0) || !b.pool.initialize(p.memory, storage_backend::chain, p.err) ||
      !b.names.initialize(p.memory, b.pool, p.err)) return false;
  for (size_t i = 0; i < count; ++i) {
    if (!graphs[i] || !leaves[i]) return p.invalid("null root grammar input");
    if (!b.add(*graphs[i], *leaves[i])) return false;
  }
  return b.finish();
}

} // namespace matsen::larch3::root_detail
