#include "topology_certify_dicut_graph.hpp"
#include "topology_certify_repack.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen {
namespace {

// Discovery only. A missing word is identified with the UA, never
// deleted. In particular every arc crossing the boundary still constrains
// the dual. The independent sparse check does not use this graph.
using dicut_detail::none;
using dicut_detail::vertex;
using dicut_detail::arc;
constexpr unsigned vertex_limit = 5000, lp_limit = 256, arc_limit = 2400;
constexpr size_t cut_limit = 1024;
using subset = dicut_mask;
static_assert(lp_limit <= dicut_block::capacity);

unsigned distance(uint64_t a, uint64_t b) noexcept {
  const auto x = a ^ b;
  return __builtin_popcountll((x | (x >> 1)) & 0x5555555555555555ULL);
}

struct chart {
  const topology_counted_block& projection;
  const topology_projected_block& block;
  unsigned root;
  memory_budget& memory;
  topology_bound_meter& work;
  dicut_search_report& stats;
  error& err;
  unsigned terminals{unsigned(projection.rows.size())};
  unsigned alphabet[topology_block_sites_max]{};
  buffer<vertex> nodes{memory, true};
  buffer<unsigned> slots{memory, true};
  buffer<arc> arcs{memory, true};
  buffer<uint64_t> order{memory, true};
  buffer<dicut_mask> membership{memory, true};
  buffer<uint64_t> potential{memory, true};
  buffer<unsigned> queue{memory, true}, parent{memory, true};
  buffer<uint8_t> seen{memory, true};
  hybrid_bank bank{memory};
  buffer<subset> cuts{memory, true};
  size_t first_cut{};
  bool use_lp{}, complete_product{true};
  unsigned guide[dicut_block::capacity + 1]{};
  uint64_t guide_cost{UINT64_MAX};
  dicut_block best{};
  buffer<dicut_vertex> support{memory, true};

  bool locate(uint64_t word, bool append, unsigned& id) noexcept {
    auto h = word;
    h = (h ^ (h >> 30)) * 0xbf58476d1ce4e5b9ULL;
    h = (h ^ (h >> 27)) * 0x94d049bb133111ebULL;
    auto i = size_t(h ^ (h >> 31)) & (slots.size() - 1);
    for (;; i = (i + 1) & (slots.size() - 1)) {
      if (!work.take()) return false;
      if (!slots[i]) break;
      id = slots[i] - 1;
      if (nodes[id].word == word) return true;
    }
    id = none;
    if (append && nodes.size() < vertex_limit) {
      id = unsigned(nodes.size());
      if (!nodes.push({word}, err)) return false;
      slots[i] = id + 1;
    }
    return true;
  }

  bool edge(unsigned i, unsigned j) noexcept {
    const auto at = unsigned(arcs.size());
    if (!work.take(2) || (at == arcs.capacity() && !work.take(at)) ||
        !arcs.push({j, nodes[i].head}, err) || !arcs.push({i, nodes[j].head}, err)) return false;
    nodes[i].head = at;
    nodes[j].head = at + 1;
    return true;
  }

  bool build() noexcept {
    size_t bound = 1;
    for (auto x : projection.rows) {
      if (!work.take(block.count)) return false;
      for (unsigned j = 0; j < block.count; ++j) alphabet[j] |= 1u << ((x >> (2*j)) & 3);
    }
    for (unsigned j = 0; j < block.count && bound < vertex_limit; ++j)
      bound *= __builtin_popcount(alphabet[j]);
    if (bound > vertex_limit) bound = vertex_limit;
    size_t table = 4;
    while (table < 2 * bound) table *= 2;
    if (!work.take(bound + table) || !slots.resize(table, err) || !nodes.reserve(bound, err)) return false;
    unsigned id{};
    for (auto x : projection.rows) if (!locate(x, true, id)) return false;
    // Multi-source unit balls. Always include all terminals before
    // admitting an unseen word, even if the last shell is incomplete.
    for (unsigned i = 0; i < nodes.size(); ++i) {
      const auto x = nodes[i].word;
      bool outside{};
      if (!work.take(block.count)) return false;
      for (unsigned j = 0; j < block.count; ++j) {
        const auto shift = 2*j;
        const auto a = unsigned((x >> shift) & 3);
        for (auto rest = alphabet[j] & ~(1u << a); rest; rest &= rest - 1) {
          const auto y = x ^ (uint64_t(a ^ unsigned(__builtin_ctz(rest))) << shift);
          if (!locate(y, true, id)) return false;
          if (id == none) {
            outside = true;
            complete_product = false;
          }
          else if (id < i && !edge(i, id)) return false;
        }
      }
      if (outside && i != root && distance(x, nodes[root].word) != 1 && !edge(i, root)) return false;
    }
    const auto n = nodes.size();
    if (!work.take(6*n) || !order.resize(n, err) || !queue.resize(n, err) || !parent.resize(n, err) ||
        !seen.resize(n, err) || !membership.resize(n, err) || !potential.resize(n, err)) return false;
    for (size_t i = 0; i < n; ++i) order[i] = i;
    const auto compare = [](void* ctx, uint64_t i, uint64_t j, int& cmp) noexcept {
      auto& c = *static_cast<chart*>(ctx);
      if (!c.work.take()) return false;
      const auto a = c.nodes[i].word, b = c.nodes[j].word;
      cmp = a < b ? -1 : a > b ? 1 : 0;
      return true;
    };
    const auto swap = [](void* ctx, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<chart*>(ctx)->work.take();
    };
    if (!ogi::controlled_fallible_sort_u64(order.data(), n, compare, this, {this, swap})) return false;
    ++stats.charts;
    stats.vertices += n;
    stats.arcs += arcs.size();
    use_lp = n <= lp_limit && arcs.size() <= arc_limit;
    bank.sites = bank.columns = arcs.size();
    return true;
  }

  // First join each unit-connected terminal component with a spanning
  // tree. Prim on those components gives a realizable Hamming upper bound.
  // This contraction is used for discovery only.
  bool connect() noexcept {
    unsigned best_edge[dicut_block::capacity + 1]{};
    for (unsigned i = 0; i < terminals; ++i) best_edge[i] = none;
    const auto& group = projection.row_components;
    unsigned chosen = root;
    stats.upper = terminals - projection.components;
    for (size_t i = 0; i < projection.components; ++i) {
      if (!work.take(terminals)) return false;
      if (i) stats.upper += best_edge[chosen];
      for (unsigned a = 0; a < terminals; ++a) {
        if (group[a] != group[chosen]) continue;
        best_edge[a] = 0;
        if (!work.take(terminals)) return false;
        for (unsigned b = 0; b < terminals; ++b) {
          const auto d = distance(nodes[a].word, nodes[b].word);
          if (d < best_edge[b]) best_edge[b] = d;
        }
      }
      unsigned next = none;
      for (unsigned a = 0; a < terminals; ++a)
        if (best_edge[a] && (next == none || best_edge[a] < best_edge[next])) next = a;
      chosen = next;
    }
    return true;
  }

  // LP columns are directed arcs, all of unit capacity. The packing
  // variables are nonnegative potential rows (out - in) with zero
  // objective and directed cut rows (arcs entering U) with objective one.
  bool balance() noexcept {
    for (unsigned i = terminals; i < nodes.size(); ++i) {
      const auto start = bank.coefficients.size();
      for (auto a = nodes[i].head; a != none; a = arcs[a].next) {
        if (!work.take(2) || !bank.coefficients.push({a, 1}, err) ||
            !bank.coefficients.push({a ^ 1, -1}, err)) return false;
      }
      if (!bank.rows.push({start, bank.coefficients.size() - start, 0}, err)) return false;
    }
    first_cut = bank.rows.size();
    return true;
  }

  bool offer(const subset& s) noexcept {
    if (cuts.size() >= cut_limit) return true;
    if (!work.take(4*cuts.size())) return false;
    for (const auto& t : cuts)
      if (s.bits[0] == t.bits[0] && s.bits[1] == t.bits[1] &&
          s.bits[2] == t.bits[2] && s.bits[3] == t.bits[3]) return true;
    const auto start = bank.coefficients.size();
    if (!work.take(arcs.size()) || !work.take(nodes.size())) return false;
    for (unsigned v = 0; v < nodes.size(); ++v) {
      if (!s.has(v)) continue;
      for (auto a = nodes[v].head; a != none; a = arcs[a].next) {
        if (s.has(arcs[a].to)) continue;
        const auto n = bank.coefficients.size();
        if ((n == bank.coefficients.capacity() && !work.take(n)) ||
            !bank.coefficients.push({a ^ 1, 1}, err)) return false;
      }
    }
    return cuts.push(s, err) && bank.rows.push({start, bank.coefficients.size() - start, 1}, err);
  }

  bool save(dicut_block candidate) noexcept {
    uint64_t sum{};
    for (size_t i = 0; i < candidate.cuts; ++i)
      if (!checked_add(sum, candidate.mass[i], sum)) return true;
    if (!sum || !candidate.denominator) return true;
    const auto floor = sum / candidate.denominator + (sum % candidate.denominator != 0);
    if (floor <= stats.lower) return true;
    if (!work.take(nodes.size())) return false;
    buffer<dicut_vertex> proposal{memory, true};
    size_t paid{};
    for (auto i : order) {
      if (!membership[i].any() && !potential[i]) continue;
      if (!proposal.push({nodes[i].word, membership[i], potential[i]}, err)) return false;
      paid += potential[i] != 0;
    }
    candidate.observed = true;
    candidate.block = block;
    candidate.vertices = proposal.size();
    dicut_value checked{};
    if (!check_dicut(projection.rows.data(), terminals, nodes[root].word, candidate,
                     proposal.data(), proposal.size(), work, checked, err)) return false;
    if (checked.lower > stats.upper)
      return fail(err, errc::invalid_graph, 0, "directed cut exceeds the constructed spanning tree");
    best = candidate;
    support = static_cast<buffer<dicut_vertex>&&>(proposal);
    stats.lower = checked.lower;
    stats.singleton = checked.singleton;
    stats.potentials = paid;
    return true;
  }

  // Ascend-and-prune. Any boundary shortcut represents a path of its
  // true Hamming length, not an available unit edge in the upper tree.
  bool prune(unsigned source, const buffer<uint8_t>& residual) noexcept {
    if (!work.take(2*nodes.size())) return false;
    for (auto& p : parent) p = none;
    for (auto& flag : seen) flag = 0;
    seen[source] = 1;
    queue[0] = source;
    unsigned tail = 1;
    for (unsigned i = 0; i < tail; ++i) {
      const auto u = queue[i];
      for (auto a = nodes[u].head; a != none; a = arcs[a].next) {
        if (!work.take()) return false;
        const auto v = arcs[a].to;
        if (residual[a] || parent[v] != none || v == source) continue;
        parent[v] = u;
        queue[tail++] = v;
      }
    }
    uint64_t cost{}, kept{1};
    for (unsigned i = 0; i < terminals; ++i) {
      auto v = i;
      while (!seen[v]) {
        if (!work.take()) return false;
        if (parent[v] == none) return true;
        seen[v] = 1;
        ++kept;
        cost += distance(nodes[v].word, nodes[parent[v]].word);
        v = parent[v];
      }
    }
    stats.pruned += nodes.size() - kept;
    if (cost < stats.upper) stats.upper = cost;
    if (cost < guide_cost) {
      // Prioritize long pendant paths on the best pruned tree in later
      // ascents. In BFS order every parent already has a distance from
      // its nearest terminal ancestor. Discard these distances on exit.
      if (!work.take(tail + terminals * terminals)) return false;
      parent[source] = 0;
      for (unsigned i = 1; i < tail; ++i) {
        const auto v = queue[i], u = parent[v];
        parent[v] = (u < terminals ? 0 : parent[u]) + distance(nodes[u].word, nodes[v].word);
      }
      for (unsigned i = 0; i < terminals; ++i) {
        unsigned j = i;
        while (j && parent[guide[j-1]] < parent[i]) { guide[j] = guide[j-1]; --j; }
        guide[j] = i;
      }
      guide_cost = cost;
    }
    return true;
  }

  bool ascend(unsigned source, unsigned grid, unsigned rotation, bool guided = false) noexcept {
    buffer<uint8_t> residual{memory, true};
    if (!work.take(arcs.size()) || !residual.resize(arcs.size(), err) ||
        !work.take(nodes.size())) return false;
    for (auto& r : residual) r = uint8_t(grid);
    for (auto& m : membership) m = {};
    ++stats.ascents;
    dicut_block candidate{};
    candidate.denominator = grid;
    for (unsigned round = 0; candidate.cuts < dicut_block::capacity; ++round) {
      bool changed{};
      for (unsigned t = 0; t < terminals && candidate.cuts < dicut_block::capacity; ++t) {
        const auto position = (t + rotation) % terminals;
        const auto sink = guided && guide_cost != UINT64_MAX ? guide[position] : position;
        if (sink == source) continue;
        if (!work.take(nodes.size())) return false;
        for (auto& x : seen) x = 0;
        seen[sink] = 1;
        queue[0] = sink;
        unsigned tail = 1;
        // The entire set of zero-cost predecessors of the terminal.
        for (unsigned i = 0; i < tail && !seen[source]; ++i) {
          for (auto a = nodes[queue[i]].head; a != none; a = arcs[a].next) {
            if (!work.take()) return false;
            const auto v = arcs[a].to;
            if (seen[v] || residual[a ^ 1]) continue;
            seen[v] = 1;
            queue[tail++] = v;
          }
        }
        if (seen[source]) continue;
        if (use_lp) {
          // A cut generated from another root can suggest a set for
          // the UA LP. Its old price is never transferred to the proof.
          subset s{};
          if (!work.take(nodes.size())) return false;
          for (unsigned i = 0; i < nodes.size(); ++i)
            if (seen[i] != seen[root]) s.add(i);
          if (!offer(s)) return false;
        }
        // An intentional partial first increment breaks the purely
        // integral trajectory even with identical unit arc costs.
        unsigned amount = round ? grid : 1;
        if (!work.take(nodes.size() * candidate.chunks())) return false;
        size_t k = candidate.cuts;
        for (size_t j = 0; j < candidate.chunks(); ++j) {
          auto same = UINT64_MAX;
          for (unsigned i = 0; i < nodes.size() && same; ++i)
            same &= seen[i] ? membership[i].bits[j] : ~membership[i].bits[j];
          if (same) { k = j * 64 + __builtin_ctzll(same); break; }
        }
        if (k == candidate.cuts) ++candidate.cuts;
        for (unsigned i = 0; i < tail; ++i) {
          for (auto a = nodes[queue[i]].head; a != none; a = arcs[a].next) {
            if (!work.take()) return false;
            if (!seen[arcs[a].to] && residual[a ^ 1] < amount) amount = residual[a ^ 1];
          }
        }
        if (!amount) return fail(err, errc::invalid_graph, t, "zero directed ascent step");
        candidate.mass[k] += amount;
        for (unsigned i = 0; i < tail; ++i) {
          membership[queue[i]].add(k);
          for (auto a = nodes[queue[i]].head; a != none; a = arcs[a].next) {
            if (!work.take()) return false;
            if (!seen[arcs[a].to]) residual[a ^ 1] -= uint8_t(amount);
          }
        }
        changed = true;
      }
      if (!changed) break;
    }
    if (!prune(source, residual)) return false;
    return source != root || save(candidate);
  }

  // At a fitted arc vector, separate the root-to-terminal constraints.
  // Stop a flow at one. Both extremal minimum cuts are useful on a
  // degenerate face. Floating point only nominates sets for exact pricing.
  bool separate(const buffer<double>& prices, unsigned sink) noexcept {
    buffer<double> residual{memory, true};
    if (!work.take(arcs.size()) || !residual.resize(arcs.size(), err)) return false;
    for (size_t i = 0; i < arcs.size(); ++i) {
      const auto x = prices[i];
      residual[i] = x > 0 ? (x < 1 ? x : 1) : 0;
    }
    constexpr double eps = 1e-8;
    double goal = 1;
    while (goal > eps) {
      if (!work.take(nodes.size())) return false;
      for (auto& p : parent) p = none;
      queue[0] = root;
      unsigned tail = 1;
      for (unsigned i = 0; i < tail && parent[sink] == none; ++i) {
        for (auto a = nodes[queue[i]].head; a != none; a = arcs[a].next) {
          if (!work.take()) return false;
          const auto v = arcs[a].to;
          if (v == root || parent[v] != none || residual[a] < eps) continue;
          parent[v] = a;
          queue[tail++] = v;
        }
      }
      if (parent[sink] == none) {
        subset large{}, small{};
        if (!work.take(nodes.size())) return false;
        for (unsigned v = 0; v < nodes.size(); ++v)
          if (parent[v] == none && v != root) large.add(v);
        small.add(sink);
        queue[0] = sink;
        tail = 1;
        for (unsigned i = 0; i < tail; ++i) {
          for (auto a = nodes[queue[i]].head; a != none; a = arcs[a].next) {
            if (!work.take()) return false;
            const auto v = arcs[a].to;
            if (small.has(v) || residual[a ^ 1] < eps) continue;
            small.add(v);
            queue[tail++] = v;
          }
        }
        return offer(small) && offer(large);
      }
      double amount = goal;
      for (auto v = sink; v != root; v = arcs[parent[v] ^ 1].to) {
        if (!work.take(2)) return false;
        if (residual[parent[v]] < amount) amount = residual[parent[v]];
      }
      for (auto v = sink; v != root; v = arcs[parent[v] ^ 1].to) {
        residual[parent[v]] -= amount;
        residual[parent[v] ^ 1] += amount;
      }
      goal -= amount;
    }
    return true;
  }

  bool price(const hybrid_repack& fit) noexcept {
    if (!fit.available || fit.packing.lower <= stats.lower) return true;
    if (!work.take(2*nodes.size()) || !work.take(fit.selected.size())) return false;
    for (auto& m : membership) m = {};
    for (auto& p : potential) p = 0;
    dicut_block candidate{};
    candidate.denominator = fit.packing.denominator;
    size_t chosen[dicut_block::capacity]{};
    for (size_t i = 0; i < fit.selected.size(); ++i) {
      const auto r = fit.selected[i].row;
      const auto q = fit.packing.prices[bank.columns + i];
      if (r < first_cut) { potential[terminals + r] = q; continue; }
      // A subset of paid cuts with the same potentials stays feasible.
      // Keep the largest payments when the numerical support is wider.
      size_t k = candidate.cuts;
      if (k == dicut_block::capacity) {
        if (!work.take(k)) return false;
        k = 0;
        for (size_t j = 1; j < candidate.cuts; ++j)
          if (candidate.mass[j] < candidate.mass[k]) k = j;
        if (candidate.mass[k] >= q) continue;
      } else ++candidate.cuts;
      chosen[k] = r - first_cut;
      candidate.mass[k] = q;
    }
    if (!work.take(candidate.cuts * nodes.size())) return false;
    for (size_t k = 0; k < candidate.cuts; ++k)
      for (unsigned v = 0; v < nodes.size(); ++v)
        if (cuts[chosen[k]].has(v)) membership[v].add(k);
    return save(candidate);
  }

  bool reduce() noexcept {
    // A quotient that identifies uncharted vertices with the root
    // gives valid dual constraints but no realizable upper tree.
    if (!complete_product || projection.components < 2) return true;
    const auto grant = (work.limit - work.used) / 5;
    topology_bound_meter local{grant < 40'000'000 ? grant : 40'000'000};
    local.cancellation = work.cancellation;
    local.deadline_ns = work.deadline_ns;
    const bool ok = dicut_detail::reduce_graph(projection, nodes, arcs, memory, local, stats, err);
    if (!work.take(local.used)) return false;
    if (ok) return true;
    if (local.stop != topology_bound_stop::none && local.stop != topology_bound_stop::work_limit) {
      work.stop = local.stop;
      return false;
    }
    if (err.code != errc::resource_limit &&
        (local.stop != topology_bound_stop::work_limit || err.code != errc::none)) return false;
    err = {};
    return true;
  }

  bool solve() noexcept {
    if (!build() || !connect() || !reduce()) return false;
    if (use_lp) {
      if (!balance()) return false;
      const auto& group = projection.row_components;
      for (unsigned i = 0; i < terminals; ++i) {
        if (i == root) continue;
        subset one{}, connected{};
        one.add(i);
        if (!offer(one)) return false;
        if (group[i] == group[root]) continue;
        if (!work.take(terminals)) return false;
        for (unsigned t = 0; t < terminals; ++t) if (group[t] == group[i]) connected.add(t);
        if (!offer(connected)) return false;
      }
    }
    if (!ascend(root, 1, 0)) return false;
    if (stats.lower == stats.upper) return true;
    // Reserve room to replay the best completed proposal even if a
    // later LP or alternate root exceeds its allowance.
    const auto limit = work.limit;
    work.limit -= (limit - work.used) / 8;
    const bool ok = improve();
    work.limit = limit;
    if (ok || !best.cuts) return ok;
    if (work.stop == topology_bound_stop::work_limit && err.code == errc::none)
      work.stop = topology_bound_stop::none;
    else if (work.stop == topology_bound_stop::none && err.code == errc::resource_limit) err = {};
    else return false;
    return work.take(0);
  }

  bool improve() noexcept {
    for (unsigned k = 1; k < 3 && stats.lower < stats.upper; ++k)
      if (!ascend(root, k + 1, k * terminals / 3)) return false;
    // Alternative roots only guide the cut pool and the upper tree.
    // On larger charts use the new tree to price another UA ascent.
    for (unsigned k = 1; k < terminals && k <= 5 && stats.lower < stats.upper; ++k)
      if (!ascend((root+k) % terminals, 2 + k%2, k, true)) return false;
    if (!use_lp) {
      if (stats.lower == stats.upper || guide_cost == UINT64_MAX) return true;
      return ascend(root, 3, 0, true);
    }
    hybrid_carry carry{memory};
    hybrid_repack fit{memory};
    for (unsigned round = 0; round < 48 && stats.lower < stats.upper; ++round) {
      ++stats.solves;
      const topology_weight_slate_view warm{fit.selected.data(), fit.selected.size()};
      if (!repack_hybrid(bank, memory, work, fit, err, warm, 2048, nullptr, false, nullptr,
                         &carry, bank.rows.size(), true) || !price(fit)) return false;
      stats.pivots += fit.pivots;
      if (stats.lower == stats.upper || fit.dual.size() != arcs.size() || cuts.size() == cut_limit) break;
      const auto before = cuts.size();
      for (unsigned i = 0; i < terminals; ++i)
        if (i != root && !separate(fit.dual, i)) return false;
      stats.separated += cuts.size() - before;
      if (cuts.size() == before) break;
    }
    return true;
  }
};

} // namespace

bool discover_dicut_block(topology_bound_input input, const topology_projected_block& block,
                          memory_budget& memory, topology_bound_meter& work, dicut_block& out,
                          buffer<dicut_vertex>& support, dicut_search_report& stats, error& err) noexcept {
  support.clear();
  out = {};
  stats = {};
  topology_counted_block p{memory};
  const auto start = work.used;
  if (!project_topology_components(input, block.sites, block.count, memory, work, p, err)) return false;
  stats.components = p.components;
  if (p.rows.size() < 2 || p.rows.size() > dicut_block::capacity + 1) return true;
  const auto root = unsigned(p.names_to_row[input.leaves]);
  chart c{p, block, root, memory, work, stats, err};
  const bool ok = c.solve();
  stats.work = work.used - start;
  if (!ok) return false;
  out = c.best;
  support = static_cast<buffer<dicut_vertex>&&>(c.support);
  return true;
}

namespace {

// For binary columns the fixed UA supplies 00. A crossing needs 11
// and a private deviation on each side. The two deviation lists are
// already in named rank order.
bool crosses(const topology_bound_column& a, const topology_bound_column& b,
             topology_bound_meter& work, bool& result) noexcept {
  size_t i{}, j{}, shared{};
  while (i < a.size && j < b.size) {
    if (!work.take()) return false;
    const auto x = a.deviations[i].leaf, y = b.deviations[j].leaf;
    if (x == y) ++shared;
    if (x <= y) ++i;
    if (y <= x) ++j;
  }
  result = shared && shared < a.size && shared < b.size;
  return true;
}

bool propose(topology_bound_input input, topology_bound_meter& work,
             buffer<topology_projected_block>& blocks, dicut_search_report& stats, error& err) noexcept {
  constexpr unsigned limit = 128;
  uint64_t sites[limit]{};
  unsigned group[limit]{}, states[limit]{}, n{};
  bool binary = true;
  if (!input.columns || !input.leaves)
    return fail(err, errc::invalid_graph, 0, "missing directed cut input");
  for (size_t j = 0; j < input.sites; ++j) {
    if (!work.take()) return false;
    const auto& c = input.columns[j];
    if (c.size < 2) continue;
    if (!c.deviations || c.size > input.leaves || !c.reference_mask || c.reference_mask > 8 ||
        (c.reference_mask & (c.reference_mask - 1)))
      return fail(err, errc::invalid_graph, j, "invalid directed cut input column");
    unsigned seen = c.reference_mask, repeated = c.size < input.leaves ? seen : 0;
    if (!work.take(c.size)) return false;
    for (size_t k = 0; k < c.size; ++k) {
      const auto a = c.deviations[k].mask;
      if (!a || a > 8 || (a & (a - 1))) return fail(err, errc::invalid_graph, j, "invalid directed cut base");
      repeated |= seen & a;
      seen |= a;
    }
    if (__builtin_popcount(repeated) < 2) continue;
    if (n == limit) return true;
    sites[n] = j + 1;
    group[n] = n;
    states[n] = __builtin_popcount(seen);
    binary &= states[n] == 2;
    ++n;
  }
  // Only binary characters use the exact conflict-component rule.
  // For a mixed alphabet we just choose disjoint projections. In both
  // cases the verifier needs only disjointness, never exact decomposition.
  if (binary) {
    for (unsigned i = 0; i < n; ++i) {
      for (unsigned j = 0; j < i; ++j) {
        if (!work.take()) return false;
        if (group[i] == group[j]) continue;
        bool conflict{};
        if (!crosses(input.columns[sites[i]-1], input.columns[sites[j]-1], work, conflict)) return false;
        if (!conflict) continue;
        const auto from = group[i], to = group[j];
        if (!work.take(n)) return false;
        for (unsigned k = 0; k <= i; ++k) if (group[k] == from) group[k] = to;
      }
    }
  } else {
    for (unsigned j = 0; j < n; ++j) group[j] = 0;
  }
  for (unsigned i = 0; i < n; ++i) {
    if (!work.take(n)) return false;
    if (group[i] != i) continue;
    unsigned members[limit]{}, count{};
    for (unsigned j = 0; j < n; ++j) if (group[j] == i) members[count++] = j;
    if (count < 2) continue;
    ++stats.components;
    for (unsigned begin = 0; begin < count;) {
      topology_projected_block b{};
      unsigned product = 1;
      while (begin < count && b.count < topology_block_sites_max) {
        const auto index = members[begin];
        // Prefer a complete small alphabet product. Keep wide, sparse
        // projections available when the number of ranks itself is small.
        if ((input.leaves > 64 || count > topology_block_sites_max) &&
            product * states[index] > lp_limit) break;
        b.sites[b.count++] = sites[index];
        if (product <= lp_limit) product *= states[index];
        ++begin;
      }
      if (b.count >= 2 && !blocks.push(b, err)) return false;
    }
  }
  return true;
}

} // namespace

bool discover_dicut_partition(topology_bound_input input, uint64_t singleton, memory_budget& memory,
                              topology_bound_meter& work, dicut_certificate& out,
                              dicut_search_report& stats, error& err,
                              const buffer<topology_projected_block>* supplied) noexcept {
  out = dicut_certificate{memory};
  stats = {};
  const auto start = work.used;
  buffer<topology_projected_block> proposals{memory,true};
  if (!supplied && !propose(input, work, proposals, stats, err)) return false;
  dicut_certificate proof{memory};
  for (auto b : supplied ? *supplied : proposals) {
    if (!work.take()) return false;
    if (b.count < 2) continue;
    if (b.count > topology_block_sites_max)
      return fail(err, errc::invalid_graph, b.count, "directed cut block is too wide");
    // Plans may order sites for structural pricing. Canonicalize only
    // this copy, so word packing and replay use increasing coordinates.
    if (supplied) {
      if (!work.take(b.count * b.count)) return false;
      for (unsigned i = 1; i < b.count; ++i) {
        const auto s = b.sites[i];
        auto j = i;
        while (j && b.sites[j-1] > s) { b.sites[j] = b.sites[j-1]; --j; }
        b.sites[j] = s;
      }
    }
    dicut_block candidate{};
    buffer<dicut_vertex> support{memory, true};
    dicut_search_report r{};
    if (!discover_dicut_block(input, b, memory, work, candidate, support, r, err)) return false;
    ++stats.blocks;
    stats.charts += r.charts;
    stats.ascents += r.ascents;
    stats.solves += r.solves;
    stats.pivots += r.pivots;
    stats.separated += r.separated;
    stats.vertices += r.vertices;
    stats.arcs += r.arcs;
    stats.pruned += r.pruned;
    stats.contracted += r.contracted;
    stats.leaves += r.leaves;
    stats.shortcuts += r.shortcuts;
    stats.parts += r.parts;
    stats.small_parts += r.small_parts;
    if (r.lower <= r.singleton) continue;
    stats.potentials += r.potentials;
    candidate.first = proof.vertices.size();
    if (!work.take(1 + support.size()) || !proof.blocks.push(candidate, err)) return false;
    for (const auto& v : support) if (!proof.vertices.push(v, err)) return false;
  }
  if (!proof.blocks.empty() &&
      !check_dicut_partition(input, singleton, proof, memory, work, proof.lower, err)) return false;
  stats.lower = proof.lower;
  stats.singleton = singleton;
  stats.work = work.used - start;
  out = static_cast<dicut_certificate&&>(proof);
  return true;
}

} // namespace matsen
