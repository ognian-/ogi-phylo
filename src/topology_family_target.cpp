#include "topology_family_target.hpp"

#include "topology_certify_conflict.hpp"
#include "topology_family_commands.hpp"
#include "topology_family_repack.hpp"
#include "topology_family_transfer.hpp"

namespace matsen::family {
namespace {

using larch3::family_commands::write_uint;
using topology_bound_detail::partition;
constexpr size_t none = SIZE_MAX;

struct marker {
  bool required{}, rejected{}, pay{}, force{};
  uint64_t excess{};
  size_t offset{none};
};
struct edge {
  size_t a, b;
};
using origin = price_origin;

constexpr ogi::string_view joint_header =
    "record\tround\tsite\tstates\tweight\ttarget\tbase\tdirect_n\tdirect_d\tpacked_n"
    "\tpacked_d\trejected\ttested\tperfect\tpositive\twork\tpacking\n";

// The replay meter pays for all bytes before parsing. Historical work
// counters are checked for consistency, never used as permission to run.
struct proof_reader {
  ogi::string_view rest{};
  uint64_t reported{};

  bool take(ogi::string_view token) noexcept {
    if (!rest.starts_with(token)) return false;
    rest = rest.substr(token.size());
    return true;
  }
  bool number(uint64_t& value) noexcept {
    size_t i = 0;
    value = 0;
    while (i < rest.size() && rest[i] >= '0' && rest[i] <= '9') {
      const auto digit = unsigned(rest[i] - '0');
      if ((i && !value) || value > (UINT64_MAX - digit) / 10) return false;
      value = value * 10 + digit;
      ++i;
    }
    if (!i) return false;
    rest = rest.substr(i);
    return true;
  }
  bool expect(uint64_t value) noexcept {
    uint64_t n{};
    return number(n) && value == n;
  }
  bool field(uint64_t value) noexcept { return expect(value) && take("\t"); }
  bool counter(bool summary) noexcept {
    uint64_t step{};
    if (!number(step) || !take("\t") || !step) return false;
    if (!summary) return checked_add(reported, step, reported);
    if (step <= reported) return false;
    reported = step;
    return true;
  }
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
  buffer<origin> source{memory, true}, cuts{memory, true};
  buffer<size_t> perfect{memory, true};
  uint64_t positive{}, round{};
  buffer<uint8_t> grid_cost{memory, true}, cache{memory, true};
  uint64_t tested{}, excluded{}, forbidden{}, start{work.used};
  proof_reader prior{};
  buffer<uint64_t> masks{memory, true};
  partition merged{};
  buffer<uint64_t> hierarchy{memory, true};
  wide_stats* wide{};
  best_stats* variants{};
  bool pooled{}, triangles{};
  buffer<uint64_t> scale{memory, true};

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
  bool grid_entry(unsigned m) noexcept {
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
    return true;
  }

  bool initialize_grid() noexcept {
    constexpr size_t entries = 1u << 16;
    if (!work.take(entries) || !grid_cost.resize(entries, err)) return false;
    if (wide) return true;
    for (unsigned m = 1; m < entries; ++m)
      if (!grid_entry(m)) return false;
    return true;
  }

  // A single cell probes only a small fraction of the full 4 x 4 table.
  // Cache its costs on first use. A singleton legitimately costs zero.
  struct grid_lookup {
    search& s;
    unsigned operator[](unsigned m) const noexcept {
      if (!s.grid_cost[m] && (m & (m - 1)) && !s.grid_entry(m)) return 0;
      return s.grid_cost[m];
    }
  };

  // A perfect q has one connected component per observed q state. On
  // each edge joining components we may move the i,j changes into one
  // side by subdivision. This leaves a shared bridge cell with no i,j
  // change on the q step. Minimize the sum of local grid bounds over all
  // q component trees and bridge assignments. Any unobserved character
  // state can map to an observed state without increasing the score.
  bool grid_bound(const partition& x, const partition& y, const partition* q,
                  uint64_t& rhs, bool incompatible = true) noexcept {
    const unsigned d = q ? q->count : 1;
    unsigned cells[16]{}, grid[4]{}, count{};
    for (unsigned a = 0; a < x.count; ++a) {
      const auto* u = x.states + a * b.state_words;
      for (unsigned c = 0; c < y.count; ++c) {
        const auto* v = y.states + c * b.state_words;
        const auto bit = 1u << (4 * a + c);
        cells[count++] = bit;
        for (unsigned k = 0; k < d; ++k) {
          const auto* t = q ? q->states + k * b.state_words : u;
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
    const grid_lookup cost{*this};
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
    if (work.stop != topology_bound_stop::none) return false;
    const auto below = unsigned(x.count + y.count - 2);
    rhs = best > below ? best - below : unsigned(incompatible);
    return true;
  }

  bool bridge(size_t i, size_t j, size_t q, uint64_t& rhs) noexcept {
    return grid_bound(b.groups[i], b.groups[j], q == none ? nullptr : &b.groups[q], rhs);
  }

  // Two compatible distinct perfect binary partitions have three occupied
  // intersection classes. They change on two distinct edges and hence the
  // tuple itself is a perfect three-state character, including the UA.
  bool combine(size_t a, size_t c) noexcept {
    uint64_t size{};
    if (!checked_mul(b.state_words, 4, size) || size > SIZE_MAX)
      return fail(err, errc::overflow, a, "joint character size overflows");
    if (!work.take(size) || !masks.resize(size_t(size), err)) return false;
    unsigned n{};
    for (size_t i = 0; i < 2; ++i)
      for (size_t j = 0; j < 2; ++j) {
        uint64_t bits{};
        for (size_t w = 0; w < b.state_words; ++w) {
          const auto word = b.groups[a].states[i * b.state_words + w] &
                            b.groups[c].states[j * b.state_words + w];
          masks[n * b.state_words + w] = word;
          bits |= word;
        }
        n += bits != 0;
      }
    if (n != 3) return fail(err, errc::invalid_graph, a, "invalid joint binary intersection");
    merged = {0, masks.data(), 0, 3};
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
      if (hierarchy.size() && hierarchy[i] > g.excess) g.excess = hierarchy[i];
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
      if (merged.states && !g.required && i != q) {
        uint64_t lower{};
        if (!grid_bound(b.groups[i], merged, nullptr, lower, false)) return false;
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
  bool conditional_bound(size_t q, size_t k, uint64_t& rhs) noexcept {
    auto& conditional = cache[groups[q].offset + k];
    if (!conditional) {
      uint64_t lower{};
      if (!bridge(pairs[k].a, pairs[k].b, q, lower)) return false;
      conditional = uint8_t(lower);
    }
    if (conditional > rhs) rhs = conditional;
    return true;
  }

  // Equal site partitions (including the reference) incur equal excess
  // on every tree, regardless of state names. Redistribute a coefficient
  // equally over its copies so a proof can spend their shared capacity.
  // Multiply each row by the LCM of the multiplicities it uses. Limiting
  // averaging to groups of at most ten bounds multipliers by 2520.
  // The trace converts back to masses on the original integer rows.
  bool average() noexcept {
    buffer<size_t> first{memory, true}, next{memory, true}, used{memory, true};
    if (!work.take(groups.size()) || !work.take(floors.size()) || !work.take(rows.rows.size()) ||
        !first.resize(groups.size(), err) || !next.resize(floors.size(), err) ||
        !used.resize(floors.size(), err) || !scale.resize(rows.rows.size(), err)) return false;
    for (auto& i : first) i = none;
    for (size_t site = floors.size(); site-- > 0;) {
      const auto i = b.site_group[site];
      if (i >= groups.size()) continue;
      next[site] = first[i];
      first[i] = site;
    }
    const auto copies = [&](size_t site) noexcept -> uint64_t {
      const auto i = b.site_group[site];
      return i < groups.size() && b.capacities[i] <= 10 ? b.capacities[i] : 1;
    };
    buffer<slack_term> expanded{memory, true};
    for (size_t r = 0; r < rows.rows.size(); ++r) {
      auto& row = rows.rows[r];
      if (!work.take(row.count)) return false;
      auto& factor = scale[r];
      factor = 1;
      for (size_t k = 0; k < row.count; ++k) {
        const auto n = copies(rows.terms[row.first + k].site);
        auto a = factor, c = n;
        while (c) {
          const auto rest = a % c;
          a = c;
          c = rest;
        }
        factor *= n / a;
      }
      const auto begin = expanded.size();
      for (size_t k = 0; k < row.count; ++k) {
        const auto& term = rows.terms[row.first + k];
        const auto n = copies(term.site);
        uint64_t coefficient{};
        if (!checked_mul(term.coefficient, factor / n, coefficient))
          return fail(err, errc::overflow, r, "shared coefficient overflows");
        auto site = n == 1 ? term.site : first[b.site_group[term.site]];
        for (; site != none; site = n == 1 ? none : next[site]) {
          if (!work.take()) return false;
          // A row may already have terms on several copies of this group.
          if (used[site] > begin) {
            auto& out = expanded[used[site] - 1].coefficient;
            if (!checked_add(out, coefficient, out))
              return fail(err, errc::overflow, r, "merged coefficient overflows");
          } else {
            if (!push(expanded, slack_term{site, coefficient})) return false;
            used[site] = expanded.size();
          }
        }
      }
      row.first = begin;
      row.count = expanded.size() - begin;
      if (!checked_mul(row.rhs, factor, row.rhs))
        return fail(err, errc::overflow, r, "shared row demand overflows");
    }
    rows.terms = static_cast<buffer<slack_term>&&>(expanded);
    return true;
  }

  // Restrict the newly constructed rows to historical identifiers, then
  // repack in this receiving context. Preserve the unscaled bank so the
  // caller can recheck every weight directly on the original coordinates.
  bool propose(transfer_receipt& claim) noexcept {
    if (__uint128_t(claim.direct) > __uint128_t(ceiling) * claim.direct_den) {
      claim.kind = "direct";
      claim.numerator = claim.direct;
      claim.denominator = claim.direct_den;
      claim.certificate = "-";
      return true;
    }
    slack_rows raw = static_cast<slack_rows&&>(rows);
    rows = slack_rows{memory, 0};
    rows.sites = raw.sites;
    rows.ready = true;
    buffer<size_t> ids{memory, true};
    for (size_t j = 0; j < source.size(); ++j) {
      if (!work.take(1 + 64u - unsigned(__builtin_clzll(claim.bank.size() | 1)))) return false;
      const auto i = transfer_index(claim.bank, source[j]);
      if (i == none) continue;
      const auto r = raw.rows[j];
      if (!work.take(r.count) || !push(ids, i) ||
          !push(rows.rows, slack_row{rows.terms.size(), r.count, r.rhs, 0})) return false;
      for (size_t k = 0; k < r.count; ++k)
        if (!push(rows.terms, raw.terms[r.first + k])) return false;
    }
    repack_result fit{memory};
    if (!average() || !repack_rows(rows, floors.data(), floors.size(), claim.base,
                                  memory, work, fit, err) || !work.take(fit.terms.size())) return false;
    for (auto item : fit.terms) {
      if (!checked_mul(item.mass, scale[item.row], item.mass))
        return fail(err, errc::overflow, item.row, "transfer proposal overflows");
      item.row = ids[item.row];
      if (!push(*claim.proposal, item)) return false;
    }
    claim.kind = fit.numerator > __uint128_t(ceiling) * fit.denominator ? "dual" : "open";
    claim.numerator = fit.numerator;
    claim.denominator = fit.denominator;
    rows = static_cast<slack_rows&&>(raw);
    return true;
  }

  bool condition(size_t q, size_t& impossible, size_t second = none, size_t first_extra = none) noexcept {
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
    buffer<uint64_t> links{memory, true};
    if (triangles && (!work.take(b.conflicts.size()) || !links.resize(b.conflicts.size(), err))) return false;
    for (size_t k = 0; k < pairs.size(); ++k) {
      if (!work.take()) return false;
      const auto [i, j] = pairs[k];
      if (i == q || j == q || groups[i].required || groups[j].required) continue;
      uint64_t rhs{};
      if (!round) {
        if (!projection(i, j, q, rhs)) return false;
      } else {
        rhs = cache[k];
        if (q != none && !conditional_bound(q, k, rhs)) return false;
        if (second != none && !conditional_bound(second, k, rhs)) return false;
        for (size_t h = first_extra; h < perfect.size(); ++h)
          if (!work.take() || !conditional_bound(perfect[h], k, rhs)) return false;
        if (merged.states) {
          uint64_t lower{};
          if (!grid_bound(b.groups[i], b.groups[j], &merged, lower)) return false;
          if (lower > rhs) rhs = lower;
        }
      }
      const auto x = groups[i].excess;
      if (x >= rhs || groups[j].excess >= rhs - x) continue;
      const auto a = b.groups[i].site, c = b.groups[j].site;
      if (!push(source, origin{a, c}) ||
          !push(rows.rows, slack_row{rows.terms.size(), 2, rhs, 0}) ||
          !push(rows.terms, slack_term{size_t(a - 1), 1}) ||
          !push(rows.terms, slack_term{size_t(c - 1), 1})) return false;
      if (!wide) continue;
      ++wide->edges;
      if (!triangles) continue;
      // A retained projection forbids simultaneously attaining the two
      // integer floors. A triangle therefore pays at least two extra units.
      // Pairs are generated by increasing high endpoint, then low endpoint.
      auto* left = links.data() + i * b.graph_words;
      const auto* right = links.data() + j * b.graph_words;
      if (!work.take(j / 64 + 1)) return false;
      for (size_t w = 0; w <= j / 64; ++w) {
        for (auto common = left[w] & right[w]; common; common &= common - 1) {
          if (!work.take()) return false;
          const auto v = 64 * w + unsigned(__builtin_ctzll(common));
          const auto d = b.groups[v].site;
          const auto cost = x + groups[j].excess + groups[v].excess + 2;
          if (!push(source, origin{a, c, 0, d}) ||
              !push(rows.rows, slack_row{rows.terms.size(), 3, cost, 0}) ||
              !push(rows.terms, slack_term{size_t(a - 1), 1}) ||
              !push(rows.terms, slack_term{size_t(c - 1), 1}) ||
              !push(rows.terms, slack_term{size_t(d - 1), 1})) return false;
          ++wide->triangles;
        }
      }
      left[j / 64] |= uint64_t{1} << (j % 64);
    }
    for (const auto& cut : cuts) {
      if (!work.take()) return false;
      const auto i = b.site_group[cut.first - 1], j = b.site_group[cut.second - 1];
      const auto k = cut.third ? b.site_group[cut.third - 1] : none;
      if (groups[i].required || groups[j].required || (k != none && groups[k].required) ||
          groups[i].excess + groups[j].excess + (k != none ? groups[k].excess : 0) >= cut.bound) continue;
      if (!push(source, cut) ||
          !push(rows.rows, slack_row{rows.terms.size(), cut.third ? 3u : 2u, cut.bound, 0}) ||
          !push(rows.terms, slack_term{cut.first - 1, 1}) ||
          !push(rows.terms, slack_term{cut.second - 1, 1}) ||
          (cut.third && !push(rows.terms, slack_term{cut.third - 1, 1}))) return false;
    }
    return !pooled || average();
  }

  // Build the full projected bank once. Filtering out grid triangles
  // preserves both the order and the demands of the base bank. Each row
  // is averaged independently, so the same filter works after pooling.
  bool best_packing(uint64_t base, uint64_t direct, repack_result& result) noexcept {
    auto& out = *variants;
    const auto den = price.base.denominator;
    buffer<size_t> index{memory, true};
    slack_rows plain{memory, 0};
    plain.sites = rows.sites;
    plain.ready = true;
    if (wide->triangles) {
      if (!work.take(source.size()) || !index.reserve(source.size(), err)) return false;
      for (size_t r = 0; r < source.size(); ++r)
        if ((source[r].bound || !source[r].third) && !index.push(r, err)) return false;
      if (!work.take(index.size()) || !plain.rows.resize(index.size(), err)) return false;
    }

    auto solve = [&](unsigned mode) noexcept {
      const bool filter = wide->triangles && !(mode & 2);
      if (filter) {
        if (!work.take(index.size())) return false;
        for (size_t k = 0; k < index.size(); ++k) plain.rows[k] = rows.rows[index[k]];
        // Row extents point into one shared array. Temporarily lend the
        // terms to the filtered solve, then return them to the full bank.
        plain.terms = static_cast<buffer<slack_term>&&>(rows.terms);
      }
      repack_result candidate{memory};
      const bool ok = repack_rows(filter ? plain : rows, floors.data(), floors.size(), base,
                                  memory, work, candidate, err);
      if (filter) rows.terms = static_cast<buffer<slack_term>&&>(plain.terms);
      if (!ok || !work.take()) return false;
      const bool packed = __uint128_t(candidate.numerator) * den > __uint128_t(direct) * candidate.denominator;
      const auto n = out.numerator[mode] = packed ? candidate.numerator : direct;
      const auto d = out.denominator[mode] = packed ? candidate.denominator : den;
      const auto lhs = __uint128_t(n) * out.denominator[out.winner];
      const auto rhs = __uint128_t(d) * out.numerator[out.winner];
      if (!mode || lhs > rhs || (lhs == rhs && mode < out.winner)) {
        if (filter) {
          if (!work.take(candidate.terms.size())) return false;
          for (auto& term : candidate.terms) term.row = index[term.row];
        }
        out.winner = mode;
        result = static_cast<repack_result&&>(candidate);
      }
      return true;
    };

    // Solve both unpooled modes before changing the bank. Identical
    // modes reuse their exact fraction and cannot beat the earlier tie.
    if (!solve(0) || (wide->triangles && !solve(2)) || !average() || !work.take(scale.size())) return false;
    bool changed{};
    for (const auto factor : scale) changed |= factor > 1;
    if (changed && (!solve(1) || (wide->triangles && !solve(3)))) return false;
    for (unsigned mode = 1; mode < 4; ++mode) {
      const auto from = mode & ((changed ? 1u : 0u) | (wide->triangles ? 2u : 0u));
      out.numerator[mode] = out.numerator[from];
      out.denominator[mode] = out.denominator[from];
    }
    pooled = out.winner & 1;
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
      auto mass = term.mass;
      if (pooled && !checked_mul(mass, scale[term.row], mass))
        return fail(err, errc::overflow, term.row, "shared packing mass overflows");
      if ((item.bound && !sink.write("h")) || (!item.bound && item.third && !sink.write("g")) ||
          !write_uint(sink, item.first) ||
          (item.second && (!sink.write("+") || !write_uint(sink, item.second))) ||
          (item.third && (!sink.write("+") || !write_uint(sink, item.third))) ||
          !sink.write("=") || !write_uint(sink, mass)) return false;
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

  // Match a strictly increasing subsequence of today's reconstructed
  // rows. The file names a receipt row or two original sites, never the
  // coefficients or right sides. The same integer capacity check applies
  // to old and newly discovered packings.
  bool replay_probe(size_t i, bool pay, edge contradiction, uint64_t base,
                    uint64_t direct, uint64_t den, size_t impossible, bool& reject) noexcept {
    const bool summary = i == none;
    uint64_t numerator{}, scale{}, decision{};
    if (!prior.take(summary ? "summary\t" : pay ? "positive\t" : "perfect\t") ||
        !prior.field(round) || !prior.field(summary ? 0 : b.groups[i].site) ||
        !prior.field(summary ? 0 : b.groups[i].count) || !prior.field(summary ? 0 : b.capacities[i]) ||
        !prior.field(ceiling) || !prior.field(base) || !prior.field(direct) || !prior.field(den) ||
        !prior.number(numerator) || !prior.take("\t") || !prior.number(scale) || !prior.take("\t") ||
        !prior.number(decision) || !prior.take("\t") || !prior.field(tested) ||
        !prior.field(perfect.size()) || !prior.field(positive) || !prior.counter(summary)) return false;
    if (contradiction.a != none || impossible != none) {
      reject = true;
      if (decision != 1 || numerator || scale || !prior.take("!")) return false;
      if (contradiction.a != none)
        return prior.expect(b.groups[contradiction.a].site) && prior.take("+") &&
               prior.expect(b.groups[contradiction.b].site) && prior.take("\n");
      return prior.expect(impossible) && prior.take("\n");
    }

    buffer<repack_term> terms{memory, true};
    size_t at{};
    while (!prior.take("\n")) {
      uint64_t first{}, second{}, mass{};
      if ((!terms.empty() && !prior.take(",")) || !prior.number(first) ||
          (prior.take("+") && (!prior.number(second) || !second)) ||
          !prior.take("=") || !prior.number(mass)) return false;
      while (at < source.size() && (source[at].first != first || source[at].second != second)) {
        if (!work.take()) return false;
        ++at;
      }
      if (at == source.size() || !work.take() || !push(terms, repack_term{at, mass})) return false;
      ++at;
    }
    if (!check_repack(rows, floors.data(), floors.size(), base, terms.data(), terms.size(),
                      numerator, scale, memory, work, err)) return false;
    reject = direct > __uint128_t(ceiling) * den || numerator > __uint128_t(ceiling) * scale;
    return decision == uint64_t(reject);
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
      if (!prior.rest.data() && impossible == none &&
          !repack_rows(rows, floors.data(), floors.size(), base, memory, work, result, err)) return false;
    }
    if (prior.rest.data())
      return replay_probe(i, pay, contradiction, base, direct, den, impossible, reject);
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

  bool propagate(buffer<uint64_t>* perfect_sites, buffer<uint64_t>* forbidden_sites,
                 joint_state* state) noexcept {
    if (prior.rest.data()) {
      if (!work.take(prior.rest.size()) || !prior.take(joint_header)) return false;
    } else if (!sink.write(joint_header)) return false;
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
        return (!perfect_sites && !forbidden_sites && !state) ||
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
    if (state) {
      if (!work.take(candidates.size())) return false;
      state->perfect.clear();
      state->positive.clear();
      state->unresolved.clear();
      for (const auto i : candidates) {
        const auto& g = groups[i];
        auto& list = g.required ? state->perfect : g.rejected ? state->positive : state->unresolved;
        if (!push(list, b.groups[i].site)) return false;
      }
    }
    return true;
  }

  size_t representative(uint64_t site) const noexcept {
    if (!site || site > b.site_group.size()) return none;
    const auto i = b.site_group[site - 1];
    if (i >= groups.size() || groups[i].offset == none || b.groups[i].site != site) return none;
    return i;
  }

  // The caller validated the commitments for this hierarchy. Rebuild the
  // shared condition cache without replaying the probe history a second time.
  bool install(const joint_state& state) noexcept {
    round = 1;
    const auto mark = [&](const buffer<uint64_t>& sites, bool zero, bool paid) noexcept {
      for (auto s : sites) {
        if (!work.take()) return false;
        const auto i = representative(s);
        if (i == none || groups[i].force)
          return fail(err, errc::invalid_graph, s, "foreign or duplicated joint commitment");
        auto& g = groups[i];
        g.force = true;
        g.required = zero;
        g.rejected = paid;
        if (!zero) continue;
        for (const auto p : perfect) {
          if (!work.take()) return false;
          if (conflict(p, i)) return fail(err, errc::invalid_graph, s, "contradictory joint commitments");
        }
        if (!push(perfect, i)) return false;
      }
      return true;
    };
    if (!mark(state.perfect, true, false) || !mark(state.positive, false, true) ||
        !mark(state.unresolved, false, false) || !work.take(candidates.size())) return false;
    for (const auto i : candidates)
      if (!groups[i].force) return fail(err, errc::invalid_graph, i, "missing joint commitment");
    for (size_t k = 0; k < pairs.size(); ++k) {
      if (!work.take()) return false;
      const auto [i, j] = pairs[k];
      if (groups[i].required || groups[j].required) continue;
      uint64_t rhs = cache[k];
      for (const auto p : perfect)
        if (!conditional_bound(p, k, rhs)) return false;
      cache[k] = uint8_t(rhs);
    }
    return true;
  }

  bool pair_branch(size_t ordinal, size_t a, size_t c, unsigned branch, uint8_t& rejected) noexcept {
    const auto before = work.used;
    if (!work.take()) return false;
    const auto q = (branch & 2) ? none : a;
    const auto second = (branch & 1) ? none : c;
    edge contradiction{none, none};
    for (const auto p : perfect) {
      if (!work.take()) return false;
      if (q != none && conflict(p, q)) contradiction = {p, q};
      if (second != none && conflict(p, second)) contradiction = {p, second};
    }
    if (!branch && conflict(a, c)) contradiction = {a, c};
    const bool incompatible = contradiction.a != none;
    uint64_t base{}, direct{}, den{};
    repack_result result{memory};
    size_t impossible = none;
    if (!incompatible) {
      // Temporarily extend the permanent commitments by the second answer.
      // The first uses exactly the one-probe path. No outcome is carried
      // to another branch or another pair.
      if (second != none) {
        if (!push(perfect, c)) return false;
        groups[c].required = true;
      } else {
        groups[c].rejected = true;
      }
      if (!branch && !combine(a, c)) return false;
      den = price.base.denominator;
      if (!shift(q, base, direct, q == none ? a : none) || !condition(q, impossible, second))
        return false;
      if (impossible == none &&
          !repack_rows(rows, floors.data(), floors.size(), base, memory, work, result, err)) return false;
      merged = {};
      if (second != none) perfect.pop();
      groups[c].required = groups[c].rejected = false;
    }
    const bool closed = incompatible || impossible != none || direct > __uint128_t(ceiling) * den ||
                        result.numerator > __uint128_t(ceiling) * result.denominator;
    if (closed) rejected |= uint8_t(1u << branch);
    if (!sink.write("pair") || !field(ordinal) || !field(b.groups[a].site) || !field(b.groups[c].site) ||
        !field(branch) || !field(ceiling) || !field(base) || !field(direct) || !field(den) ||
        !field(result.numerator) || !field(result.denominator) || !field(closed) ||
        !field(work.used - before)) return false;
    if (incompatible)
      return sink.write("\t!") && write_uint(sink, b.groups[contradiction.a].site) &&
             sink.write("+") && write_uint(sink, b.groups[contradiction.b].site) && sink.write("\n");
    return encode(result, impossible);
  }

  bool sweep(const buffer<joint_pair>& requests, buffer<uint8_t>& rejected) noexcept {
    if (!work.take(requests.size()) || !rejected.reserve(requests.size(), err) ||
        !sink.write("record\tordinal\tfirst\tsecond\tbranch\ttarget\tbase\tdirect_n\tdirect_d\tpacked_n"
                    "\tpacked_d\trejected\twork\tpacking\n")) return false;
    rejected.clear();
    for (const auto [left, right] : requests) {
      const auto a = representative(left), c = representative(right);
      if (a == none || c == none || a == c || b.groups[a].count != 2 || b.groups[c].count != 2 ||
          groups[a].required || groups[a].rejected || groups[c].required || groups[c].rejected)
        return fail(err, errc::invalid_graph, rejected.size(), "expected two unresolved binary supports");
      uint8_t bits{};
      for (unsigned branch = 0; branch < 4; ++branch)
        if (!pair_branch(rejected.size(), a, c, branch, bits)) return false;
      if (!rejected.push(bits, err)) return false;
    }
    return true;
  }
};

// Minimum cost of a single character over the cell. The message to a
// parent at state x includes the incoming edge. At small junctions a
// subset chart can therefore minimize over all root splits directly,
// skipping any union that is a forbidden clade. At a large junction let
// P contain x and the internal states of a particular local refinement.
// Its backbone (including its incoming edge) pays at least |P|-1, and
// each child's incoming state belongs to P. Minimizing this relaxation
// over palettes is safe even when the junction has forbidden unions.
// Unobserved states can always map to an observed state at no extra cost.
struct hierarchy_cost {
  static constexpr size_t limit = 6;
  static constexpr uint64_t infinity = UINT64_MAX / 4;
  struct message {
    uint64_t value[16];
  };
  search& s;
  symbolic_result tree{s.memory};
  buffer<uint64_t> blocked{s.memory, true};
  buffer<message> cost{s.memory, true}, dp{s.memory, true};
  buffer<size_t> active{s.memory, true};
  bool small{true};

  bool prepare(symbolic_masks required, symbolic_masks forbidden) noexcept {
    family_math math{s.memory, s.work, SIZE_MAX, 0, s.err};
    if (!symbolic(s.b.leaves, &required, 1, {}, math, s.memory, s.work, tree, s.err)) return false;
    if ((forbidden.count && !forbidden.data) || forbidden.count > SIZE_MAX / sizeof(uint64_t) / tree.words ||
        tree.tips >= infinity / 2)
      return fail(s.err, errc::invalid_graph, tree.tips, "invalid hierarchy price extent");
    if (!s.work.take(tree.tips + 2 * tree.regions.size()) ||
        !cost.resize(tree.tips + tree.regions.size(), s.err) ||
        !blocked.resize(tree.regions.size(), s.err) || !dp.resize(1u << limit, s.err)) return false;
    for (size_t j = 0; j < tree.regions.size(); ++j) {
      const auto [begin, count] = tree.regions[j];
      blocked[j] = 0;
      if (count > limit) { small = false; continue; }
      for (size_t r = 0; r < forbidden.count; ++r) {
        const auto* row = forbidden.data + r * tree.words;
        unsigned subset{};
        bool exact = true;
        for (size_t w = 0; w < tree.words && exact; ++w) {
          if (!s.work.take(1 + count)) return false;
          uint64_t bits{};
          for (size_t k = 0; k < count; ++k) {
            const size_t id = tree.children[begin + k];
            const auto part = id < tree.tips
                ? (id / 64 == w ? uint64_t{1} << (id % 64) : 0)
                : tree.masks[(id - tree.tips) * tree.words + w];
            if (part & row[w]) {
              subset |= 1u << k;
              bits |= part;
            }
          }
          exact = bits == row[w];
        }
        // A child straddling several words must be included in full.
        if (!exact || !subset) continue;
        for (size_t w = 0; w < tree.words && exact; ++w) {
          if (!s.work.take(count)) return false;
          for (size_t k = 0; k < count; ++k) {
            if (!(subset & (1u << k))) continue;
            const size_t id = tree.children[begin + k];
            if (id >= tree.tips && (tree.masks[(id - tree.tips) * tree.words + w] & ~row[w]))
              exact = false;
          }
        }
        if (exact) blocked[j] |= uint64_t{1} << subset;
      }
    }
    return true;
  }

  static void lower(uint64_t& a, uint64_t b) noexcept { if (b < a) a = b; }
  template <bool upper = false>
  bool local(size_t j, unsigned states, message& out, unsigned width = 1) noexcept {
    const auto [begin, count] = tree.regions[j];
    if (count > limit) {
      for (unsigned x = 0; x < states; ++x) out.value[x] = infinity;
      for (unsigned palette = 1; palette < (1u << states); ++palette) {
        uint64_t value = unsigned(__builtin_popcount(palette)) - 1;
        if (!s.work.take((count + 1) * states)) return false;
        for (size_t k = 0; k < count; ++k) {
          const auto& child = cost[tree.children[begin + k]];
          uint64_t least = infinity;
          for (unsigned x = 0; x < states; ++x)
            if (palette & (1u << x)) lower(least, child.value[x]);
          value += least;
        }
        for (unsigned x = 0; x < states; ++x)
          if (palette & (1u << x)) lower(out.value[x], value);
      }
      return true;
    }

    const unsigned full = (1u << count) - 1;
    for (unsigned mask = 1; mask <= full; ++mask) {
      if (!s.work.take(3 * states)) return false;
      auto& here = dp[mask];
      for (unsigned x = 0; x < states; ++x) here.value[x] = upper ? 0 : infinity;
      if (!upper && (blocked[j] & (uint64_t{1} << mask))) continue;
      if (!(mask & (mask - 1))) {
        here = cost[tree.children[begin + unsigned(__builtin_ctz(mask))]];
        continue;
      }
      for (unsigned a = (mask - 1) & mask; a > (mask ^ a); a = (a - 1) & mask) {
        if (!s.work.take(states)) return false;
        for (unsigned x = 0; x < states; ++x) {
          const auto sum = dp[a].value[x] + dp[mask ^ a].value[x];
          if (upper ? sum > here.value[x] : sum < here.value[x]) here.value[x] = sum;
        }
      }
      // Min-plus convolution with Hamming distance, one axis at a time.
      for (unsigned column = 0; column < width; ++column) {
        uint64_t best = infinity;
        for (unsigned x = column; x < states; x += width) lower(best, here.value[x]);
        for (unsigned x = column; x < states; x += width) lower(here.value[x], best + 1);
      }
      if (width > 1) {
        if (!s.work.take(2 * states)) return false;
        for (unsigned row = 0; row < states; row += width) {
          uint64_t best = infinity;
          for (unsigned x = row; x < row + width; ++x) lower(best, here.value[x]);
          for (unsigned x = row; x < row + width; ++x) lower(here.value[x], best + 1);
        }
      }
    }
    out = dp[full];
    return out.value[0] != infinity || fail(s.err, errc::invalid_graph, j, "empty local resolution");
  }

  unsigned state(const partition& p, size_t t) const noexcept {
    for (unsigned x = 0; x < p.count; ++x)
      if ((p.states[x * s.b.state_words + t / 64] >> (t % 64)) & 1) return x;
    return 0;
  }

  // With bounded local arity, minimize two characters on a common tree
  // by using ordered state pairs and Hamming edge costs. This also covers
  // pairs whose unconstrained partitions were compatible. As an economy,
  // skip large candidate sets and characters known to be invariant.
  bool pairs() noexcept {
    if (active.size() > 96) return true;
    const auto n = active.size();
    buffer<uint8_t> edge{s.memory, true};
    if (!s.work.take(n * n) || !edge.resize(n * n, s.err)) return false;
    for (auto& x : edge) x = 0;
    for (size_t a = 0; a < active.size(); ++a) {
      for (size_t b = 0; b < a; ++b) {
        const auto i = active[a], j = active[b];
        const auto& p = s.b.groups[i];
        const auto& q = s.b.groups[j];
        const unsigned states = unsigned(p.count) * q.count;
        if (!s.work.take((states + 8) * (tree.tips + 1))) return false;
        for (size_t t = 0; t < tree.tips; ++t) {
          const unsigned u = state(p, t), v = state(q, t);
          for (unsigned x = 0; x < p.count; ++x)
            for (unsigned y = 0; y < q.count; ++y)
              cost[t].value[x * q.count + y] = unsigned(x != u) + unsigned(y != v);
        }
        for (size_t k = 0; k < tree.regions.size(); ++k)
          if (!local(k, states, cost[tree.tips + k], q.count)) return false;
        const unsigned ua = state(p, tree.tips) * q.count + state(q, tree.tips);
        const auto bound = cost[cost.size() - 1].value[ua] + 2 - p.count - q.count;
        if (bound <= s.hierarchy[i] + s.hierarchy[j]) continue;
        if (!s.push(s.cuts, origin{p.site, q.site, bound}) || !s.work.take(b)) return false;
        edge[a * n + b] = 1;
        // At most one vertex of a triangle can attain its minimum.
        // Costs are integral, so charge at least two extra substitutions.
        for (size_t c = 0; c < b; ++c) {
          if (!edge[a * n + c] || !edge[b * n + c]) continue;
          const auto k = active[c];
          const auto rhs = 2 + s.hierarchy[i] + s.hierarchy[j] + s.hierarchy[k];
          if (!s.push(s.cuts, origin{p.site, q.site, rhs, s.b.groups[k].site})) return false;
        }
      }
    }
    return true;
  }

  bool compute() noexcept {
    if (!s.work.take(s.groups.size()) || !s.hierarchy.resize(s.groups.size(), s.err)) return false;
    for (size_t i = 0; i < s.groups.size(); ++i) {
      const auto& p = s.b.groups[i];
      s.hierarchy[i] = 0;
      unsigned repeated{}, ua{};
      for (unsigned x = 0; x < p.count; ++x) {
        const auto* mask = p.states + x * s.b.state_words;
        if (!s.work.take(s.b.state_words)) return false;
        size_t n{};
        for (size_t w = 0; w < s.b.state_words; ++w) n += unsigned(__builtin_popcountll(mask[w]));
        repeated += n > 1;
        if ((mask[tree.tips / 64] >> (tree.tips % 64)) & 1) ua = x;
      }
      if (repeated < 2) continue;
      for (unsigned x = 0; x < p.count; ++x) {
        const auto* mask = p.states + x * s.b.state_words;
        if (!s.work.take(tree.tips)) return false;
        for (size_t t = 0; t < tree.tips; ++t) cost[t].value[x] = 1 - ((mask[t / 64] >> (t % 64)) & 1);
      }
      for (size_t j = 0; j < tree.regions.size(); ++j)
        if (!local(j, p.count, cost[tree.tips + j])) return false;
      const auto score = cost[cost.size() - 1].value[ua];
      if (score + 1 < p.count) return fail(s.err, errc::invalid_graph, i, "invalid hierarchy price");
      s.hierarchy[i] = score + 1 - p.count;
      if (!small || s.groups[i].required) continue;
      // Maximizing over splits *before* minimizing over the internal
      // state upper-bounds every resolution's minimum. Equality with
      // the lower envelope proves this site cannot improve a pair row.
      for (size_t j = 0; j < tree.regions.size(); ++j)
        if (!local<true>(j, p.count, cost[tree.tips + j])) return false;
      if (cost[cost.size() - 1].value[ua] > score && !s.push(active, i)) return false;
    }
    return pairs();
  }
};

// Each binary support contributes two literals, even for perfection and
// odd for excess. Every rejected conjunction (a,b) supplies a -> !b and
// b -> !a. Crossing supports already reject their joint perfect branch.
struct implications {
  search& s;
  transfer_receipt* receipt{};
  buffer<size_t> variables{s.memory, true}, index{s.memory, true}, ordered{s.memory, true};
  buffer<uint64_t> graph{s.memory, true};
  size_t words{};

  bool reaches(size_t a, size_t b) const noexcept {
    return (graph[a * words + b / 64] >> (b % 64)) & 1;
  }
  void set(size_t a, size_t b) noexcept {
    graph[a * words + b / 64] |= uint64_t{1} << (b % 64);
  }
  void forbid(size_t a, size_t b) noexcept {
    set(a, b ^ 1);
    set(b, a ^ 1);
  }

  bool prepare() noexcept {
    if (!s.work.take(s.groups.size()) || !index.resize(s.groups.size(), s.err)) return false;
    for (auto& i : index) i = none;
    for (const auto i : s.candidates) {
      if (!s.work.take()) return false;
      if (s.groups[i].required || s.groups[i].rejected || s.b.groups[i].count != 2) continue;
      for (const auto p : s.perfect) {
        if (!s.work.take()) return false;
        if (s.conflict(i, p))
          return fail(s.err, errc::invalid_graph, i, "unresolved site conflicts with established perfect site");
      }
      index[i] = 2 * variables.size();
      if (!s.push(variables, i)) return false;
    }
    if (!s.work.take(s.b.site_group.size()) || !ordered.reserve(variables.size(), s.err)) return false;
    for (size_t site = 0; site < s.b.site_group.size(); ++site) {
      const auto i = s.representative(site + 1);
      if (i != none && index[i] != none && !ordered.push(i, s.err)) return false;
    }
    words = (2 * variables.size() + 63) / 64;
    return true;
  }

  bool build(const buffer<joint_pair>& requests, const buffer<uint8_t>& rejected) noexcept {
    if (rejected.size() != requests.size())
      return fail(s.err, errc::invalid_graph, rejected.size(), "incomplete pair decisions");
    if (!prepare()) return false;
    const auto literals = 2 * variables.size();
    uint64_t cells{};
    if (!checked_mul(literals, words, cells) || cells > SIZE_MAX)
      return fail(s.err, errc::overflow, literals, "pair implication table overflows");
    if (!s.work.take(cells) || !graph.resize(size_t(cells), s.err)) return false;
    for (size_t i = 0; i < variables.size(); ++i) {
      if (!s.work.take(i + 1)) return false;
      set(2 * i, 2 * i);
      set(2 * i + 1, 2 * i + 1);
      for (size_t j = 0; j < i; ++j)
        if (s.conflict(variables[i], variables[j])) forbid(2 * i, 2 * j);
    }
    for (size_t i = 0; i < requests.size(); ++i) {
      if (!s.work.take(4)) return false;
      const auto a = s.representative(requests[i].first), b = s.representative(requests[i].second);
      if (a == none || b == none || a == b || index[a] == none || index[b] == none || rejected[i] > 15)
        return fail(s.err, errc::invalid_graph, i, "invalid pair implication");
      for (unsigned j = 0; j < 4; ++j)
        if (rejected[i] & (1u << j)) forbid(index[a] + j / 2, index[b] + j % 2);
    }
    // Transitive closure includes the literal itself. Keep this table
    // immutable across all tests, including any successful deductions.
    for (size_t k = 0; k < literals; ++k) {
      if (!s.work.take(literals)) return false;
      for (size_t i = 0; i < literals; ++i) {
        if (!reaches(i, k)) continue;
        if (!s.work.take(words)) return false;
        for (size_t w = 0; w < words; ++w)
          graph[i * words + w] |= graph[k * words + w];
      }
    }
    return true;
  }

  bool labels(size_t literal, unsigned paid) noexcept {
    if (!s.work.take(ordered.size()) || !s.sink.write("\t")) return false;
    bool first = true;
    for (const auto i : ordered) {
      if (!reaches(literal, index[i] + paid)) continue;
      if ((!first && !s.sink.write(",")) || !write_uint(s.sink, s.b.groups[i].site)) return false;
      first = false;
    }
    return !first || s.sink.write("-");
  }

  bool test(size_t i, unsigned paid, bool& closed) noexcept {
    const bool leaf = i == none;
    const auto before = leaf ? s.start : s.work.used;
    const auto first_extra = s.perfect.size();
    const auto literal = leaf ? 0 : index[i] + paid;
    size_t implied{}, contradiction = none;
    if (!s.work.take(ordered.size())) return false;
    for (const auto j : ordered) {
      auto& g = s.groups[j];
      g.required = reaches(literal, index[j]);
      g.rejected = reaches(literal, index[j] + 1);
      implied += unsigned(g.required) + unsigned(g.rejected);
      if (g.required && g.rejected && contradiction == none) contradiction = j;
      if (g.required && !s.push(s.perfect, j)) return false;
    }
    if (s.hierarchy.size()) {
      if (!s.work.take(s.groups.size())) return false;
      for (size_t j = 0; j < s.groups.size(); ++j)
        if (s.groups[j].required && s.hierarchy[j] && contradiction == none) contradiction = j;
    }
    uint64_t base{}, direct{}, den{};
    repack_result result{s.memory};
    size_t impossible = none;
    if (receipt && contradiction != none)
      return fail(s.err, errc::invalid_graph, contradiction, "contradictory transfer premises");
    if (contradiction == none && (leaf || implied > 1)) {
      // Reprice the entire implied set, including every copy of each
      // forced omission. The packed bound replaces prior branch prices.
      den = s.price.base.denominator;
      if (!s.shift(none, base, direct) || !s.condition(none, impossible, none, first_extra)) return false;
      if (receipt) {
        if (impossible != none)
          return fail(s.err, errc::invalid_graph, impossible, "empty transfer constraint");
        receipt->base = base;
        receipt->direct = direct;
        receipt->direct_den = den;
        if (receipt->proposal && !s.propose(*receipt)) return false;
        return check_transfer(*receipt, s.rows, s.source, s.floors, s.b, s.ceiling,
                              s.memory, s.work, s.err);
      }
      if (impossible == none) {
        if (s.variants) {
          if (!s.best_packing(base, direct, result)) return false;
        } else if (!repack_rows(s.rows, s.floors.data(), s.floors.size(), base, s.memory, s.work, result, s.err))
          return false;
      }
    }
    if (s.wide && contradiction == none && impossible == none) {
      const bool packed = __uint128_t(result.numerator) * den > __uint128_t(direct) * result.denominator;
      s.wide->numerator = packed ? result.numerator : direct;
      s.wide->denominator = packed ? result.denominator : den;
    }
    if (!s.perfect.resize(first_extra, s.err) || !s.work.take(ordered.size())) return false;
    for (const auto j : ordered) s.groups[j].required = s.groups[j].rejected = false;
    closed = contradiction != none || impossible != none || direct > __uint128_t(s.ceiling) * den ||
             result.numerator > __uint128_t(s.ceiling) * result.denominator;
    if (!s.sink.write(leaf ? "partition" : paid ? "positive" : "perfect") ||
        (!leaf && !s.field(s.b.groups[i].site)) ||
        !s.field(s.ceiling) || !labels(literal, 0) || !labels(literal, 1) || !s.field(base) ||
        !s.field(direct) || !s.field(den) || !s.field(result.numerator) || !s.field(result.denominator) ||
        !s.field(closed) || !s.field(s.work.used - before)) return false;
    if (contradiction != none) {
      const auto site = s.b.groups[contradiction].site;
      return s.sink.write("\t!") && write_uint(s.sink, site) && s.sink.write("+") &&
             write_uint(s.sink, site) && s.sink.write("\n");
    }
    if (!leaf && implied == 1) return s.sink.write("\t-\n");
    return s.encode(result, impossible);
  }

  // Treat the cell as one row of fixed literals. A binary support is the
  // side away from the UA. Its clade is impossible if it crosses any
  // required clade, including one introduced by a different branch.
  bool partition_row(symbolic_masks required, symbolic_masks forbidden, bool& closed) noexcept {
    if (!prepare() || !s.work.take(words) || !graph.resize(words, s.err)) return false;
    const auto width = (s.b.leaves - 1) / 64 + 1;
    if ((required.count && !required.data) || (forbidden.count && !forbidden.data) ||
        required.count > SIZE_MAX / width || forbidden.count > SIZE_MAX / width)
      return fail(s.err, errc::invalid_graph, width, "invalid partition masks");
    for (const auto i : variables) {
      if (!s.work.take()) return false;
      const auto* states = s.b.groups[i].states;
      const auto ua = uint64_t{1} << (s.b.leaves % 64);
      const auto* mask = states + ((states[s.b.leaves / 64] & ua) ? s.b.state_words : 0);
      for (unsigned negative = 0; negative < 2; ++negative) {
        const auto rows = negative ? forbidden : required;
        for (size_t j = 0; j < rows.count; ++j) {
          if (!s.work.take(width)) return false;
          const auto* row = rows.data + width * j;
          uint64_t common{}, left{}, right{};
          for (size_t k = 0; k < width; ++k) {
            common |= mask[k] & row[k];
            left |= mask[k] & ~row[k];
            right |= row[k] & ~mask[k];
          }
          if (!left && !right) set(0, index[i] + negative);
          if (!negative && common && left && right) set(0, index[i] + 1);
        }
      }
    }
    return test(none, 0, closed);
  }

  bool run(buffer<uint64_t>& required, buffer<uint64_t>& forbidden) noexcept {
    if (!s.sink.write("record\tsite\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n"
                      "\tpacked_d\trejected\twork\tpacking\n")) return false;
    required.clear();
    forbidden.clear();
    for (const auto i : variables) {
      bool pay{}, force{};
      if (!test(i, 0, pay) || !test(i, 1, force)) return false;
      if (pay && !s.push(forbidden, s.b.groups[i].site)) return false;
      if (force && !s.push(required, s.b.groups[i].site)) return false;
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
           buffer<uint64_t>* forbidden_sites, joint_state* state, ogi::string_view replay) noexcept {
  if (!sink || !price.repack || !price.base.denominator || price.residual.size() != input.sites ||
      !price.rows.ready || price.rows.sites != input.sites || plan.floors.size() != input.sites ||
      plan.regions.empty() || input.leaves < 2)
    return fail(err, errc::invalid_graph, 0, "missing or incompatible joint target premises");
  search trial{ceiling, plan, price, memory, work, sink, err};
  trial.prior.rest = replay;
  if (!trial.prepare(input, true)) return false;
  if (!trial.propagate(perfect_sites, forbidden_sites, state) || !trial.prior.rest.empty()) {
    if (replay.data() && err.code == errc::none && work.stop == topology_bound_stop::none)
      return fail(err, errc::malformed, trial.round, "invalid joint proof replay");
    return false;
  }
  return work.take(0) && (!replay.data() || sink.write(replay)) && sink.flush();
}

bool probe_pairs(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                 const plan_prices& price, const joint_state& state, const buffer<joint_pair>& requests,
                 memory_budget& memory, topology_bound_meter& work, ogi::io::byte_sink sink,
                 buffer<uint8_t>& rejected, error& err) noexcept {
  if (!sink || !price.repack || !price.base.denominator || price.residual.size() != input.sites ||
      !price.rows.ready || price.rows.sites != input.sites || plan.floors.size() != input.sites ||
      plan.regions.empty() || input.leaves < 2)
    return fail(err, errc::invalid_graph, 0, "missing or incompatible pair probe premises");
  search trial{ceiling, plan, price, memory, work, sink, err};
  return trial.prepare(input, true) && trial.install(state) && trial.sweep(requests, rejected) &&
         work.take(0) && sink.flush();
}

bool probe_closure(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                   const plan_prices& price, const joint_state& state, const buffer<joint_pair>& requests,
                   const buffer<uint8_t>& rejected, memory_budget& memory, topology_bound_meter& work,
                   ogi::io::byte_sink sink, buffer<uint64_t>& required, buffer<uint64_t>& forbidden,
                   error& err) noexcept {
  if (!sink || !price.repack || !price.base.denominator || price.residual.size() != input.sites ||
      !price.rows.ready || price.rows.sites != input.sites || plan.floors.size() != input.sites ||
      plan.regions.empty() || input.leaves < 2)
    return fail(err, errc::invalid_graph, 0, "missing or incompatible closure premises");
  search trial{ceiling, plan, price, memory, work, sink, err};
  implications graph{trial};
  return trial.prepare(input, true) && trial.install(state) && graph.build(requests, rejected) &&
         graph.run(required, forbidden) && work.take(0) && sink.flush();
}

bool price_partition(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                     const plan_prices& price, const joint_state& state, symbolic_masks required,
                     symbolic_masks forbidden, memory_budget& memory, topology_bound_meter& work,
                     ogi::io::byte_sink sink, bool& rejected, error& err) noexcept {
  if (!sink || !price.repack || !price.base.denominator || price.residual.size() != input.sites ||
      !price.rows.ready || price.rows.sites != input.sites || plan.floors.size() != input.sites ||
      plan.regions.empty() || input.leaves < 2)
    return fail(err, errc::invalid_graph, 0, "missing or incompatible partition premises");
  search trial{ceiling, plan, price, memory, work, sink, err};
  implications graph{trial};
  return trial.prepare(input, true) && trial.install(state) && graph.partition_row(required, forbidden, rejected) &&
         work.take(0);
}

bool price_hierarchy(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                     const plan_prices& price, const joint_state& state, symbolic_masks required,
                     symbolic_masks forbidden, memory_budget& memory, topology_bound_meter& work,
                     ogi::io::byte_sink sink, bool& rejected, error& err) noexcept {
  if (!sink || !price.repack || !price.base.denominator || price.residual.size() != input.sites ||
      !price.rows.ready || price.rows.sites != input.sites || plan.floors.size() != input.sites ||
      plan.regions.empty() || input.leaves < 2)
    return fail(err, errc::invalid_graph, 0, "missing or incompatible partition premises");
  search trial{ceiling, plan, price, memory, work, sink, err};
  implications graph{trial};
  hierarchy_cost cell{trial};
  return trial.prepare(input, true) && trial.install(state) && cell.prepare(required, forbidden) &&
         cell.compute() && graph.partition_row(required, forbidden, rejected) && work.take(0);
}

bool price_wide(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                const plan_prices& price, const joint_state& state, symbolic_masks required,
                symbolic_masks forbidden, memory_budget& memory, topology_bound_meter& work,
                ogi::io::byte_sink sink, bool& rejected, error& err, wide_stats* stats,
                bool pooled, bool triangles) noexcept {
  if (!sink || !price.repack || !price.base.denominator || price.residual.size() != input.sites ||
      !price.rows.ready || price.rows.sites != input.sites || plan.floors.size() != input.sites ||
      plan.regions.empty() || input.leaves < 2)
    return fail(err, errc::invalid_graph, 0, "missing or incompatible partition premises");
  search trial{ceiling, plan, price, memory, work, sink, err};
  wide_stats local{};
  trial.wide = stats ? stats : &local;
  *trial.wide = {};
  trial.pooled = pooled;
  trial.triangles = triangles;
  implications graph{trial};
  hierarchy_cost cell{trial};
  return trial.prepare(input, true) && trial.install(state) && cell.prepare(required, forbidden) &&
         cell.compute() && graph.partition_row(required, forbidden, rejected) && work.take(0);
}

bool price_best(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                const plan_prices& price, const joint_state& state, symbolic_masks required,
                symbolic_masks forbidden, memory_budget& memory, topology_bound_meter& work,
                ogi::io::byte_sink sink, bool& rejected, error& err, best_stats& stats) noexcept {
  if (!sink || !price.repack || !price.base.denominator || price.residual.size() != input.sites ||
      !price.rows.ready || price.rows.sites != input.sites || plan.floors.size() != input.sites ||
      plan.regions.empty() || input.leaves < 2)
    return fail(err, errc::invalid_graph, 0, "missing or incompatible partition premises");
  search trial{ceiling, plan, price, memory, work, sink, err};
  wide_stats local{};
  trial.wide = &local;
  stats = {};
  trial.variants = &stats;
  trial.triangles = true;
  implications graph{trial};
  hierarchy_cost cell{trial};
  return trial.prepare(input, true) && trial.install(state) && cell.prepare(required, forbidden) &&
         cell.compute() && graph.partition_row(required, forbidden, rejected) && work.take(0);
}

bool price_transfer(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                    const plan_prices& price, const joint_state& state, symbolic_masks required,
                    symbolic_masks forbidden, memory_budget& memory, topology_bound_meter& work,
                    transfer_receipt& receipt, error& err) noexcept {
  if (!price.repack || !price.base.denominator || price.residual.size() != input.sites ||
      !price.rows.ready || price.rows.sites != input.sites || plan.floors.size() != input.sites ||
      plan.regions.empty() || input.leaves < 2)
    return fail(err, errc::invalid_graph, 0, "missing transfer premises");
  search trial{ceiling, plan, price, memory, work, {}, err};
  wide_stats local{};
  trial.wide = &local;
  trial.triangles = true;
  // Keep the original integer rows. Capacities are checked after grouping
  // the equal site partitions instead of averaging the integer coefficients.
  implications graph{trial, &receipt};
  hierarchy_cost cell{trial};
  bool unused{};
  return trial.prepare(input, true) && trial.install(state) && cell.prepare(required, forbidden) &&
         cell.compute() && graph.partition_row(required, forbidden, unused) && work.take(0);
}

}  // namespace matsen::family
