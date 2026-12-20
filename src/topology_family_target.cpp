#include "topology_family_target.hpp"

#include "topology_certify_conflict.hpp"
#include "topology_family_commands.hpp"
#include "topology_family_repack.hpp"

namespace matsen::family {
namespace {

using larch3::family_commands::write_uint;
constexpr size_t none = SIZE_MAX;

struct marker {
  bool required{}, tested{}, rejected{};
  uint64_t excess{};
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
  uint64_t tested{}, excluded{}, forbidden{}, start{work.used};

  bool conflict(size_t a, size_t c) const noexcept {
    return (b.conflicts[a * b.graph_words + c / 64] >> (c % 64)) & 1;
  }
  template <class T>
  bool push(buffer<T>& v, T value) noexcept {
    return (v.size() < v.capacity() || work.take(v.size())) && v.push(value, err);
  }

  bool prepare(topology_bound_input input) noexcept {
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
      if (repeated > 1) {
        groups[i].tested = true;
        if (!push(candidates, i)) return false;
      }
    }
    if (price.repack) {
      // Only pairs of initially unresolved partitions are used for cuts.
      for (const auto i : candidates) {
        if (!work.take(candidates.size())) return false;
        for (const auto j : candidates)
          if (j < i && conflict(i, j) && !push(pairs, edge{i, j})) return false;
      }
    }
    rows.sites = input.sites;
    rows.ready = true;
    return true;
  }

  // At least D-1 changes are needed over any tuple of characters
  // displaying D different rows, including the fixed reference. Charge
  // each edge where the tuple changes to one of its changing sites.
  // Subtracting distinct-state floors gives a bound on total excess.
  // When q is perfect its excess vanishes, leaving a one- or two-site
  // inequality. Also, incompatible i,j cannot both have zero excess.
  bool projection(size_t i, size_t j, size_t q, uint64_t& rhs) noexcept {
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

  bool shift(size_t q, uint64_t& base, uint64_t& direct) noexcept {
    for (size_t i = 0; i < groups.size(); ++i) {
      if (!work.take()) return false;
      auto& g = groups[i];
      g.excess = plan.floors[b.groups[i].site - 1];
      if (q == none) {
        if (g.rejected) g.excess = 1;
      } else if (conflict(q, i)) {
        uint64_t lower{};
        if (!projection(i, q, none, lower)) return false;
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
    for (const auto [i, j] : pairs) {
      if (!work.take()) return false;
      if (i == q || j == q) continue;
      uint64_t rhs{};
      if (!projection(i, j, q, rhs)) return false;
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

}  // namespace matsen::family
