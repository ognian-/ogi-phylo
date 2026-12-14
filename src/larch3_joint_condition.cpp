#include "larch3_joint_condition.hpp"

namespace matsen::larch3 {
namespace {
constexpr uint32_t infinity = UINT32_MAX;

uint32_t reference_code(uint8_t letter) noexcept {
  switch (letter) {
    case 'A': case 'a': return 0;
    case 'C': case 'c': return 1;
    case 'G': case 'g': return 2;
    case 'T': case 't': return 3;
    default: return infinity;
  }
}

struct vertex {
  uint64_t reach{}, first{}, absence{UINT64_MAX};
  uint32_t trace_word{infinity};
  bool viable{true}, visible{};
};

struct calculation {
  const graph& g;
  const joint_condition_query& q;
  memory_budget& memory;
  topology_bound_meter& work;
  joint_condition_result& result;
  error& err;
  buffer<vertex> nodes{memory,true};
  buffer<uint8_t> blocked{memory,true};
  buffer<uint64_t> parents{memory,true};
  buffer<uint32_t> inside{memory,true}, outside{memory,true};
  buffer<uint32_t> slot{memory,true}, raw{memory,true}, other{memory,true};
  uint32_t states{}, reference{};
  size_t cells{};

  bool invalid(uint64_t id, const char* message) noexcept {
    return fail(err, errc::invalid_graph, id, message);
  }
  uint64_t edge_id(uint64_t p) const noexcept { return g.outgoing[p]; }
  const edge& arc(uint64_t p) const noexcept { return g.edges[edge_id(p)]; }
  bool allowed(uint64_t p) const noexcept {
    return !blocked[edge_id(p)] && nodes[arc(p).child].viable;
  }
  uint32_t* row(buffer<uint32_t>& table, uint64_t id) const noexcept {
    return table.data() + size_t(id) * states;
  }

  // Sorted outgoing ranges belong to the immutable, validated graph.
  template<class Visit>
  bool slots(uint64_t v, Visit visit) noexcept {
    const auto& n = g.nodes[v];
    const uint64_t last = n.outgoing_begin + n.outgoing_count;
    for (uint64_t p = n.outgoing_begin; p < last;) {
      const auto begin = p;
      do {
        if (!work.take()) return false;
        ++p;
      } while (p < last && arc(p).clade == arc(begin).clade);
      if (!visit(begin, p)) return false;
    }
    return true;
  }

  // A nonempty target cover is below at most one sibling slot. Every
  // path to its parent must keep that slot capable of reaching it. Apply
  // each such restriction to the ORIGINAL language, then intersect them.
  bool force(uint64_t id) noexcept {
    if (id >= g.edges.size()) return invalid(id, "invalid required edge");
    const auto& target = g.edges[id];
    for (uint64_t i = g.topological.size(); i; --i) {
      if (!work.take()) return false;
      const auto v = g.topological[i-1];
      nodes[v].reach = v == target.parent;
      if (!slots(v, [&](uint64_t first, uint64_t end) {
        const bool pin = v == target.parent && arc(first).clade == target.clade;
        bool ancestor{};
        for (auto p = first; p < end; ++p) ancestor |= bool(nodes[arc(p).child].reach);
        nodes[v].reach |= ancestor;
        if (pin || ancestor) {
          if (!work.take(end-first)) return false;
          for (auto p = first; p < end; ++p)
            if (pin ? edge_id(p) != id : !nodes[arc(p).child].reach) blocked[edge_id(p)] = 1;
        }
        return true;
      })) return false;
    }
    return nodes[g.root].reach || invalid(id, "unreachable required edge in Source");
  }

  bool prepare() noexcept {
    if (!g.finalized || g.topological.size() != g.nodes.size() || g.root >= g.nodes.size() ||
        g.nodes[g.root].kind != node_kind::ua || g.nodes[g.root].genome.count)
      return invalid(0, "conditional query requires a validated reference-UA Source");
    const auto& ua = g.nodes[g.root];
    if (!ua.outgoing_count || arc(ua.outgoing_begin+ua.outgoing_count-1).clade)
      return invalid(g.root, "conditional UA must have a single child slot");
    if (!q.sites || !q.count || q.count > 6 || (q.required_count && !q.required) ||
        (q.forbidden_count && !q.forbidden) || (q.bypass_count && !q.bypass))
      return invalid(q.count, "expected one to six condition sites and valid action lists");
    states = uint32_t{1} << (2*q.count);
    // All finite entries sum costs on disjoint portions of ONE legal
    // derivation. At most count changes can be paid per physical edge.
    if (g.edges.size() > (infinity-1)/q.count || g.nodes.size() > SIZE_MAX/states)
      return fail(err, errc::overflow, q.count, "conditional table or cost too large");
    cells = size_t(g.nodes.size()) * states;
    for (size_t s = 0; s < q.count; ++s) {
      const auto site = q.sites[s];
      if (!site || site > g.reference_sequence.size || site > INT32_MAX)
        return invalid(site, "invalid original site");
      for (size_t k = 0; k < s; ++k)
        if (q.sites[k] == site) return invalid(site, "repeated original site");
      const auto code = reference_code(g.strings[g.reference_sequence.offset + site - 1]);
      if (code == infinity) return invalid(site, "expected a concrete reference base");
      reference |= code << (2*s);
    }
    // The concrete genome projection alone cannot distinguish a
    // multi-allelic record from a singleton with the same first base.
    for (uint64_t j = 0; j < g.mutations.size(); ++j) {
      if (!work.take()) return false;
      const auto& mutation = g.mutations[j];
      if (mutation.allele_count == 1) continue;
      for (size_t s = 0; s < q.count; ++s)
        if (mutation.position == int32_t(q.sites[s]))
          return fail(err, errc::unsupported, j, "conditional query needs concrete alleles");
    }
    if (!work.take(g.nodes.size()) || !work.take(g.edges.size()) ||
        !nodes.resize(g.nodes.size(), err) || !blocked.resize(g.edges.size(), err)) return false;
    for (size_t j = 0; j < q.bypass_count; ++j) {
      if (!work.take()) return false;
      const auto v = q.bypass[j];
      if (v >= g.nodes.size()) return invalid(v, "invalid bypass node");
      nodes[v].viable = false;
    }
    for (size_t j = 0; j < q.forbidden_count; ++j) {
      if (!work.take()) return false;
      const auto e = q.forbidden[j];
      if (e >= g.edges.size()) return invalid(e, "invalid forbidden edge");
      blocked[e] = 1;
    }
    for (size_t j = 0; j < q.required_count; ++j)
      if (!force(q.required[j])) return false;
    if (q.marginals) for (uint64_t v = 0; v < g.nodes.size(); ++v) {
      if (!work.take()) return false;
      nodes[v].first = result.actions.size();
      if (!slots(v, [&](uint64_t first, uint64_t end) {
        if (first+1 == end) return true;
        const auto group = arc(first).clade;
        if (result.actions.size() == nodes[v].first && !parents.push(v, err)) return false;
        for (auto p = first; p < end; ++p) {
          if (!work.take() || !result.actions.push({v,group,arc(p).child,edge_id(p)}, err)) return false;
        }
        return result.actions.push({v,group}, err);
      })) return false;
    }
    return true;
  }

  // Min-plus convolution with Hamming distance. Cap one coordinate at
  // a time. Every cell still describes one parent word, not independent
  // minima of different coordinates or incompatible child choices.
  bool lift(uint32_t* x) noexcept {
    for (uint32_t step = 1; step < states; step *= 4) {
      if (!work.take(states)) return false;
      for (uint32_t start = 0; start < states; start += step*4) {
        for (uint32_t i = start; i < start+step; ++i) {
          uint32_t low = x[i];
          for (unsigned j = 1; j < 4; ++j)
            if (x[i+j*step] < low) low = x[i+j*step];
          if (low != infinity)
            for (unsigned j = 0; j < 4; ++j)
              if (x[i+j*step] > low+1) x[i+j*step] = low+1;
        }
      }
    }
    return true;
  }

  bool slot_cost(uint64_t first, uint64_t end) noexcept {
    if (!work.take(states)) return false;
    for (auto& x : slot) x = infinity;
    for (auto p = first; p < end; ++p) {
      if (!allowed(p)) continue;
      if (!work.take(states)) return false;
      const auto* child = row(inside, arc(p).child);
      for (uint32_t w = 0; w < states; ++w) if (child[w] < slot[w]) slot[w] = child[w];
    }
    return true;
  }

  // Before the incoming edge, conditioned on v's own state word.
  bool local(uint64_t v, uint32_t* cost) noexcept {
    if (!work.take(states)) return false;
    const auto& n = g.nodes[v];
    if (n.kind == node_kind::leaf) {
      uint32_t word = reference;
      for (size_t s = 0; s < q.count; ++s) {
        genome_work seen{};
        bool present{};
        int32_t code{};
        if (!g.genome_storage.lookup(n.genome, int32_t(q.sites[s]), present, code, err, &seen) ||
            !work.take(1+seen.branch_visits+seen.leaf_visits)) return false;
        if (present) {
          if (code < 0 || code > 3) return invalid(v, "expected concrete observed base");
          word = (word & ~(3u << (2*s))) | (uint32_t(code) << (2*s));
        }
      }
      for (uint32_t w = 0; w < states; ++w) cost[w] = w == word ? 0 : infinity;
      return true;
    }
    for (uint32_t w = 0; w < states; ++w) cost[w] = 0;
    return slots(v, [&](uint64_t first, uint64_t end) {
      if (!nodes[v].viable) return true;
      if (!slot_cost(first,end)) return false;
      if (slot[0] == infinity) {
        nodes[v].viable = false;
        return true;
      }
      if (!work.take(states)) return false;
      for (uint32_t w = 0; w < states; ++w) cost[w] += slot[w];
      return true;
    });
  }

  bool table(buffer<uint32_t>& x) noexcept {
    // Limit cancellation latency when initializing a wide panel.
    if (!work.take(cells) || !x.reserve(cells,err)) return false;
    while (x.size() < cells) {
      const auto add = cells-x.size() > 16384 ? 16384 : cells-x.size();
      if (!work.take(0) || !x.resize(x.size()+add,err)) return false;
    }
    return true;
  }

  bool upward() noexcept {
    if (!table(inside) || !slot.resize(states,err) || !raw.resize(states,err)) return false;
    for (uint64_t i = g.topological.size(); i; --i) {
      const auto v = g.topological[i-1];
      if (!work.take()) return false;
      if (!nodes[v].viable) continue;
      auto* cost = row(inside,v);
      if (!local(v,cost)) return false;
      if (nodes[v].viable && v != g.root && !lift(cost)) return false;
    }
    result.feasible = nodes[g.root].viable;
    if (result.feasible) result.minimum = row(inside,g.root)[reference];
    return true;
  }

  bool downward() noexcept {
    if (!table(outside) || !other.resize(states,err)) return false;
    auto* root = row(outside,g.root);
    for (uint32_t w = 0; w < states; ++w) root[w] = w == reference ? 0 : infinity;
    nodes[g.root].visible = true;
    for (uint64_t i = 0; i < g.topological.size(); ++i) {
      if (!work.take()) return false;
      const auto v = g.topological[i];
      if (!nodes[v].visible || !g.nodes[v].outgoing_count) continue;
      if (!local(v,raw.data())) return false;
      const auto* exterior = row(outside,v);
      size_t action = nodes[v].first;
      if (!slots(v, [&](uint64_t first, uint64_t end) {
        if (!slot_cost(first,end) || !work.take(states)) return false;
        // The parent and all siblings share the very same state word.
        for (uint32_t w = 0; w < states; ++w)
          other[w] = exterior[w] == infinity ? infinity : exterior[w] + (raw[w]-slot[w]);
        if (first+1 != end) {
          for (auto p = first; p < end; ++p) {
            auto& out = result.actions[action++];
            if (!allowed(p)) continue;
            const auto* child = row(inside,arc(p).child);
            if (!work.take(states)) return false;
            for (uint32_t w = 0; w < states; ++w) {
              if (other[w] == infinity) continue;
              const auto cost = other[w] + child[w];
              if (cost < out.minimum) {
                out.minimum = cost;
                out.parent_words = 0;
              }
              if (states <= 64 && cost == out.minimum) out.parent_words |= uint64_t{1} << w;
            }
          }
          ++action; // Bypass is the union of first-loss events upstream.
        }
        if (!lift(other.data())) return false;
        for (auto p = first; p < end; ++p) if (allowed(p)) {
          const auto c = arc(p).child;
          if (!g.nodes[c].outgoing_count) continue;
          if (!work.take(states)) return false;
          auto* target = row(outside,c);
          for (uint32_t w = 0; w < states; ++w)
            if (!nodes[c].visible || other[w] < target[w]) target[w] = other[w];
          nodes[c].visible = true;
        }
        return true;
      })) return false;
    }
    return true;
  }

  // For every bypassed target there is a first chosen edge that loses
  // access to it in its unique covering slot. Original reachability is
  // intentional: constraints have already been applied to through-costs.
  // Process 64 targets per pass instead of allocating nodes x targets.
  bool absence() noexcept {
    for (size_t first = 0; first < parents.size(); first += 64) {
      const size_t count = parents.size()-first < 64 ? parents.size()-first : 64;
      if (!work.take(nodes.size())) return false;
      for (auto& v : nodes) v.reach = 0;
      for (size_t j = 0; j < count; ++j) nodes[parents[first+j]].reach = uint64_t{1} << j;
      for (uint64_t i = g.topological.size(); i; --i) {
        const auto v = g.topological[i-1];
        const auto& n = g.nodes[v];
        if (!work.take(1+n.outgoing_count)) return false;
        for (uint64_t j = 0; j < n.outgoing_count; ++j)
          nodes[v].reach |= nodes[arc(n.outgoing_begin+j).child].reach;
      }
      for (size_t begin = 0; begin < result.actions.size();) {
        auto end = begin;
        uint64_t possible{};
        while (result.actions[end].edge != UINT64_MAX) {
          if (!work.take()) return false;
          possible |= nodes[result.actions[end++].child].reach;
        }
        for (auto j = begin; j < end; ++j) {
          const auto& a = result.actions[j];
          if (a.minimum == UINT64_MAX) continue;
          for (auto lost = possible & ~nodes[a.child].reach; lost; lost &= lost-1) {
            if (!work.take()) return false;
            auto& cost = nodes[parents[first+__builtin_ctzll(lost)]].absence;
            if (a.minimum < cost) cost = a.minimum;
          }
        }
        begin = end+1;
      }
    }
    uint64_t best = UINT64_MAX;
    for (auto& a : result.actions) {
      if (!work.take()) return false;
      if (a.edge == UINT64_MAX) a.minimum = nodes[a.parent].absence;
      if (a.minimum < best) best = a.minimum;
      if (a.edge == UINT64_MAX) {
        if (best != result.minimum) return invalid(a.parent, "conditional slot fails to cover Source");
        best = UINT64_MAX;
      }
    }
    return true;
  }

  uint32_t distance(uint32_t x, uint32_t y) const noexcept {
    uint32_t total{};
    for (auto bits = x^y; bits; bits >>= 2) total += (bits&3u) != 0;
    return total;
  }

  bool traceback() noexcept {
    nodes[g.root].trace_word = reference;
    uint64_t score{};
    for (uint64_t i = 0; i < g.topological.size(); ++i) {
      if (!work.take()) return false;
      const auto v = g.topological[i];
      const auto parent = nodes[v].trace_word;
      if (parent == infinity) continue;
      if (!slots(v, [&](uint64_t first, uint64_t end) {
        auto winner = end;
        uint32_t best = infinity;
        for (auto p = first; p < end; ++p) if (allowed(p)) {
          const auto cost = row(inside,arc(p).child)[parent];
          if (cost < best) { best = cost; winner = p; }
        }
        if (winner == end) return invalid(v, "conditional traceback lost a slot");
        const auto c = arc(winner).child;
        if (nodes[c].trace_word != infinity) return invalid(c, "conditional traceback repeats a child");
        if (!local(c,raw.data()) || !work.take(states*q.count)) return false;
        uint32_t child = infinity;
        for (uint32_t w = 0; w < states; ++w)
          if (raw[w] <= best && distance(parent,w) == best-raw[w]) { child = w; break; }
        if (child == infinity) return invalid(c, "conditional traceback lost its state word");
        nodes[c].trace_word = child;
        score += distance(parent,child);
        return result.trace.push({edge_id(winner),parent,child},err);
      })) return false;
    }
    return score == result.minimum || invalid(score, "conditional traceback score mismatch");
  }

  bool run() noexcept {
    if (!work.take(0) || !prepare() || !upward()) return false;
    if (result.feasible) {
      if (!parents.empty() && (!downward() || !absence())) return false;
      if (q.trace && !traceback()) return false;
    }
    return work.take(0);
  }
};
} // namespace

bool joint_condition(const graph& g, const joint_condition_query& q, memory_budget& scratch,
                     topology_bound_meter& work, joint_condition_result& result, error& err) noexcept {
  result.clear();
  err = {};
  calculation run{g,q,scratch,work,result,err};
  if (run.run()) return true;
  result.clear();
  if (work.stop == topology_bound_stop::none && err.code == errc::resource_limit)
    work.stop = topology_bound_stop::memory_limit;
  if (err.code == errc::none)
    return fail(err, errc::resource_limit, work.used, "conditional query meter stopped");
  return false;
}

} // namespace matsen::larch3
