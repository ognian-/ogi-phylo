#include "topology_certify_dicut_graph.hpp"
#include "topology_certify_connector.hpp"

namespace matsen::dicut_detail {
namespace {

struct link { unsigned to{}, next{}, weight{}; };
struct node {
  unsigned head{none}, degree{};
  unsigned index{}, low{}, parent{none}, cursor{none};
  unsigned copies{}, local{none};
  bool removed{}, pending{};
};
struct part { size_t first{}, size{}; };
struct entry { unsigned v{}, next{}; };

// Reductions are used for attainable costs only. Every path can be
// expanded, including a degree-two shortcut and any contracted terminal
// component. The receipt never relies on the reduced graph's optimality.
struct reduction {
  unsigned terminals;
  memory_budget& memory;
  topology_bound_meter& work;
  dicut_search_report& stats;
  error& err;
  buffer<node> nodes{memory,true};
  buffer<link> edges{memory,true};
  buffer<unsigned> stack{memory,true}, members{memory,true};
  buffer<part> parts{memory,true};

  bool join(unsigned u, unsigned v, unsigned weight, bool unique) noexcept {
    if (u == v) return true;
    if (!unique) {
      // Retain the cheaper of two parallel paths. Scan the endpoint
      // with fewer incident edges first, especially after contraction.
      const auto x = nodes[u].degree < nodes[v].degree ? u : v;
      const auto y = x == u ? v : u;
      for (auto k = nodes[x].head; k != none; k = edges[k].next) {
        if (!work.take()) return false;
        if (edges[k].to != y) continue;
        if (edges[k].weight > weight) edges[k].weight = edges[k ^ 1].weight = weight;
        return true;
      }
    }
    const auto at = unsigned(edges.size());
    if (!work.take(2) || !edges.push({v,nodes[u].head,weight}, err) ||
        !edges.push({u,nodes[v].head,weight}, err)) return false;
    nodes[u].head = at;
    nodes[v].head = at + 1;
    ++nodes[u].degree;
    ++nodes[v].degree;
    return true;
  }

  bool schedule(unsigned i) noexcept {
    auto& p = nodes[i];
    if (i < terminals || p.removed || p.pending || p.degree > 2) return true;
    p.pending = true;
    return stack.push(i, err);
  }

  bool contract(const topology_counted_block& projection, const buffer<vertex>& words,
                const buffer<arc>& arcs) noexcept {
    // All Hamming edges have cost one. A spanning tree of the observed
    // unit edges inside a component can replace the corresponding edges
    // on cycles without increasing cost. Pay the component trees once.
    const auto observed = unsigned(projection.rows.size());
    stats.contracted = observed - terminals;
    const auto n = words.size() - stats.contracted;
    if (!work.take(2*n) || !nodes.resize(n, err) || !stack.reserve(n, err) ||
        !work.take(arcs.size()) || !edges.reserve(arcs.size() + 2*n, err)) return false;
    const auto map = [&](unsigned i) noexcept {
      return i < observed ? unsigned(projection.row_components[i]) : i - unsigned(stats.contracted);
    };
    for (unsigned i = 0; i < words.size(); ++i)
      for (auto a = words[i].head; a != none; a = arcs[a].next) {
        const auto j = arcs[a].to;
        if (i < j && !join(map(i), map(j), 1, i >= observed)) return false;
      }
    for (unsigned i = terminals; i < n; ++i) if (!schedule(i)) return false;
    while (!stack.empty()) {
      if (!work.take()) return false;
      const auto v = stack[stack.size()-1];
      stack.pop();
      auto& p = nodes[v];
      unsigned ends[2]{}, degree{}, cost{};
      for (auto k = p.head; k != none; k = edges[k].next) {
        if (!work.take()) return false;
        const auto e = edges[k];
        if (nodes[e.to].removed) continue;
        if (degree >= 2) return fail(err, errc::invalid_graph, v, "invalid reduced Steiner degree");
        ends[degree++] = e.to;
        cost += e.weight;
        --nodes[e.to].degree;
      }
      p.removed = true;
      if (degree == 2) {
        ++stats.shortcuts;
        if (!join(ends[0], ends[1], cost, false)) return false;
      } else ++stats.leaves;
      for (unsigned j = 0; j < degree; ++j) if (!schedule(ends[j])) return false;
    }
    return true;
  }

  // Iterative low-link traversal. Pop a biconnected block at each
  // articulation or bridge. A shared vertex must be connected by
  // every adjoining block retained for this upper tree.
  bool split() noexcept {
    const auto n = nodes.size();
    if (!work.take(3*n) || !members.reserve(2*n, err) || !parts.reserve(n, err)) return false;
    unsigned stamp{};
    const auto enter = [&](unsigned u, unsigned parent) noexcept {
      auto& v = nodes[u];
      v.parent = parent;
      v.index = v.low = ++stamp;
      v.cursor = v.head;
      return stack.push(u, err);
    };
    if (!enter(0, none)) return false;
    unsigned u = 0;
    for (;;) {
      if (!work.take()) return false;
      auto& x = nodes[u];
      if (x.cursor != none) {
        const auto edge = edges[x.cursor];
        x.cursor = edge.next;
        const auto v = edge.to;
        if (nodes[v].removed || v == x.parent) continue;
        if (!nodes[v].index) {
          if (!enter(v, u)) return false;
          u = v;
        } else if (nodes[v].index < x.low) x.low = nodes[v].index;
        continue;
      }
      if (!u) break;
      const auto child = u;
      u = x.parent;
      auto& p = nodes[u];
      if (x.low < p.low) p.low = x.low;
      if (x.low < p.index) continue;
      const auto begin = members.size();
      if (!members.push(u, err)) return false;
      ++p.copies;
      for (;;) {
        if (stack.empty()) return fail(err, errc::invalid_graph, child, "invalid directed cut block stack");
        const auto v = stack[stack.size()-1];
        stack.pop();
        if (!members.push(v, err)) return false;
        ++nodes[v].copies;
        if (v == child) break;
      }
      if (!parts.push({begin,members.size()-begin}, err)) return false;
    }
    stats.parts = parts.size();
    if (!work.take(terminals)) return false;
    for (unsigned i = 0; i < terminals; ++i)
      if (!nodes[i].index) return fail(err, errc::invalid_graph, i, "disconnected directed cut chart");
    return true;
  }

  // Dreyfus-Wagner on a weighted block. Reserve one terminal for
  // extraction and run multi-source shortest paths after every merge.
  // Distances above the available upper tree cannot improve it.
  bool cost(part p, uint64_t& total, bool& possible) noexcept {
    using namespace topology_certify_detail;
    const auto n = unsigned(p.size);
    unsigned required[steiner_terminal_limit]{}, count{};
    if (!work.take(n)) return false;
    for (unsigned j = 0; j < n; ++j) {
      const auto i = members[p.first+j];
      if (i < terminals || nodes[i].copies > 1) {
        if (count < steiner_terminal_limit) required[count] = j;
        ++count;
      }
    }
    if (count <= 1) return true;
    if (n > steiner_vertex_limit || count > steiner_terminal_limit ||
        (size_t(n) << (count-1)) > steiner_cell_limit) {
      possible = false;
      return true;
    }
    ++stats.small_parts;
    const auto masks = 1u << (count-1), inf = unsigned(stats.upper + 1);
    buffer<unsigned> dp{memory,true}, heads{memory,true};
    buffer<entry> pending{memory,true};
    if (!work.take(n*masks + inf + 2*n) || !dp.resize(n*masks, err) ||
        !heads.resize(inf, err) || !pending.reserve(n, err)) return false;
    for (unsigned j = 0; j < n; ++j) nodes[members[p.first+j]].local = j;
    for (unsigned mask = 1; mask < masks; ++mask) {
      if (!work.take(2*n + 2*inf)) return false;
      auto* best = dp.data() + mask*n;
      for (unsigned i = 0; i < n; ++i) best[i] = inf;
      if (!(mask & (mask-1))) {
        best[required[1 + __builtin_ctz(mask)]] = 0;
      } else {
        for (auto a = (mask-1) & mask; a; a = (a-1) & mask) {
          const auto b = mask ^ a;
          if (a > b) continue;
          if (!work.take(n)) return false;
          for (unsigned i = 0; i < n; ++i) {
            const auto joined = dp[a*n+i] + dp[b*n+i];
            if (joined < best[i]) best[i] = joined;
          }
        }
      }
      pending.clear();
      for (auto& h : heads) h = none;
      const auto enqueue = [&](unsigned v, unsigned d) noexcept {
        if (!work.take() || (pending.size() == pending.capacity() && !work.take(pending.size())) ||
            !pending.push({v,heads[d]}, err)) return false;
        heads[d] = unsigned(pending.size()-1);
        return true;
      };
      for (unsigned i = 0; i < n; ++i)
        if (best[i] < inf && !enqueue(i, best[i])) return false;
      for (unsigned d = 0; d < inf; ++d)
        for (auto at = heads[d]; at != none; at = pending[at].next) {
          if (!work.take()) return false;
          const auto i = pending[at].v;
          if (best[i] != d) continue;
          for (auto k = nodes[members[p.first+i]].head; k != none; k = edges[k].next) {
            if (!work.take()) return false;
            const auto e = edges[k];
            const auto j = nodes[e.to].local;
            if (j == none || best[j] <= d + e.weight) continue;
            best[j] = d + e.weight;
            if (!enqueue(j, best[j])) return false;
          }
        }
    }
    total += dp[(masks-1)*n + required[0]];
    for (unsigned j = 0; j < n; ++j) nodes[members[p.first+j]].local = none;
    return true;
  }
};

} // namespace

bool reduce_graph(const topology_counted_block& projection, const buffer<vertex>& words,
                  const buffer<arc>& arcs, memory_budget& memory, topology_bound_meter& work,
                  dicut_search_report& stats, error& err) noexcept {
  reduction r{unsigned(projection.components), memory, work, stats, err};
  if (!r.contract(projection, words, arcs) || !r.split()) return false;
  auto total = stats.contracted;
  bool possible = true;
  for (auto p : r.parts) {
    if (!r.cost(p, total, possible)) return false;
    if (!possible || total >= stats.upper) return true;
  }
  stats.upper = total;
  return true;
}

} // namespace matsen::dicut_detail
