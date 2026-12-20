#include "topology_family_plan.hpp"

#include "topology_certify_conflict.hpp"
#include "topology_family_dual.hpp"
#include "topology_family_slack.hpp"

#include <ogi/parse_decimal_u64.hpp>

namespace matsen::family {
namespace {

using topology_certify_detail::conflict_basis;
constexpr size_t none = __SIZE_MAX__;
uint64_t bit(size_t j) noexcept { return uint64_t{1} << (j % 64); }
size_t first(uint64_t word) noexcept { return unsigned(__builtin_ctzll(word)); }
uint64_t smaller(uint64_t a, uint64_t b) noexcept { return a < b ? a : b; }

struct pattern {
  size_t ref{}, component{};
  uint64_t size{}, active{}, excess{};
  bool informative{};
  plan_region proof{};
};

struct region {
  size_t group{}, child{none}, sibling{none};
  uint64_t arity{}, cost[4]{};
};

struct unit {
  size_t tip{}, group{};
  bool exterior{};
  unsigned state{};
};

struct component {
  size_t begin{}, end{};
  uint64_t lower{};
};

// Read just the canonical array emitted by write_repacking. The caller
// checks the complete report against the regenerated one. Keep one site
// in lookahead so a record can only be used in normal candidate order.
struct saved_packings {
  ogi::string_view text;
  topology_bound_meter& work;
  error& err;
  size_t pos{};
  uint64_t site{};

  bool invalid() noexcept {
    return fail(err, errc::malformed, pos, "invalid saved omission packing");
  }
  bool take(ogi::string_view token) noexcept {
    if (!text.substr(pos).starts_with(token)) return false;
    pos += token.size();
    return true;
  }
  bool number(uint64_t& value) noexcept {
    const auto start = pos;
    while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') ++pos;
    const auto digits = text.substr(start, pos - start);
    return !(digits.size() > 1 && digits[0] == '0') && ogi::parse_decimal_u64(digits, value);
  }
  bool next(bool initial) noexcept {
    if (take("]")) {
      site = 0;
      return (pos < text.size() && (text[pos] == ',' || text[pos] == '}')) || invalid();
    }
    return ((initial || take(",")) && take("{\"site\":") && number(site) && site) || invalid();
  }
  bool open() noexcept {
    // Charge both the unique-field scan and parsing before touching bytes.
    if (!work.take(text.size()) || !work.take(text.size())) return false;
    constexpr ogi::string_view key{"\"repacking\":"};
    const auto at = text.find(key);
    if (at == text.npos || !at || (text[at - 1] != ',' && text[at - 1] != '{')) return invalid();
    pos = at + key.size();
    if (text.substr(pos).contains(key) || !take("[")) return invalid();
    return next(true);
  }
  bool read(size_t round, size_t rows, repack_result& fit) noexcept {
    uint64_t saved_round{};
    // Pivots describe the original run. Check the producer's limit but
    // never use this diagnostic in the proof or in the work ledger.
    if (!take(",\"round\":") || !number(saved_round) || saved_round != round ||
        !take(",\"numerator\":") || !number(fit.numerator) ||
        !take(",\"denominator\":") || !number(fit.denominator) || !fit.denominator ||
        !take(",\"pivots\":") || !number(fit.pivots) || fit.pivots > 4096 ||
        !take(",\"terms\":[")) return invalid();
    while (!take("]")) {
      uint64_t row{}, mass{};
      if ((!fit.terms.empty() && !take(",")) || !take("[") || !number(row) || row >= rows ||
          !take(",") || !number(mass) || !take("]") || fit.terms.size() == rows) return invalid();
      if (!work.take() || (fit.terms.size() == fit.terms.capacity() && !work.take(fit.terms.size())) ||
          !fit.terms.push({size_t(row), mass}, err)) return false;
    }
    if (!take("}")) return invalid();
    return next(false);
  }
};

struct planner {
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  hierarchy_plan& out;
  uint64_t upper;
  conflict_basis b{memory};
  buffer<pattern> p{memory, true};
  buffer<region> tree{memory, true};
  buffer<uint64_t> full{memory, true}, direct{memory, true}, weights{memory, true};
  buffer<size_t> vertices{memory, true};
  buffer<component> comps{memory, true};
  buffer<unit> units{memory, true};
  buffer<uint64_t> losses{memory, true};
  size_t words{};

  const uint64_t* state(size_t i, unsigned k) const noexcept { return b.groups[i].states + k * words; }
  // Internal masks include a UA tip at rank leaves, outside all proper clades.
  const uint64_t* side(size_t i) const noexcept { return i == none ? full.data() : state(i, 1 - p[i].ref); }
  bool subset(const uint64_t* a, const uint64_t* c) const noexcept {
    for (size_t w = 0; w < words; ++w)
      if (a[w] & ~c[w]) return false;
    return true;
  }
  bool prepare(topology_bound_input input) noexcept {
    if (input.leaves < 2 || input.leaves >= __SIZE_MAX__)
      return fail(err, errc::unsupported, input.leaves, "a hierarchy needs at least two named tips");
    if (!topology_certify_detail::build_conflicts(input, nullptr, b, memory, work, err)) return false;
    words = b.state_words;
    out.words = (b.leaves - 1) / 64 + 1;
    const auto n = b.groups.size();
    if (!work.take(words) || !full.resize(words, err) || !work.take(5 * n) || !p.resize(n, err) ||
        !weights.resize(n, err) || !vertices.reserve(n, err) || !comps.reserve(n, err) ||
        !tree.reserve(n + 1, err))
      return false;
    for (auto& row : full) row = UINT64_MAX;
    full[words - 1] >>= 63 - b.leaves % 64;
    for (size_t i = 0; i < n; ++i) {
      auto& x = p[i];
      unsigned repeated = 0;
      for (unsigned k = 0; k < b.groups[i].count; ++k) {
        if (!work.take(words)) return false;
        const auto* a = state(i, k);
        size_t count = 0;
        for (size_t w = 0; w < words; ++w) count += unsigned(__builtin_popcountll(a[w]));
        repeated += count > 1;
        if (a[b.leaves / 64] & bit(b.leaves))
          x.ref = k;
        else
          x.size += count;
      }
      // With at most one repeated state every tree attains the distinct-state floor.
      if (repeated < 2) {
        uint64_t amount{};
        if (!checked_mul(b.capacities[i], b.groups[i].count - 1, amount) ||
            !checked_add(out.constant, amount, out.constant))
          return fail(err, errc::overflow, i, "constant site charge overflows");
        continue;
      }
      x.informative = true;
      ++out.patterns;
      if (b.groups[i].count == 2) ++out.binary;
    }
    return true;
  }

  bool hierarchy(plan_round& round) noexcept {
    tree.clear();
    for (size_t i = 0; i < p.size(); ++i) {
      if (!work.take()) return false;
      if (!p[i].proof.site) continue;
      auto j = tree.size();
      if (!work.take(j) || !tree.push({i}, err)) return false;
      while (j && p[tree[j - 1].group].size > p[i].size) {
        tree[j] = tree[j - 1];
        --j;
      }
      tree[j] = {i};
    }
    if (!tree.push({none}, err)) return false;
    const auto n = tree.size();
    if (n > __SIZE_MAX__ / words) return fail(err, errc::overflow, n, "hierarchy size overflows");
    if (!work.take(n * words) || !direct.resize(n * words, err)) return false;
    for (size_t i = 0; i < n; ++i) {
      if (!work.take(words)) return false;
      const auto* a = side(tree[i].group);
      for (size_t w = 0; w < words; ++w) direct[i * words + w] = a[w];
    }
    for (size_t i = 0; i + 1 < n; ++i) {
      const auto* a = side(tree[i].group);
      for (size_t j = i + 1; j < n; ++j) {
        if (!work.take(words)) return false;
        if (!subset(a, side(tree[j].group))) continue;
        // Two crossing subtrees would remove one of the parent's tips twice.
        auto* rest = direct.data() + j * words;
        if (!subset(a, rest)) return fail(err, errc::invalid_graph, i, "crossing compulsory clades");
        for (size_t w = 0; w < words; ++w) rest[w] &= ~a[w];
        tree[i].sibling = tree[j].child;
        tree[j].child = i;
        ++tree[j].arity;
        break;
      }
    }
    for (size_t i = 0; i < n; ++i) {
      if (!work.take(words)) return false;
      auto& k = tree[i].arity;
      for (size_t w = 0; w < words; ++w) k += unsigned(__builtin_popcountll(direct[i * words + w]));
      if (i + 1 == n) --k;
      if (k < 2) return fail(err, errc::invalid_graph, i, "degenerate compulsory region");
      if (k > round.max_arity) round.max_arity = k;
    }
    return true;
  }

  // Include all direct tips in the region's palette. Each child may attach
  // anywhere in that palette. A connected skeleton spanning the palette
  // pays at least |palette|-1, separately from all child stems.
  bool floor(size_t i, uint64_t& value) noexcept {
    const unsigned colors = b.groups[i].count;
    for (size_t r = 0; r < tree.size(); ++r) {
      auto& node = tree[r];
      unsigned must = 0;
      for (unsigned k = 0; k < colors; ++k) {
        if (!work.take(words)) return false;
        for (size_t w = 0; w < words; ++w)
          if (direct[r * words + w] & state(i, k)[w]) {
            must |= 1u << k;
            break;
          }
        node.cost[k] = UINT64_MAX;
      }
      for (unsigned set = 1; set < (1u << colors); ++set) {
        if (!work.take()) return false;
        if ((set & must) != must) continue;
        uint64_t score = unsigned(__builtin_popcount(set)) - 1;
        for (auto c = node.child; c != none; c = tree[c].sibling) {
          if (!work.take(colors)) return false;
          uint64_t best = UINT64_MAX;
          for (unsigned k = 0; k < colors; ++k)
            if (set & (1u << k)) best = smaller(best, tree[c].cost[k]);
          if (!checked_add(score, best, score)) return fail(err, errc::overflow, i, "palette sum overflows");
        }
        for (unsigned k = 0; k < colors; ++k)
          if (set & (1u << k)) node.cost[k] = smaller(node.cost[k], score);
      }
    }
    value = tree[tree.size() - 1].cost[p[i].ref];
    return true;
  }

  // Each component is independent. A private fixed work slice bounds
  // exponential search. The native solver's weighted clique coloring
  // and edge debits are valid lower bounds even on a truncated search.
  bool price(const component& c, size_t omit, uint64_t& lower, bool& exact) noexcept {
    lower = 0;
    exact = true;
    if (c.end - c.begin <= 1) return true;
    if (!work.take(2 * (c.end - c.begin))) return false;
    for (size_t j = c.begin; j < c.end; ++j) {
      const auto v = vertices[j];
      weights[v] = v == omit ? 0 : p[v].active;
    }
    auto local = work;
    constexpr uint64_t slice = 5'000'000;
    if (local.limit - local.used > slice) local.limit = local.used + slice;
    topology_certify_detail::cover_result result{};
    const auto ok = topology_certify_detail::weighted_cover(b, weights.data(), memory, local, result, err);
    if (!work.take(local.used - work.used)) return false;
    if (!ok && (local.stop != topology_bound_stop::work_limit || local.limit == work.limit ||
                err.code != errc::none)) {
      work.stop = local.stop;
      return false;
    }
    for (size_t j = c.begin; j < c.end; ++j) weights[vertices[j]] = 0;
    lower = result.lower;
    exact = result.complete;
    return true;
  }

  bool bound(plan_round& round) noexcept {
    round.base = out.constant;
    for (size_t i = 0; i < p.size(); ++i) {
      if (!work.take()) return false;
      auto& x = p[i];
      if (!x.informative) continue;
      uint64_t minimum{}, fee{};
      if (!floor(i, minimum)) return false;
      if (!checked_mul(minimum, b.capacities[i], fee) || !checked_add(round.base, fee, round.base))
        return fail(err, errc::overflow, i, "hierarchy floor overflows");
      // A cycle in two partitions' state-incidence graph rules out
      // simultaneous distinct-state minima, including multistate sites.
      x.active = minimum == uint64_t(b.groups[i].count - 1) && !x.proof.site ? b.capacities[i] : 0;
      x.excess = minimum - (b.groups[i].count - 1);
      if (x.active) ++round.active;
      x.component = none;
    }
    vertices.clear();
    comps.clear();
    for (size_t i = 0; i < p.size(); ++i) {
      if (!work.take()) return false;
      if (!p[i].active || p[i].component != none) continue;
      component c{vertices.size()};
      if (!vertices.push(i, err)) return false;
      p[i].component = comps.size();
      for (size_t j = c.begin; j < vertices.size(); ++j) {
        if (!work.take(b.graph_words)) return false;
        for (size_t w = 0; w < b.graph_words; ++w) {
          for (auto bits = b.conflicts[vertices[j] * b.graph_words + w]; bits; bits &= bits - 1) {
            if (!work.take()) return false;
            const size_t v = 64 * w + first(bits);
            if (!p[v].active || p[v].component != none) continue;
            p[v].component = comps.size();
            if (!vertices.push(v, err)) return false;
          }
        }
      }
      c.end = vertices.size();
      bool exact{};
      if (!price(c, none, c.lower, exact) || !comps.push(c, err)) return false;
      if (exact)
        ++round.exact_components;
      else
        ++round.packed_components;
      round.cover += c.lower;  // Disjoint site capacities sum to at most input.sites.
    }
    if (round.base > upper || round.cover > upper - round.base)
      return fail(err, errc::invalid_graph, 0, "hierarchy floor exceeds the supplied witness");
    return true;
  }

  bool omit(plan_round& round) noexcept {
    const uint64_t bound = round.base + round.cover;
    // Test against the hierarchy on entry. If A is absent, its binary
    // patterns pay at least two changes each. Remove their group before
    // repricing the affected component to avoid double charging. Skipping
    // weights within the current slack is conservative for truncated covers.
    for (size_t i = 0; i < p.size(); ++i) {
      if (!work.take()) return false;
      auto& x = p[i];
      if (b.groups[i].count != 2 || x.active <= upper - bound) continue;
      const auto& c = comps[x.component];
      uint64_t residual{}, cost{};
      bool exact{};
      if (!price(c, i, residual, exact)) return false;
      if (!checked_add(bound - c.lower, residual, cost) || !checked_add(cost, x.active, cost))
        return fail(err, errc::overflow, i, "conditional omission floor overflows");
      if (cost <= upper) continue;
      x.proof = {b.groups[i].site, x.active, cost, out.rounds.size() + 1, x.size};
      ++round.added;
    }
    return true;
  }

  // The checked packing leaves slack both on the sites and on its rows.
  // For excess vector x >= L, each nonnegative row a*x >= b contributes
  // at least mass * max(0, a*L-b) in addition to the base objective.
  // A candidate omission raises L on every copy of its binary pattern.
  // Use one hierarchy for the entire round, and never add a conflict
  // cover or a separately rounded residue to this packing.
  bool reprice(const plan_prices& proof, plan_round& round) noexcept {
    const auto& base = proof.base;
    const auto n = b.site_group.size();
    if (!base.denominator || proof.residual.size() != n)
      return fail(err, errc::invalid_graph, n, "missing hierarchy site prices");
    buffer<uint64_t> floors{memory, true};
    if (!work.take(n) || !floors.resize(n, err)) return false;
    const auto price = [&](size_t omit, uint64_t& credit) noexcept {
      if (!work.take(n)) return false;
      __uint128_t residual{};
      for (size_t s = 0; s < n; ++s) {
        const auto g = b.site_group[s];
        const auto f = g >= p.size() ? 0 : g == omit ? 1 : p[g].excess;
        floors[s] = f;
        residual += __uint128_t(f) * proof.residual[s];
        if (residual > UINT64_MAX) return fail(err, errc::overflow, s, "hierarchy residual overflows");
      }
      uint64_t rows{};
      if (!slack_bound(proof.rows, floors.data(), n, work, rows, err)) return false;
      return checked_add(uint64_t(residual), rows, credit) ||
             fail(err, errc::overflow, omit, "hierarchy credit overflows");
    };
    if (!price(none, round.credit)) return false;
    const auto ceiling = __uint128_t(upper) * base.denominator;
    if (__uint128_t(base.numerator) + round.credit > ceiling)
      return fail(err, errc::invalid_graph, 0, "combined hierarchy price exceeds witness");
    for (size_t i = 0; i < p.size(); ++i) {
      if (!work.take()) return false;
      auto& x = p[i];
      if (!x.active || x.proof.site || b.groups[i].count != 2) continue;
      ++round.priced;
      uint64_t credit{};
      if (!price(i, credit)) return false;
      const auto total = __uint128_t(base.numerator) + credit;
      if (total <= ceiling) continue;
      const auto cost = (total + base.denominator - 1) / base.denominator;
      if (cost > UINT64_MAX) return fail(err, errc::overflow, i, "hierarchy omission overflows");
      x.proof = {b.groups[i].site, x.active, uint64_t(cost), out.rounds.size() + 1, x.size};
      x.proof.slack = true;
      ++round.added;
    }
    return true;
  }

  // Freeze the hierarchy for the whole pass. Each candidate gets a
  // separate packing over the residual row demands, checked in original
  // coordinates before we let it restrict the chart.
  bool repack(const plan_prices& price, plan_round& round) noexcept {
    const auto n = b.site_group.size();
    const bool reuse = !price.reuse.empty();
    saved_packings saved{price.reuse, work, err};
    if (reuse && !saved.open()) return false;
    buffer<uint64_t> floors{memory, true};
    if (!work.take(n) || !floors.resize(n, err)) return false;
    for (size_t i = 0; i < p.size(); ++i) {
      if (!work.take()) return false;
      auto& x = p[i];
      if (!x.active || x.proof.site || b.groups[i].count != 2) continue;
      ++round.attempted;
      if (reuse && saved.site != b.groups[i].site) continue;
      if (!work.take(n)) return false;
      for (size_t s = 0; s < n; ++s) {
        const auto g = b.site_group[s];
        floors[s] = g >= p.size() ? 0 : g == i ? 1 : p[g].excess;
      }
      uint64_t base{};
      if (!checked_add(round.base, x.active, base))
        return fail(err, errc::overflow, i, "shifted hierarchy base overflows");
      repack_result fit{memory};
      if (reuse) {
        if (!saved.read(out.rounds.size() + 1, price.rows.rows.size(), fit) ||
            !check_repack(price.rows, floors.data(), n, base, fit.terms.data(), fit.terms.size(),
                          fit.numerator, fit.denominator, memory, work, err)) return false;
      } else if (!repack_rows(price.rows, floors.data(), n, base, memory, work, fit, err)) {
        return false;
      }
      if (fit.numerator <= __uint128_t(upper) * fit.denominator) {
        if (reuse) return fail(err, errc::malformed, i, "saved packing does not exclude omission");
        continue;
      }
      const auto cost = fit.numerator / fit.denominator + (fit.numerator % fit.denominator != 0);
      x.proof = {b.groups[i].site, x.active, cost, out.rounds.size() + 1, x.size};
      x.proof.repacked = true;
      if (!work.take(fit.terms.size()) ||
          !out.proofs.push({x.proof.site, x.proof.round, fit.numerator, fit.denominator, fit.pivots,
                            out.terms.size(), fit.terms.size()}, err)) return false;
      for (auto v : fit.terms)
        if (!out.terms.push(v, err)) return false;
      ++round.repacked;
      ++round.added;
    }
    return !saved.site || saved.invalid();
  }

  // Find the least containing region. Around that junction every forced
  // child, direct tip and (except at the root) the exterior is one unit.
  bool split_units(size_t i, size_t& inside) noexcept {
    const auto* a = side(i);
    size_t r = 0;
    for (;; ++r) {
      if (!work.take(words)) return false;
      if (subset(a, side(tree[r].group))) break;
    }
    units.clear();
    inside = 0;
    const auto add = [&](size_t tip, size_t group, bool exterior) noexcept {
      const auto j = units.size();
      if (j == units.capacity() && !work.take(j)) return false;
      if (!units.push({tip, group, exterior}, err)) return false;
      if (a[tip / 64] & bit(tip)) {
        const auto old = units[inside];
        units[inside++] = units[j];
        units[j] = old;
      }
      return true;
    };
    for (size_t c = tree[r].child; c != none; c = tree[c].sibling) {
      if (!work.take(words)) return false;
      const auto g = tree[c].group;
      const auto* mask = side(g);
      size_t w = 0;
      while (!mask[w]) ++w;
      const auto tip = 64 * w + first(mask[w]);
      bool overlap = false;
      for (w = 0; w < words; ++w) overlap |= (a[w] & mask[w]) != 0;
      if (overlap && !subset(mask, a)) return fail(err, errc::invalid_graph, i, "crossing exchange support");
      if (!add(tip, g, false)) return false;
    }
    if (tree[r].group != none && !add(b.leaves, tree[r].group, true)) return false;
    for (size_t w = 0; w < words; ++w) {
      if (!work.take()) return false;
      for (auto bits = direct[r * words + w]; bits; bits &= bits - 1)
        if (!work.take() || !add(64 * w + first(bits), none, false)) return false;
    }
    return true;
  }

  // Glue the restrictions to A + one B anchor and B + one A anchor
  // after removing the anchor stubs. In either restriction an old
  // labeling extends by copying the retained anchor to every unit on
  // its side. A nonconstant unit costs at most one extra on its stem.
  // Alternatively copy the most frequent fixed state and pay at most
  // one extra on the joining edge. All sites use the same two anchors.
  // In the unrooted picture the UA is an ordinary fixed observation, so
  // restriction works on either side. Orient back from the UA afterward.
  bool exchange(size_t i, plan_round& round) noexcept {
    size_t a{};
    if (!split_units(i, a)) return false;
    const size_t count[2]{a, units.size() - a};
    if (count[0] < 2 || count[1] < 2) return fail(err, errc::invalid_graph, i, "trivial exchange support");
    // Restrict only the menu of anchors, never the number of scored units.
    const size_t na = smaller(a, 64), nb = smaller(count[1], 64);
    if (!work.take(na * nb) || !losses.resize(na * nb, err)) return false;
    for (auto& v : losses) v = 0;
    auto& x = p[i];
    uint64_t best = 0;
    size_t chosen = 0;
    for (size_t j = 0; j < p.size(); ++j) {
      if (!work.take()) return false;
      if (!p[j].informative) continue;
      size_t hits[2][4]{}, high[2]{};
      for (size_t u = 0; u < units.size(); ++u) {
        auto& v = units[u];
        const unsigned s = u >= a;
        v.state = 4;
        for (unsigned k = 0; k < b.groups[j].count; ++k) {
          const auto* mask = state(j, k);
          if (!work.take()) return false;
          if (!(mask[v.tip / 64] & bit(v.tip))) continue;
          bool fixed = true;
          if (v.group != none) {
            if (!work.take(words)) return false;
            const auto* region_side = side(v.group);
            for (size_t w = 0; w < words; ++w) {
              const auto m = v.exterior ? full[w] & ~region_side[w] : region_side[w];
              if (m & ~mask[w]) {
                fixed = false;
                break;
              }
            }
          }
          if (fixed) {
            v.state = k;
            if (++hits[s][k] > high[s]) high[s] = hits[s][k];
          }
          break;
        }
      }
      if (high[0] == count[0] || high[1] == count[1]) continue;
      const auto harm = [&](size_t u, unsigned s) noexcept {
        const auto k = units[u].state;
        return smaller(count[s] - (k == 4 ? 1 : hits[s][k]), 1 + count[s] - high[s]);
      };
      best = x.active;
      for (size_t l = 0; l < na; ++l) {
        if (!work.take(nb)) return false;
        for (size_t h = 0; h < nb; ++h) {
          const auto idx = l * nb + h;
          auto& v = losses[idx];
          const auto cost = smaller(harm(l, 0), harm(a + h, 1));
          const auto weight = b.capacities[j];
          // Saturate at equality. Only strict net savings prove a clade.
          if (cost > (x.active - v) / weight)
            v = x.active;
          else
            v += cost * weight;
          if (v < best) {
            best = v;
            chosen = idx;
          }
        }
      }
      if (best >= x.active) return true;
    }
    x.proof = {b.groups[i].site,
               x.active,
               0,
               out.rounds.size() + 1,
               x.size,
               0,
               0,
               0,
               best,
               units[chosen / nb].tip,
               units[a + chosen % nb].tip};
    ++round.added;
    return true;
  }

  bool finish() noexcept {
    out.max_arity = out.rounds[out.rounds.size() - 1].max_arity;
    const auto n = tree.size();
    if (!work.take(n) || !out.regions.resize(n, err) || !work.take(n * out.words) ||
        !out.masks.resize(n * out.words, err))
      return false;
    for (size_t r = 0; r < n; ++r) {
      auto& region = out.regions[r];
      auto& node = tree[r];
      const auto* mask = side(node.group);
      if (node.group != none)
        region = p[node.group].proof;
      else
        region.tips = b.leaves;
      region.arity = node.arity;
      if (!work.take(out.words)) return false;
      for (size_t w = 0; w < out.words; ++w) out.masks[r * out.words + w] = mask[w];
      if (b.leaves % 64) out.masks[r * out.words + out.words - 1] &= bit(b.leaves) - 1;
      for (size_t i = 0; i < p.size(); ++i) {
        if (!work.take()) return false;
        if (!p[i].informative) continue;
        const auto* ref = state(i, p[i].ref);
        bool in = false, outside = false;
        if (!work.take(words)) return false;
        for (size_t w = 0; w < words; ++w) {
          const auto support = full[w] & ~ref[w];
          in |= (mask[w] & support) != 0;
          outside |= (~mask[w] & support) != 0;
        }
        if (!in) continue;
        if (outside) {
          bool fixed = false;
          for (unsigned k = 0; k < b.groups[i].count; ++k) {
            if (!work.take(words)) return false;
            if (subset(mask, state(i, k))) {
              fixed = true;
              break;
            }
          }
          if (fixed) continue;
          ++region.boundary;
        } else {
          bool retired = false;
          for (size_t c = node.child; c != none; c = tree[c].sibling) {
            if (!work.take(words)) return false;
            const auto* child = side(tree[c].group);
            bool contains = true;
            for (size_t w = 0; w < words; ++w)
              if ((full[w] & ~ref[w]) & ~child[w]) {
                contains = false;
                break;
              }
            if (contains) {
              retired = true;
              break;
            }
          }
          if (retired) continue;
        }
        ++region.local;
      }
      if (region.local > out.max_local) out.max_local = region.local;
      if (region.boundary > out.max_boundary) out.max_boundary = region.boundary;
    }
    return work.take(0);
  }

  bool run(topology_bound_input input, const buffer<uint64_t>* seed_sites, const plan_prices* prices) noexcept {
    if (prices && !prices->reuse.empty() && !prices->repack)
      return fail(err, errc::invalid_graph, 0, "saved omission packings require a repack pass");
    if (!work.take(0) || !prepare(input)) return false;
    if (seed_sites) {
      for (const auto site : *seed_sites) {
        if (!work.take()) return false;
        if (!site || site > input.sites)
          return fail(err, errc::invalid_graph, site, "invalid compulsory seed coordinate");
        const auto i = b.site_group[site - 1];
        if (i >= p.size() || b.groups[i].count != 2 || !p[i].informative || p[i].proof.site)
          return fail(err, errc::invalid_graph, site,
                      "compulsory seeds need distinct nontrivial binary supports");
        p[i].proof = {site, b.capacities[i], 0, 0, p[i].size};
      }
    }

    bool attempted = false;
    for (;;) {
      plan_round round{};
      if (!hierarchy(round) || !bound(round) || !omit(round)) return false;
      if (prices && !reprice(*prices, round)) return false;
      if (!round.added) {
        for (size_t i = 0; i < p.size(); ++i) {
          if (!work.take()) return false;
          if (p[i].active && b.groups[i].count == 2 && !exchange(i, round)) return false;
        }
      }
      if (!round.added && prices && prices->repack && !attempted) {
        if (!repack(*prices, round)) return false;
        attempted = true;
      }
      if (!work.take(out.rounds.size()) || !out.rounds.push(round, err)) return false;
      if (!round.added) {
        if (prices && prices->target) {
          if (!work.take(b.site_group.size()) || !out.floors.reserve(b.site_group.size(), err)) return false;
          for (auto g : b.site_group)
            if (!out.floors.push(g < p.size() ? p[g].excess : 0, err)) return false;
        }
        return finish();
      }
    }
  }
};
}  // namespace

bool plan_hierarchy(topology_bound_input input, uint64_t upper, memory_budget& memory,
                    topology_bound_meter& work, hierarchy_plan& out, error& err,
                    const buffer<uint64_t>* seed_sites, const plan_prices* prices) noexcept {
  hierarchy_plan result{memory};
  planner solve{memory, work, err, result, upper};
  if (!solve.run(input, seed_sites, prices)) return false;
  out = static_cast<hierarchy_plan&&>(result);
  return true;
}

}  // namespace matsen::family
