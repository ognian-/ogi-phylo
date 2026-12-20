#include "topology_family_target.hpp"

#include "topology_certify_conflict.hpp"
#include "topology_family_commands.hpp"
#include "topology_family_repack.hpp"

namespace matsen::family {
namespace {

using larch3::family_commands::write_uint;
constexpr size_t none = SIZE_MAX;

struct marker {
  bool required{}, rejected{}, pay{}, force{};
  uint64_t excess{};
  size_t offset{};
};
struct edge {
  size_t a, b;
};
struct origin {
  size_t first, second;
};

struct search {
  uint64_t ceiling;
  const hierarchy_plan& plan;
  const plan_prices& price;
  memory_budget& memory;
  topology_bound_meter& work;
  ogi::io::byte_sink sink;
  error& err;
  topology_certify_detail::conflict_basis b{memory};
  buffer<marker> groups{memory, true};
  buffer<size_t> candidates{memory, true};
  buffer<edge> pairs{memory, true};
  buffer<uint64_t> floors{memory, true};
  slack_rows rows{memory, 0};
  buffer<origin> source{memory, true};
  buffer<size_t> perfect{memory, true};
  uint64_t positive{}, round{};
  buffer<uint8_t> grid_cost{memory, true}, cache{memory, true};
  uint64_t tested{}, excluded{}, forbidden{}, start{work.used};

  bool conflict(size_t a, size_t c) const noexcept {
    return (b.conflicts[a * b.graph_words + c / 64] >> (c % 64)) & 1;
  }
  template <class T>
  bool push(buffer<T>& v, T value) noexcept {
    return (v.size() < v.capacity() || work.take(v.size())) && v.push(value, err);
  }

  bool prepare(topology_bound_input input, bool coupled = false) noexcept {
    if (!topology_certify_detail::build_conflicts(input, nullptr, b, memory, work, err) ||
        !work.take(input.sites) || !floors.resize(input.sites, err) ||
        !work.take(b.groups.size()) || !groups.resize(b.groups.size(), err))
      return false;
    for (const auto& region : plan.regions) {
      if (!work.take()) return false;
      if (!region.site) continue;
      if (region.site > input.sites || b.site_group[region.site - 1] >= groups.size())
        return fail(err, errc::invalid_graph, region.site, "foreign target clade");
      const auto i = b.site_group[region.site - 1];
      if (b.groups[i].count != 2 || plan.floors[region.site - 1])
        return fail(err, errc::invalid_graph, region.site, "invalid target support");
      groups[i].required = true;
    }
    // A partition with at most one repeated state is perfect on every
    // topology. Orientations and names of states do not affect excess.
    for (size_t i = 0; i < groups.size(); ++i) {
      if (!work.take()) return false;
      const auto& p = b.groups[i];
      if (groups[i].required || plan.floors[p.site - 1]) continue;
      unsigned repeated{};
      for (size_t k = 0; k < p.count; ++k) {
        if (!work.take(b.state_words)) return false;
        uint64_t n{};
        for (size_t w = 0; w < b.state_words; ++w)
          n += unsigned(__builtin_popcountll(p.states[k * b.state_words + w]));
        repeated += n > 1;
      }
      if (repeated > 1 && !push(candidates, i)) return false;
    }
    if (coupled) return prepare_pairs();
    if (price.repack) {
      // Only pairs of initially unresolved partitions are used for cuts.
      for (const auto i : candidates) {
        if (!work.take(candidates.size())) return false;
        for (const auto j : candidates)
          if (j < i && conflict(i, j) && !push(pairs, edge{i, j})) return false;
      }
    }
    return true;
  }

  // A pair of characters lives in a 4 by 4 grid. A connected tree
  // spanning a set of observed cells pays at least
  //
  //     number of cells + number of components - 2
  //
  // in the two characters combined. Subdivide simultaneous changes so
  // each step changes only one coordinate. In the graph joining cells in
  // a common row or column, each extra cell can merge at most two prior
  // components. A connected set needs at least one fewer step than cells.
  // Compute component counts in the equivalent bipartite incidence graph.
  bool initialize_grid() noexcept {
    constexpr size_t entries = 1u << 16;
    if (!work.take(entries) || !grid_cost.resize(entries, err)) return false;
    for (unsigned m = 1; m < entries; ++m) {
      if (!work.take(16 * 9)) return false;
      unsigned parent[8]{0, 1, 2, 3, 4, 5, 6, 7}, vertices{}, joins{};
      for (unsigned bits = m; bits; bits &= bits - 1) {
        const unsigned k = unsigned(__builtin_ctz(bits)), a = k / 4, c = 4 + k % 4;
        vertices |= (1u << a) | (1u << c);
        const auto x = parent[a], y = parent[c];
        if (x == y) continue;
        ++joins;
        for (auto& id : parent)
          if (id == x) id = y;
      }
      grid_cost[m] = uint8_t(__builtin_popcount(m) + __builtin_popcount(vertices) - joins - 2);
    }
    return true;
  }

  // A perfect q has one connected component per observed q state. On
  // each edge joining components we may move the i,j changes into one
  // side by subdivision. This leaves a shared bridge cell with no i,j
  // change on the q step. Minimize the sum of local grid bounds over all
  // q component trees and bridge assignments. Any unobserved character
  // state can map to an observed state without increasing the score.
  bool bridge(size_t i, size_t j, size_t q, uint64_t& rhs) noexcept {
    const auto& x = b.groups[i];
    const auto& y = b.groups[j];
    const unsigned d = q == none ? 1 : b.groups[q].count;
    unsigned cells[16]{}, grid[4]{}, count{};
    for (unsigned a = 0; a < x.count; ++a) {
      const auto* u = x.states + a * b.state_words;
      for (unsigned c = 0; c < y.count; ++c) {
        const auto* v = y.states + c * b.state_words;
        const auto bit = 1u << (4 * a + c);
        cells[count++] = bit;
        for (unsigned k = 0; k < d; ++k) {
          const auto* t = q == none ? u : b.groups[q].states + k * b.state_words;
          if (!work.take(b.state_words)) return false;
          for (size_t w = 0; w < b.state_words; ++w) {
            if (u[w] & v[w] & t[w]) {
              grid[k] |= bit;
              break;
            }
          }
        }
      }
    }
    const auto& cost = grid_cost;
    unsigned best = 255;  // Even four full grids cost at most 60.
    auto save = [](unsigned& dest, unsigned val) noexcept { if (val < dest) dest = val; };
    if (d == 1) {
      best = cost[grid[0]];
    } else if (d == 2) {
      if (!work.take(count)) return false;
      for (unsigned k = 0; k < count; ++k)
        save(best, cost[grid[0] | cells[k]] + cost[grid[1] | cells[k]]);
    } else if (d == 3) {
      if (!work.take(3 * count * count)) return false;
      for (unsigned a = 0; a < 3; ++a)
        for (unsigned k = 0; k < count; ++k)
          for (unsigned l = 0; l < count; ++l)
            save(best, cost[grid[a] | cells[k] | cells[l]] + cost[grid[(a + 1) % 3] | cells[k]] +
                           cost[grid[(a + 2) % 3] | cells[l]]);
    } else {
      // Four possible star centers and twelve unoriented paths. Fix the
      // central path cell before minimizing the two outer edges separately.
      if (!work.take((4 * count + 24) * count * count)) return false;
      for (unsigned a = 0; a < 4; ++a)
        for (unsigned k = 0; k < count; ++k)
          for (unsigned l = 0; l < count; ++l)
            for (unsigned r = 0; r < count; ++r)
              save(best, cost[grid[a] | cells[k] | cells[l] | cells[r]] +
                             cost[grid[(a + 1) % 4] | cells[k]] + cost[grid[(a + 2) % 4] | cells[l]] +
                             cost[grid[(a + 3) % 4] | cells[r]]);
      for (unsigned a = 0; a < 4; ++a)
        for (unsigned e = a + 1; e < 4; ++e)
          for (unsigned c = 0; c < 4; ++c) {
            if (c == a || c == e) continue;
            const unsigned f = 6 - a - e - c;
            for (unsigned k = 0; k < count; ++k) {
              unsigned u = 255, v = 255;
              for (unsigned l = 0; l < count; ++l) {
                save(u, cost[grid[a] | cells[l]] + cost[grid[c] | cells[k] | cells[l]]);
                save(v, cost[grid[e] | cells[l]] + cost[grid[f] | cells[k] | cells[l]]);
              }
              save(best, u + v);
            }
          }
    }
    const auto below = unsigned(x.count + y.count - 2);
    // Only incompatible i,j reach this function.
    rhs = best > below ? best - below : 1;
    return true;
  }

  // A conditional pair inequality depends on the three partitions alone.
  // Cache its right side once in round one, then take the maximum over
  // known perfect conditions. Row zero stores that running maximum.
  bool prepare_pairs() noexcept {
    if (!initialize_grid()) return false;
    for (size_t i = 0; i < groups.size(); ++i) {
      if (!work.take(i)) return false;
      if (groups[i].required) continue;
      for (size_t j = 0; j < i; ++j)
        if (!groups[j].required && conflict(i, j) && !push(pairs, edge{i, j})) return false;
    }
    uint64_t cells{};
    if (!checked_mul(candidates.size() + 1, pairs.size(), cells) || cells > SIZE_MAX)
      return fail(err, errc::overflow, pairs.size(), "conditional projection cache overflows");
    if (!work.take(cells) || !cache.resize(size_t(cells), err)) return false;
    if (!work.take(candidates.size())) return false;
    for (size_t k = 0; k < candidates.size(); ++k)
      groups[candidates[k]].offset = (k + 1) * pairs.size();
    for (size_t k = 0; k < pairs.size(); ++k) {
      uint64_t lower{};
      if (!bridge(pairs[k].a, pairs[k].b, none, lower)) return false;
      cache[k] = uint8_t(lower);
    }
    return true;
  }

  // At least D-1 changes are needed over any tuple of characters
  // displaying D different rows, including the fixed reference. Charge
  // each edge where the tuple changes to one of its changing sites.
  // Subtracting distinct-state floors gives a bound on total excess.
  // When q is perfect its excess vanishes, leaving a one- or two-site
  // inequality. Also, incompatible i,j cannot both have zero excess.
  bool projection(size_t i, size_t j, size_t q, uint64_t& rhs) noexcept {
    if (round) return bridge(i, j, q, rhs);
    const auto& x = b.groups[i];
    const auto& y = b.groups[j];
    const unsigned colors = q == none ? 1 : b.groups[q].count;
    const auto below = unsigned(x.count + y.count + colors - 2);
    unsigned count{};
    for (unsigned a = 0; a < x.count; ++a) {
      const auto* u = x.states + a * b.state_words;
      for (unsigned d = 0; d < y.count; ++d) {
        const auto* v = y.states + d * b.state_words;
        for (unsigned k = 0; k < colors; ++k) {
          if (!work.take(b.state_words)) return false;
          const auto* t = q == none ? u : b.groups[q].states + k * b.state_words;
          for (size_t w = 0; w < b.state_words; ++w) {
            if (u[w] & v[w] & t[w]) {
              ++count;
              break;
            }
          }
        }
      }
    }
    rhs = count > below ? count - below : 1;
    return true;
  }

  bool shift(size_t q, uint64_t& base, uint64_t& direct, size_t paid = none) noexcept {
    for (size_t i = 0; i < groups.size(); ++i) {
      if (!work.take()) return false;
      auto& g = groups[i];
      g.excess = plan.floors[b.groups[i].site - 1];
      if (i == paid || (g.rejected && (round || q == none))) g.excess = 1;
      if (q != none && conflict(q, i)) {
        uint64_t lower{};
        if (!projection(i, q, none, lower)) return false;
        if (lower > g.excess) g.excess = lower;
      }
      for (const auto p : perfect) {
        if (!work.take()) return false;
        if (!conflict(p, i)) continue;
        uint64_t lower{};
        if (!projection(i, p, none, lower)) return false;
        if (lower > g.excess) g.excess = lower;
      }
    }
    base = b.distinct_floor;
    direct = price.base.numerator;
    if (!work.take(floors.size())) return false;
    for (size_t s = 0; s < floors.size(); ++s) {
      const auto i = b.site_group[s];
      const auto x = floors[s] = i < groups.size() ? groups[i].excess : 0;
      uint64_t cost{};
      if (!checked_add(base, x, base) || !checked_mul(price.residual[s], x, cost) ||
          !checked_add(direct, cost, direct))
        return fail(err, errc::overflow, s, "target floor overflows");
    }
    uint64_t slack{};
    if (!slack_bound(price.rows, floors.data(), floors.size(), work, slack, err)) return false;
    return checked_add(direct, slack, direct) || fail(err, errc::overflow, q, "target credit overflows");
  }

  // On the zero branch remove every copy of a known perfect partition
  // from the original rows. Repack those inequalities together with new
  // projected rows, under one unit capacity per original coordinate.
  bool condition(size_t q, size_t& impossible) noexcept {
    rows.reset();
    source.clear();
    rows.sites = floors.size();
    rows.ready = true;
    for (size_t r = 0; r < price.rows.rows.size(); ++r) {
      const auto& row = price.rows.rows[r];
      if (!work.take() || !work.take(row.count)) return false;
      const auto first = rows.terms.size();
      // slack_bound checked row extents and original site indices.
      for (size_t k = 0; k < row.count; ++k) {
        const auto& term = price.rows.terms[row.first + k];
        const auto g = b.site_group[term.site];
        if (g < groups.size() && (g == q || groups[g].required)) continue;
        if (term.coefficient && !push(rows.terms, term)) return false;
      }
      if (first == rows.terms.size()) {
        if (!row.rhs) continue;
        impossible = r;
        return true;
      }
      if (!push(source, origin{r, 0}) ||
          !push(rows.rows, slack_row{first, rows.terms.size() - first, row.rhs, 0})) return false;
    }
    for (size_t k = 0; k < pairs.size(); ++k) {
      if (!work.take()) return false;
      const auto [i, j] = pairs[k];
      if (i == q || j == q || groups[i].required || groups[j].required) continue;
      uint64_t rhs{};
      if (!round) {
        if (!projection(i, j, q, rhs)) return false;
      } else {
        rhs = cache[k];
        if (q != none) {
          auto& conditional = cache[groups[q].offset + k];
          if (!conditional) {
            uint64_t lower{};
            if (!bridge(i, j, q, lower)) return false;
            conditional = uint8_t(lower);
          }
          if (conditional > rhs) rhs = conditional;
        }
      }
      const auto x = groups[i].excess;
      if (x >= rhs || groups[j].excess >= rhs - x) continue;
      const auto a = b.groups[i].site, c = b.groups[j].site;
      if (!push(source, origin{a, c}) ||
          !push(rows.rows, slack_row{rows.terms.size(), 2, rhs, 0}) ||
          !push(rows.terms, slack_term{size_t(a - 1), 1}) ||
          !push(rows.terms, slack_term{size_t(c - 1), 1})) return false;
    }
    return true;
  }

  bool field(uint64_t n) noexcept { return sink.write("\t") && write_uint(sink, n); }
  bool encode(const repack_result& result, size_t impossible) noexcept {
    if (!sink.write("\t")) return false;
    if (impossible != none)
      return sink.write("!") && write_uint(sink, impossible) && sink.write("\n");
    bool first = true;
    for (const auto& term : result.terms) {
      if (!work.take() || (!first && !sink.write(","))) return false;
      first = false;
      const auto item = source[term.row];
      if (!write_uint(sink, item.first) ||
          (item.second && (!sink.write("+") || !write_uint(sink, item.second))) ||
          !sink.write("=") || !write_uint(sink, term.mass)) return false;
    }
    return sink.write("\n");
  }

  bool test(size_t q) noexcept {
    const bool summary = q == none;
    const auto before = summary ? start : work.used;
    uint64_t base{}, direct{};
    if (!shift(q, base, direct)) return false;
    repack_result result{memory};
    size_t impossible = none;
    if (price.repack) {
      if (!condition(q, impossible)) return false;
      if (impossible == none &&
          !repack_rows(rows, floors.data(), floors.size(), base, memory, work, result, err)) return false;
    }
    const auto den = price.base.denominator;
    const bool reject = impossible != none || direct > __uint128_t(ceiling) * den ||
                        result.numerator > __uint128_t(ceiling) * result.denominator;
    if (!summary) {
      ++tested;
      groups[q].rejected = reject;
      excluded += reject;
      forbidden += reject && b.groups[q].count == 2;
    }
    if (!sink.write(summary ? "summary" : "perfect") || !field(summary ? 0 : b.groups[q].site) ||
        !field(summary ? 0 : b.groups[q].count) || !field(summary ? 0 : b.capacities[q]) ||
        !field(ceiling) || !field(base) || !field(direct) || !field(den) || !field(result.numerator) ||
        !field(result.denominator) || !field(reject) || !field(tested) || !field(excluded) ||
        !field(forbidden) || !field(work.used - before)) return false;
    return encode(result, impossible);
  }

  // Every branch in a round starts from the same commitments. A positive
  // probe raises all copies by one. A perfect probe removes all copies
  // from the packing and enables conditional inequalities. A rejected
  // probe establishes the complementary predicate by integrality.
  bool probe(size_t i, bool pay, edge contradiction, bool& reject) noexcept {
    const bool summary = i == none;
    const auto q = pay ? none : i;
    const auto before = summary ? start : work.used;
    if (!summary) ++tested;
    uint64_t base{}, direct{}, den{};
    repack_result result{memory};
    size_t impossible = none;
    if (q != none) {
      for (const auto p : perfect) {
        if (!work.take()) return false;
        if (conflict(p, q)) {
          contradiction = {p, q};
          break;
        }
      }
    }
    const bool conflict_found = contradiction.a != none;
    if (!conflict_found) {
      den = price.base.denominator;
      if (!shift(q, base, direct, pay ? i : none) || !condition(q, impossible)) return false;
      if (impossible == none &&
          !repack_rows(rows, floors.data(), floors.size(), base, memory, work, result, err)) return false;
    }
    reject = conflict_found || impossible != none || direct > __uint128_t(ceiling) * den ||
             result.numerator > __uint128_t(ceiling) * result.denominator;
    if (!sink.write(summary ? "summary" : pay ? "positive" : "perfect") || !field(round) ||
        !field(summary ? 0 : b.groups[i].site) || !field(summary ? 0 : b.groups[i].count) ||
        !field(summary ? 0 : b.capacities[i]) || !field(ceiling) || !field(base) ||
        !field(direct) || !field(den) || !field(result.numerator) || !field(result.denominator) ||
        !field(reject) || !field(tested) || !field(perfect.size()) || !field(positive) ||
        !field(work.used - before)) return false;
    if (conflict_found)
      return sink.write("\t!") && write_uint(sink, b.groups[contradiction.a].site) &&
             sink.write("+") && write_uint(sink, b.groups[contradiction.b].site) && sink.write("\n");
    return encode(result, impossible);
  }

  bool propagate(buffer<uint64_t>* perfect_sites, buffer<uint64_t>* forbidden_sites) noexcept {
    if (!sink.write("record\tround\tsite\tstates\tweight\ttarget\tbase\tdirect_n\tdirect_d\tpacked_n"
                    "\tpacked_d\trejected\ttested\tperfect\tpositive\twork\tpacking\n")) return false;
    for (round = 1;; ++round) {
      const auto settled = perfect.size() + positive;
      edge contradiction{none, none};
      for (const auto i : candidates) {
        if (!work.take()) return false;
        auto& g = groups[i];
        if (g.required || g.rejected) continue;
        if (!probe(i, false, contradiction, g.pay) || !probe(i, true, contradiction, g.force))
          return false;
      }
      for (const auto i : candidates) {
        if (!work.take()) return false;
        auto& g = groups[i];
        if (g.required || g.rejected) continue;
        if (g.pay) {
          ++positive;
          g.rejected = true;
        }
        if (g.force) {
          if (g.pay) contradiction = {i, i};
          for (const auto p : perfect) {
            if (!work.take()) return false;
            if (conflict(p, i)) contradiction = {p, i};
          }
          if (!push(perfect, i) || !work.take(pairs.size())) return false;
          for (size_t k = 0; k < pairs.size(); ++k) {
            const auto v = cache[g.offset + k];
            if (v > cache[k]) cache[k] = v;
          }
          g.required = true;
        }
      }
      bool rejected{};
      if (!probe(none, false, contradiction, rejected)) return false;
      if (rejected)
        return (!perfect_sites && !forbidden_sites) ||
               fail(err, errc::invalid_graph, round, "joint target incompatible with witness");
      if (settled == perfect.size() + positive) break;
    }
    if (perfect_sites) {
      if (!work.take(perfect.size()) || !perfect_sites->reserve(perfect.size(), err)) return false;
      perfect_sites->clear();
      for (const auto i : perfect)
        if (b.groups[i].count == 2 && !perfect_sites->push(b.groups[i].site, err)) return false;
    }
    if (forbidden_sites) {
      if (!work.take(candidates.size()) || !forbidden_sites->reserve(positive, err)) return false;
      forbidden_sites->clear();
      for (const auto i : candidates)
        if (groups[i].rejected && b.groups[i].count == 2 &&
            !forbidden_sites->push(b.groups[i].site, err)) return false;
    }
    return true;
  }
};
}  // namespace

bool target(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
            const plan_prices& price, memory_budget& memory, topology_bound_meter& work,
            ogi::io::byte_sink sink, error& err) noexcept {
  if (!sink || !price.base.denominator || price.residual.size() != input.sites ||
      !price.rows.ready || price.rows.sites != input.sites || plan.floors.size() != input.sites ||
      plan.regions.empty() || input.leaves < 2)
    return fail(err, errc::invalid_graph, 0, "missing or incompatible conditional target premises");
  search trial{ceiling, plan, price, memory, work, sink, err};
  if (!trial.prepare(input) ||
      !sink.write("record\tsite\tstates\tweight\ttarget\tbase\tdirect_n\tdirect_d\tpacked_n\tpacked_d"
                  "\trejected\ttested\texcluded\tforbidden_clades\twork\tpacking\n")) return false;
  for (const auto q : trial.candidates)
    if (!trial.test(q)) return false;
  // The only joint statement uses every rejected perfect branch as a
  // one-unit floor on each copy. No branch credit is added to another.
  return trial.test(none) && work.take(0) && sink.flush();
}

bool joint(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
           const plan_prices& price, memory_budget& memory, topology_bound_meter& work,
           ogi::io::byte_sink sink, error& err, buffer<uint64_t>* perfect_sites,
           buffer<uint64_t>* forbidden_sites) noexcept {
  if (!sink || !price.repack || !price.base.denominator || price.residual.size() != input.sites ||
      !price.rows.ready || price.rows.sites != input.sites || plan.floors.size() != input.sites ||
      plan.regions.empty() || input.leaves < 2)
    return fail(err, errc::invalid_graph, 0, "missing or incompatible joint target premises");
  search trial{ceiling, plan, price, memory, work, sink, err};
  return trial.prepare(input, true) && trial.propagate(perfect_sites, forbidden_sites) &&
         work.take(0) && sink.flush();
}

}  // namespace matsen::family
