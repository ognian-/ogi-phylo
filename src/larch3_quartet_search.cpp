#include "larch3_quartet.hpp"
#include "topology_certify_repack.hpp"

namespace matsen::larch3 {
namespace {

constexpr size_t shapes = 15;
constexpr size_t max_links = 105; // C(7,3) stars of three edges each
constexpr uint64_t denominator = 1000000;

struct edge {
  size_t left{}, right{}, i{}, j{};
  double pressure{};
};

struct search {
  const quartet_table& table;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  quartet_recipe& best;
  uint64_t lower;
  const size_t n{table.faces.size()}, k{table.blocks};
  hybrid_bank bank{memory};
  buffer<quartet_payment> pays{memory, true};
  buffer<edge> links{memory, true};
  size_t connected{};
  hybrid_repack lp{memory};
  buffer<double> raw{memory, true};

  size_t column(size_t q, size_t s) const noexcept { return k + shapes * q + s; }

  // A positive unit price on each claim asks how much credit a panel
  // guarantees against *all* its shapes. Shape columns have zero capacity.
  // Nonnegative claims suffice: a constant triple message can transfer
  // credit along any link without changing the component's total.
  bool prepare(bool all, size_t a, size_t b) noexcept {
    const auto max_pay = n * (all ? table.groups() : k + 1);
    bank.sites = k;
    bank.columns = k + n * shapes;
    if (!bank.coefficients.reserve(max_pay * 17 + n * shapes + max_links * 60, err) ||
        !bank.rows.reserve(max_pay + n + 6 * max_links, err) || !pays.reserve(max_pay, err) ||
        !links.reserve(max_links, err))
      return false;
    for (size_t q = 0; q < n; ++q) {
      if (!work.take(table.groups())) return false;
      for (size_t i = 0; i < k; ++i) {
        for (size_t j = i; j < k; ++j) {
          if (i != j && !all && (i != a || j != b)) continue;
          if (!work.take(2 * shapes + 3)) return false;
          const auto* p = table.prices.data() + table.index(q, i, j, 0);
          const auto* x = table.prices.data() + table.index(q, i, i, 0);
          const auto* y = table.prices.data() + table.index(q, j, j, 0);
          // Skip zero singletons and an exactly additive pair. Paying the
          // two singletons reproduces every shape at identical block cost.
          bool useful = false;
          for (size_t s = 0; s < shapes; ++s)
            if (i == j ? p[s] != 0 : p[s] != x[s] + y[s]) useful = true;
          if (!useful) continue;
          const auto first = bank.coefficients.size();
          if (!bank.coefficients.push({i, 1}, err) || (i != j && !bank.coefficients.push({j, 1}, err)))
            return false;
          for (size_t s = 0; s < shapes; ++s)
            if (p[s] && !bank.coefficients.push({column(q, s), -int64_t(p[s])}, err)) return false;
          if (!bank.rows.push({first, bank.coefficients.size() - first, 0}, err) ||
              !pays.push({q, i, j}, err))
            return false;
        }
      }
    }
    for (size_t q = 0; q < n; ++q) {
      if (!work.take(shapes + 1) || !bank.rows.push({bank.coefficients.size(), shapes, 1}, err)) return false;
      for (size_t s = 0; s < shapes; ++s)
        if (!bank.coefficients.push({column(q, s), 1}, err)) return false;
    }
    // A star per triple spans all pairwise messages on the triple.
    for (unsigned t = 0; t < (1u << table.tips); ++t) {
      if (__builtin_popcount(t) != 3) continue;
      if (!work.take(n)) return false;
      size_t first = n, i{};
      for (size_t q = 0; q < n; ++q) {
        const auto mask = table.faces[q].mask;
        if ((mask & t) != t) continue;
        const auto j = size_t(__builtin_ctz(mask ^ t));
        if (first == n) {
          first = q;
          i = j;
        } else if (!links.push({first, q, i, j}, err))
          return false;
      }
    }
    return true;
  }

  // Numerical column prices guide discovery only. Normalize the shape
  // masses even on an unfinished basis, backing off to uniform if empty.
  void distribution(size_t q, double* out) const noexcept {
    double sum{};
    for (size_t s = 0; s < shapes; ++s) sum += lp.dual[column(q, s)];
    for (size_t s = 0; s < shapes; ++s) out[s] = sum > 0 ? lp.dual[column(q, s)] / sum : 1.0 / shapes;
  }

  bool pair(bool pressure, size_t& a, size_t& b) noexcept {
    double high{};
    for (size_t i = 0; i < k; ++i) {
      for (size_t j = i + 1; j < k; ++j) {
        double score{};
        for (size_t q = 0; q < n; ++q) {
          if (!work.take((pressure ? 3 : 1) * shapes + 1)) return false;
          const auto* row = table.prices.data() + table.index(q, i, j, 0);
          double value{};
          if (pressure) {
            double mu[shapes];
            distribution(q, mu);
            for (size_t s = 0; s < shapes; ++s) value += row[s] * mu[s];
          } else {
            value = row[0];
            for (size_t s = 1; s < shapes; ++s)
              if (value > row[s]) value = row[s];
          }
          if (value > score) score = value;
        }
        if (pressure) score -= lp.dual[i] + lp.dual[j];
        if (a == b || score > high + 1e-8) {
          high = score;
          a = i;
          b = j;
        }
      }
    }
    return true;
  }

  bool expand(size_t target) noexcept {
    for (size_t h = connected; h < links.size(); ++h) {
      if (!work.take(6 * shapes + 3)) return false;
      auto& e = links[h];
      double left[shapes], right[shapes], delta[3]{};
      distribution(e.left, left);
      distribution(e.right, right);
      for (size_t s = 0; s < shapes; ++s) {
        delta[table.faces[e.left].restrict_to[e.i][s]] += left[s];
        delta[table.faces[e.right].restrict_to[e.j][s]] -= right[s];
      }
      e.pressure = 0;
      for (auto v : delta) e.pressure += __builtin_fabs(v);
    }
    // Add both signs of each coordinate. A positive signed message adds
    // to the left potential, so it has a negative LP coefficient there.
    while (connected < links.size() && connected < target) {
      if (!work.take(links.size() - connected + 12 * shapes + 6)) return false;
      size_t choice = connected;
      for (size_t h = connected + 1; h < links.size(); ++h)
        if (links[h].pressure > links[choice].pressure + 1e-8) choice = h;
      const auto e = links[choice];
      links[choice] = links[connected];
      links[connected++] = e;
      for (size_t c = 0; c < 3; ++c) {
        for (int sign = 1; sign >= -1; sign -= 2) {
          const auto first = bank.coefficients.size();
          for (size_t s = 0; s < shapes; ++s) {
            if (table.faces[e.left].restrict_to[e.i][s] == c &&
                !bank.coefficients.push({column(e.left, s), -sign}, err))
              return false;
            if (table.faces[e.right].restrict_to[e.j][s] == c &&
                !bank.coefficients.push({column(e.right, s), sign}, err))
              return false;
          }
          if (!bank.rows.push({first, bank.coefficients.size() - first, 0}, err)) return false;
        }
      }
    }
    return true;
  }

  bool candidate() noexcept {
    // Use the unrounded masses. The generic signed packing repair may
    // otherwise clip a cycle of messages in a row-order-dependent way.
    quartet_recipe r{memory};
    r.denominator = denominator;
    uint64_t left[shape_panel::capacity]{};
    if (!work.take(raw.size() + k + pays.size() + 6 * connected) || !r.pay.reserve(pays.size(), err) ||
        !r.messages.reserve(3 * connected, err))
      return false;
    for (double x : raw)
      if (!(x >= 0 && x <= 1e9)) return fail(err, errc::overflow, 0, "quartet numerical mass out of range");
    for (size_t i = 0; i < k; ++i) left[i] = denominator;
    for (size_t h = 0; h < pays.size(); ++h) {
      auto p = pays[h];
      p.units = uint64_t(raw[h] * denominator + 0.5);
      if (p.units > left[p.a]) p.units = left[p.a];
      if (p.units > left[p.b]) p.units = left[p.b];
      if (!p.units) continue;
      left[p.a] -= p.units;
      if (p.a != p.b) left[p.b] -= p.units;
      if (!r.pay.push(p, err)) return false;
    }
    size_t cursor = pays.size() + n;
    for (size_t h = 0; h < connected; ++h) {
      const auto& e = links[h];
      for (size_t s = 0; s < 3; ++s) {
        const auto u = uint64_t(raw[cursor++] * denominator + 0.5);
        const auto v = uint64_t(raw[cursor++] * denominator + 0.5);
        if (u != v && !r.messages.push({e.left, e.right, s, u, v}, err)) return false;
      }
    }
    uint64_t value{};
    if (!check_quartets(table, r, memory, work, value, err)) return false;
    if (value > lower) {
      lower = value;
      best = static_cast<quartet_recipe&&>(r);
    }
    return true;
  }

  bool run(bool all, bool linked, size_t a, size_t b) noexcept {
    if (!prepare(all, a, b)) return false;
    for (;;) {
      if (!repack_hybrid(bank, memory, work, lp, err, {lp.selected.data(), lp.selected.size()}, 2048, &raw) ||
          !candidate())
        return false;
      // Seven tips induce 105 star edges and highly degenerate bases.
      // Take two batches of twelve, repricing disagreement between them.
      if (!linked || connected == links.size() || !lp.converged || (table.tips == 7 && connected >= 24))
        return true;
      const size_t next = table.tips == 7 ? connected + 12 : links.size();
      if (!expand(next)) return false;
    }
  }
};

} // namespace

bool search_quartets(const quartet_table& table, quartet_mode mode, memory_budget& memory,
                     topology_bound_meter& work, quartet_recipe& out, error& err) noexcept {
  out = quartet_recipe{memory};
  err = {};
  const auto n = table.faces.size();
  if (table.tips < 4 || table.tips > 7 || !n || n > 35 || !table.blocks ||
      table.blocks > shape_panel::capacity || table.prices.size() != n * table.groups() * shapes ||
      mode > quartet_mode::mixed)
    return fail(err, errc::malformed, 0, "invalid quartet search table or mode");
  bool seen[128]{};
  for (const auto& face : table.faces) {
    if (!work.take(7 * shapes)) return false;
    if ((face.mask >> table.tips) || __builtin_popcount(face.mask) != 4 || seen[face.mask])
      return fail(err, errc::malformed, face.mask, "invalid quartet face");
    seen[face.mask] = true;
    for (const auto& col : face.restrict_to)
      for (const auto x : col)
        if (x >= 3) return fail(err, errc::malformed, x, "invalid quartet restriction");
  }
  quartet_recipe best{memory};
  best.denominator = 1;
  size_t a{}, b{};
  uint64_t lower = table.base;
  if (mode == quartet_mode::pressure) {
    search first{table, memory, work, err, best, table.base};
    if (!first.run(false, true, 0, 0) || !first.pair(true, a, b)) return false;
    lower = first.lower;
  }
  search final{table, memory, work, err, best, lower};
  if (mode == quartet_mode::plain && !final.pair(false, a, b)) return false;
  if (!final.run(mode == quartet_mode::mixed || mode == quartet_mode::loose, mode != quartet_mode::loose, a,
                 b) ||
      !work.take(0))
    return false;
  out = static_cast<quartet_recipe&&>(best);
  return true;
}

} // namespace matsen::larch3
