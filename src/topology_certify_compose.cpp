#include "topology_certify_compose.hpp"
#include "topology_certify_growth.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {
struct group {
  size_t site[9]{}, n{}, debit{};
  double margin{};
  bool add(size_t s) noexcept {
    if (!s || n == 9) return false;
    size_t i{};
    while (i < n && site[i] < s) ++i;
    if (i < n && site[i] == s) return false;
    for (size_t j = n++; j > i; --j) site[j] = site[j - 1];
    site[i] = s;
    return true;
  }
};

struct composition {
  topology_bound_input input;
  const double* prices;
  const topology_weighted_bank& weights;
  const wide_recipe& rows;
  compose_limits limits;
  memory_budget& memory;
  topology_bound_meter& work;
  compose_report& report;
  error& err;
  uint64_t stream{};
  uint32_t generation{};
  buffer<size_t> classes{memory, true}, representative{memory, true}, pool{memory, true};
  buffer<uint8_t> floors{memory, true};
  buffer<uint32_t> words{memory, true}, stamp{memory, true};
  buffer<group> triples{memory, true}, sixes{memory, true}, best3{memory, true},
                best6{memory, true}, best9{memory, true};

  size_t draw(size_t n) noexcept {
    auto x = (stream += 0x9e3779b97f4a7c15ULL);
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return (x ^ (x >> 31)) % n;
  }

  double price(size_t s) const noexcept {
    return prices[s - 1] > 0 ? prices[s - 1] : 0;
  }

  bool prepare() noexcept {
    if (!canonical_projection_classes(input, memory, work, classes, err) ||
        !work.take(2 * input.sites + 1) || !representative.resize(input.sites + 1, err) ||
        !floors.resize(input.sites, err) || !pool.reserve(input.sites, err)) return false;
    for (size_t i = 0; i < input.sites; ++i) {
      if (!work.take()) return false;
      if (!__builtin_isfinite(prices[i])) return fail(err, errc::malformed, i, "invalid composition price");
      if (!classes[i]) continue;
      auto& best = representative[classes[i]];
      if (best && price(best) <= price(i + 1)) continue;
      const auto& c = input.columns[i];
      if (!work.take(c.size)) return false;
      size_t state[4]{};
      state[__builtin_ctz(c.reference_mask)] = input.leaves + 1 - c.size;
      for (size_t j = 0; j < c.size; ++j) ++state[__builtin_ctz(c.deviations[j].mask)];
      unsigned distinct{};
      size_t largest{};
      for (auto v : state) {
        distinct += v != 0;
        if (v > largest) largest = v;
      }
      // A column with only the singleton number of deviations outside
      // its largest class can never contribute positive marginal debit.
      if (input.leaves + 1 - largest < distinct) continue;
      floors[i] = uint8_t(distinct - 1);
      best = i + 1;
    }
    if (!work.take(representative.size())) return false;
    for (const auto i : representative)
      if (i && !pool.push(i, err)) return false;
    return true;
  }

  // Pack the product partition directly. Each allele is XOR-relabeled
  // with its own reference, so zero also represents the fixed UA. Never
  // add the two operand debits: those are not the joined cell count.
  bool census(group& a, bool refine = false) noexcept {
    if (!work.take(2 * a.n + words.size())) return false;
    size_t floor{};
    double cost{};
    for (size_t j = 0; j < a.n; ++j) {
      const auto s = a.site[j];
      floor += floors[s - 1];
      cost += price(s);
      const auto& c = input.columns[s - 1];
      if (!work.take(c.size)) return false;
      const unsigned ref = __builtin_ctz(c.reference_mask);
      for (size_t i = 0; i < c.size; ++i) {
        const auto [v, mask] = c.deviations[i];
        words[v] |= (unsigned(__builtin_ctz(mask)) ^ ref) << (2 * j);
      }
    }
    ++generation; // limited to at most one million checks
    size_t cells{};
    for (auto& word : words) {
      cells += stamp[word] != generation;
      stamp[word] = generation;
      word = 0;
    }
    a.debit = cells > floor ? cells - 1 - floor : 0;
    a.margin = double(cells - 1) - double(floor) - cost;
    if (a.margin < -1e-7) ++report.negative;
    if (refine) ++report.refined;
    else ++report.scanned;
    return true;
  }

  // Keep the best joint margin at each width, including a shoulder of
  // nonseparating candidates that a single replacement could repair.
  bool retain(const group& a) noexcept {
    auto& q = a.n == 3 ? best3 : a.n == 6 ? best6 : best9;
    if (q.size() == q.capacity() && q[q.size() - 1].margin >= a.margin) return true;
    if (!work.take(q.size() + 1)) return false;
    size_t i{};
    for (; i < q.size() && q[i].margin >= a.margin; ++i)
      if (q[i].margin == a.margin && !__builtin_memcmp(q[i].site, a.site, a.n * sizeof(size_t))) return true;
    if (q.size() < q.capacity() && !q.push({}, err)) return false;
    for (size_t k = q.size() - 1; k > i; --k) q[k] = q[k - 1];
    q[i] = a;
    return true;
  }

  // Both paid and dormant supports contribute candidate classes only.
  // Random rotations also allow triples to cross prior width boundaries.
  bool donor(size_t i) noexcept {
    if (!work.take()) return false;
    if (i >= rows.primitives.size()) return true;
    const auto& p = rows.primitives[i];
    uint64_t sites[topology_projected_block::capacity]{}, ignored{};
    size_t n{};
    if (p.kind == hybrid_kind::weight) {
      if (weights.basis.sites != input.sites || weights.basis.leaves != input.leaves)
        return fail(err, errc::malformed, i, "inconsistent composition domain");
      if (!projection_anchor(weights, p.index, sites, n, ignored, work, err)) return false;
    } else if (is_projection(p.kind) || p.kind == hybrid_kind::shape) {
      // On a partial terminal panel keep just the site IDs as seeds.
      // Its weights, ranks and lower floor have no role in the census.
      const auto skip = p.kind == hybrid_kind::shape ? p.index : 0;
      if (skip > p.count || p.first > rows.labels.size() ||
          p.count > rows.labels.size() - p.first)
        return fail(err, errc::malformed, i, "invalid composition donor");
      if (p.count - skip > topology_projected_block::capacity) return true;
      if (!work.take(p.count - skip)) return false;
      for (; n < p.count - skip; ++n) sites[n] = rows.labels[p.first + skip + n].block;
    }
    if (n < 3) return true;
    if (!work.take(2 * n)) return false;
    group a{};
    for (size_t j = 0; j < n && a.n < 6; ++j) {
      const auto k = j + draw(n - j);
      const auto s = sites[k];
      sites[k] = sites[j];
      if (!s || s > input.sites) return fail(err, errc::malformed, i, "invalid composition site");
      if (a.add(representative[classes[s - 1]]) && a.n == 3 && triples.size() < 4096 &&
          !triples.push(a, err)) return false;
    }
    return a.n != 6 || sixes.size() >= 4096 || sixes.push(a, err);
  }

  // Walk cyclically after the initial draw. Even the smallest admissible
  // pool has a distinct completion, with no rejection-sampling tail.
  bool append(group& a) noexcept {
    const auto start = draw(pool.size());
    for (size_t k = 0; k <= a.n; ++k) {
      if (!work.take(a.n + 1)) return false;
      if (a.add(pool[(start + k) % pool.size()])) return true;
    }
    return fail(err, errc::invalid_graph, a.n, "composition pool exhausted");
  }

  bool joins(uint64_t until) noexcept {
    if (!triples.reserve(4096, err) || !sixes.reserve(4096, err) || !best3.reserve(256, err) ||
        !work.take(rows.selection.size())) return false;
    for (const auto& s : rows.selection)
      if (s.weight.numerator && triples.size() < 2048 && !donor(s.row)) return false;
    if (!rows.primitives.empty()) {
      const auto start = draw(rows.primitives.size());
      for (size_t i = 0; i < rows.primitives.size() && i < 32768 && triples.size() < 4096; ++i)
        if (!donor((start + i) % rows.primitives.size())) return false;
    }
    // Fresh triples are independent of every loaded recipe. Retain the
    // best even if no triple covers its current shadow prices.
    for (size_t i = 0; i < until / 8; ++i) {
      group a{};
      while (a.n < 3)
        if (!append(a)) return false;
      if (!census(a) || !retain(a)) return false;
    }
    report.triples = triples.size() + best3.size();
    report.sixes = sixes.size();
    while (report.scanned < until) {
      if (!work.take(18)) return false;
      const bool nine = pool.size() >= 9 && !best6.empty() && (report.scanned & 1);
      group a{};
      if (nine) {
        const auto& q = !sixes.empty() && draw(2) ? sixes : best6;
        a = q[draw(q.size())];
      }
      const size_t width = nine ? 9 : 6;
      while (a.n < width) {
        const auto& q = !triples.empty() && (best3.empty() || draw(2)) ? triples : best3;
        const auto target = a.n + 3;
        if (!q.empty()) {
          const auto& b = q[draw(q.size())];
          for (size_t j = 0; j < 3; ++j) a.add(b.site[j]);
        }
        // Weakly overlapping groups get distinct replacements. Neither
        // operand is required to have positive margin before joining.
        while (a.n < target)
          if (!append(a)) return false;
      }
      if (!census(a) || !retain(a)) return false;
    }
    return true;
  }

  bool singles(uint64_t until) noexcept {
    while (report.scanned < until) {
      group a{};
      if (!append(a)) return false;
      const size_t width = pool.size() >= 9 && draw(2) ? 9 : 6;
      while (a.n < width && report.scanned < until) {
        group best{};
        const auto share = (until - report.scanned) / (width - a.n);
        const auto trials = !share ? 1 : share < 16 ? share : 16;
        for (unsigned j = 0; j < trials; ++j) {
          auto next = a;
          if (!append(next) || !census(next)) return false;
          if (!j || next.margin > best.margin) best = next;
        }
        a = best;
      }
      if (a.n == width && !retain(a)) return false;
    }
    return true;
  }

  bool refine(uint64_t total) noexcept {
    while (report.scanned + report.refined < total && (!best6.empty() || !best9.empty())) {
      const auto& q = !best9.empty() && (best6.empty() || draw(2)) ? best9 : best6;
      auto a = q[draw(q.size())];
      const auto offset = draw(a.n);
      for (size_t j = 0; j < a.n && report.scanned + report.refined < total; ++j) {
        if (!work.take(a.n)) return false;
        group base{};
        for (size_t k = 0; k < a.n; ++k)
          if (k != (offset + j) % a.n) base.add(a.site[k]);
        for (size_t k = 0; k < 24 && report.scanned + report.refined < total; ++k) {
          auto b = base;
          if (!append(b) || !census(b, true)) return false;
          if (b.margin > a.margin) a = b;
        }
        if (!retain(a)) return false;
      }
    }
    return true;
  }

  bool run(wide_recipe& out) noexcept {
    if (!prepare()) return false;
    if (pool.size() < 6) return true;
    const auto slots = limits.keep;
    if (!work.take(input.leaves + 1) || !words.resize(input.leaves + 1, err) ||
        !work.take(1u << 18) || !stamp.resize(1u << 18, err) ||
        !best6.reserve(slots, err) || !best9.reserve(slots, err)) return false;
    const auto until = limits.checks - limits.checks / 2;
    if (!(limits.mode == compose_mode::unions ? joins(until) : singles(until))) return false;
    // At tiny control budgets there may be no complete anchor to swap.
    // Consume those checks on sitewise growth too, preserving the cap.
    if (!(best6.empty() && best9.empty() ? singles(limits.checks) : refine(limits.checks))) return false;
    wide_recipe result{memory};
    if (!result.primitives.reserve(limits.keep, err) || !result.labels.reserve(limits.keep * 9, err)) return false;
    for (size_t i = 0; i < slots && report.offered < limits.keep; ++i) {
      if (!work.take()) return false;
      for (unsigned side = 0; side < 2 && report.offered < limits.keep; ++side) {
        const auto& q = side ? best9 : best6;
        if (i >= q.size() || q[i].margin <= 1e-7) continue;
        const auto& a = q[i];
        if (!work.take(a.n + 1) ||
            !result.primitives.push({hybrid_kind::diversity, a.debit, result.labels.size(), a.n}, err)) return false;
        for (size_t j = 0; j < a.n; ++j)
          if (!result.labels.push({a.site[j], 1}, err)) return false;
        ++report.offered;
      }
    }
    if (!work.take(0)) return false;
    out = static_cast<wide_recipe&&>(result);
    return true;
  }
};
} // namespace

bool compose_growth(topology_bound_input input, const double* prices, size_t columns,
                    const topology_weighted_bank& weights, const wide_recipe& rows, uint64_t pass,
                    compose_limits limits, memory_budget& memory, topology_bound_meter& work,
                    wide_recipe& out, compose_report& report, error& err) noexcept {
  report = {};
  if (!input.sites || input.sites >= SIZE_MAX / 2 || !input.leaves || input.leaves >= SIZE_MAX ||
      !prices || columns < input.sites || !limits.checks || limits.checks > 1000000 ||
      !limits.keep || limits.keep > 1024 || !out.primitives.empty() || !out.labels.empty() ||
      !out.cuts.empty() || !out.inputs.empty() || !out.selection.empty() || &rows == &out ||
      (limits.mode != compose_mode::unions && limits.mode != compose_mode::single_anchor))
    return fail(err, errc::malformed, columns, "invalid composition parameters");
  return composition{input, prices, weights, rows, limits, memory, work, report, err,
                     limits.seed ^ (pass * 0x94d049bb133111ebULL)}.run(out);
}
} // namespace matsen::larch3::topology_receipt_detail
