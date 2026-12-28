#include "topology_certify_fixing.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

using integer = __int128_t;
struct reason {
  size_t row{SIZE_MAX}; // SIZE_MAX denotes the full dual
  bool reverse{};
};
struct change {
  size_t column{};
  uint64_t cut{};
  bool upper{};
  reason why{};
};
struct column {
  integer delta{};
  size_t head{};
  bool low{}, high{}; // endpoints needed during backward explanation
};
struct row {
  uint64_t mass{};
  bool queued{}, equality{};
};
struct link { size_t row{}, next{}; };

struct propagation {
  const hybrid_bank& bank;
  const buffer<hybrid_range>& box;
  uint64_t budget, denominator;
  const double* lp;
  memory_budget& memory;
  topology_bound_meter& work;
  buffer<hybrid_range>& ranges;
  fixing_path& path;
  fixing_report& stats;
  error& err;

  buffer<column> cols{memory, true};
  buffer<row> rows{memory, true};
  buffer<link> edges{memory, true};
  buffer<size_t> queue{memory, true};
  buffer<change> log{memory, true};
  uint64_t scale{};
  integer gap{};
  size_t violated{SIZE_MAX};
  bool contradiction{};
  reason last{};

  bool overflow() noexcept {
    return fail(err, errc::overflow, 0, "integer fixing arithmetic overflows");
  }

  bool initialize(topology_weight_slate_view root, const buffer<hybrid_multiplier>& terms) noexcept {
    if (!denominator || bank.columns != box.size() || bank.sites > bank.columns)
      return fail(err, errc::malformed, box.size(), "invalid fixing box");
    if (!work.take(box.size()) || !cols.resize(box.size(), err) ||
        !work.take(box.size()) || !ranges.resize(box.size(), err) ||
        !work.take(bank.rows.size()) || !rows.resize(bank.rows.size(), err)) return false;
    for (size_t j = 0; j < box.size(); ++j) {
      if (box[j].low > box[j].high || box[j].high > budget)
        return fail(err, errc::malformed, j, "invalid fixing interval");
      ranges[j] = box[j];
    }
    if (root.size) {
      hybrid_packing pack{memory};
      if (!check_hybrid_packing(bank, root, memory, work, pack, err)) return false;
      scale = pack.denominator;
      if (__builtin_mul_overflow(scale, budget, &gap) ||
          __builtin_add_overflow(gap, __uint128_t(bank.base) * scale, &gap) ||
          __builtin_sub_overflow(gap, pack.numerator, &gap)) return overflow();
      for (size_t j = 0; j < cols.size(); ++j) cols[j].delta = pack.prices[j];
      for (size_t i = 0; i < root.size; ++i) rows[root.data[i].row].mass = pack.prices[cols.size() + i];
    } else {
      scale = denominator;
      if (__builtin_mul_overflow(scale, budget, &gap)) return overflow();
      for (size_t j = 0; j < bank.sites; ++j) cols[j].delta = scale;
      for (const auto& t : terms) {
        if (!work.take()) return false;
        if (t.row >= rows.size() || !t.multiplier || rows[t.row].mass)
          return fail(err, errc::malformed, t.row, "invalid fixing multiplier");
        rows[t.row].mass = t.multiplier;
      }
    }
    if (!work.take(bank.coefficients.size()) || !edges.reserve(bank.coefficients.size(), err) ||
        !work.take(rows.size()) || !queue.reserve(rows.size(), err)) return false;
    for (size_t i = 0; i < rows.size(); ++i) {
      const auto& r = bank.rows[i];
      if (!r.count || !r.divisor || r.first > bank.coefficients.size() ||
          r.count > bank.coefficients.size() - r.first)
        return fail(err, errc::malformed, i, "invalid fixing inequality");
      if (!work.take(r.count)) return false;
      const auto mass = root.size ? 0 : rows[i].mass;
      if (__builtin_sub_overflow(gap, __uint128_t(mass) * r.rhs, &gap)) return overflow();
      for (size_t k = r.first; k < r.first + r.count; ++k) {
        const auto a = bank.coefficients[k];
        if (a.column >= cols.size() || !a.value)
          return fail(err, errc::malformed, i, "invalid fixing coefficient");
        auto& c = cols[a.column];
        if (c.head && edges[c.head - 1].row == i)
          return fail(err, errc::malformed, i, "repeated fixing coefficient");
        if (!edges.push({i, c.head}, err)) return false;
        c.head = edges.size();
        if (__builtin_sub_overflow(c.delta, integer(mass) * a.value, &c.delta)) return overflow();
      }
      rows[i].queued = true;
      if (!queue.push(i, err)) return false;
    }
    if (!work.take(cols.size())) return false;
    for (size_t j = 0; j < cols.size(); ++j) {
      const auto d = cols[j].delta;
      integer cost{};
      if (__builtin_mul_overflow(d, d < 0 ? box[j].high : box[j].low, &cost) ||
          __builtin_sub_overflow(gap, cost, &gap)) return overflow();
    }
    return true;
  }

  // Track only actual bound changes. A row is on the stack at most once.
  bool tighten(size_t j, bool upper, integer distance, reason why) noexcept {
    auto& r = ranges[j];
    if (distance >= r.high - r.low) return true;
    const auto value = upper ? r.low + uint64_t(distance) : r.high - uint64_t(distance);
    (upper ? r.high : r.low) = value;
    if (lp && violated == SIZE_MAX) {
      const auto x = lp[j + (j >= bank.sites)];
      if (upper ? x > double(value) + 1e-7 : x + 1e-7 < double(value)) violated = log.size();
    }
    if ((log.size() == log.capacity() && !work.take(log.size())) ||
        !log.push({j, upper ? value : value - 1, upper, why}, err)) return false;
    if (why.row == SIZE_MAX) {
      ++(upper ? stats.positive : stats.negative);
      return true; // all rows are already scheduled
    }
    ++(why.reverse ? stats.reverse : stats.forward);
    for (auto k = cols[j].head; k; k = edges[k - 1].next) {
      if (!work.take()) return false;
      const auto i = edges[k - 1].row;
      if (!rows[i].queued && !queue.push(i, err)) return false;
      rows[i].queued = true;
    }
    return true;
  }

  // For a.z >= b, slack = max(a.z) - b. Moving a coordinate from its
  // maximizing endpoint by more than slack / |a_j| is impossible. The
  // opposite direction is available only for a dual-forced equality.
  bool propagate(size_t i, bool reverse) noexcept {
    const auto& r = bank.rows[i];
    integer slack = reverse ? integer(r.rhs) : -integer(r.rhs);
    if (!work.take(r.count)) return false;
    for (size_t k = r.first; k < r.first + r.count; ++k) {
      const auto a = bank.coefficients[k];
      const auto x = ranges[a.column];
      const auto v = reverse ? -integer(a.value) : integer(a.value);
      integer term{};
      if (__builtin_mul_overflow(v, v > 0 ? x.high : x.low, &term) ||
          __builtin_add_overflow(slack, term, &slack)) return overflow();
    }
    if (slack < 0) {
      contradiction = true;
      last = {i, reverse};
      return true;
    }
    if (!work.take(r.count)) return false;
    for (size_t k = r.first; k < r.first + r.count; ++k) {
      const auto a = bank.coefficients[k];
      const auto v = reverse ? -integer(a.value) : integer(a.value);
      if (!tighten(a.column, v < 0, slack / (v < 0 ? -v : v), {i, reverse})) return false;
    }
    return true;
  }

  bool run(const topology_bound_input* input, bool root) noexcept {
    ++stats.nodes;
    if (gap < 0) { contradiction = true; return true; }
    if (root) ++stats.roots;
    if (!work.take(cols.size())) return false;
    for (size_t j = 0; j < cols.size(); ++j) {
      const auto d = cols[j].delta;
      if (!d) continue;
      integer price = d;
      if (d < 0 && __builtin_sub_overflow(0, d, &price)) return overflow();
      if (!tighten(j, d > 0, gap / price, {})) return false;
      if (!root || j >= bank.sites || !box[j].high || ranges[j].high) continue;
      ++stats.zero_sites;
      if (!input || !input->columns || j >= input->sites) continue;
      const auto& c = input->columns[j];
      if (c.size < 2 || c.size >= input->leaves || !c.deviations) continue;
      if (!work.take(c.size)) return false;
      unsigned other{};
      for (size_t k = 0; k < c.size; ++k) other |= c.deviations[k].mask;
      stats.zero_binary += other && !(other & (other - 1)) && !(other & c.reference_mask);
    }
    if (!work.take(rows.size())) return false;
    for (auto& r : rows) {
      r.equality = r.mass > gap;
      stats.equalities += r.equality;
    }
    while (!queue.empty() && !contradiction) {
      if (!work.take()) return false;
      const auto i = queue[queue.size() - 1];
      queue.pop();
      rows[i].queued = false;
      if (!propagate(i, false) || (!contradiction && rows[i].equality && !propagate(i, true))) return false;
    }
    return true;
  }

  // To prove an implication only the other maximizing endpoints of its
  // signed row are needed. A reduced-cost step used the original box.
  bool dependencies(reason why, size_t except = SIZE_MAX) noexcept {
    if (why.row == SIZE_MAX) return true;
    const auto& r = bank.rows[why.row];
    if (!work.take(r.count)) return false;
    for (size_t k = r.first; k < r.first + r.count; ++k) {
      const auto a = bank.coefficients[k];
      if (a.column == except) continue;
      auto& c = cols[a.column];
      ((a.value > 0) != why.reverse ? c.high : c.low) = true;
    }
    return true;
  }

  bool witness(reason why, const buffer<hybrid_range>& trial, fixing_path::leaf& out) noexcept {
    const auto start = path.terms.size();
    if (why.row != SIZE_MAX && !why.reverse) {
      uint64_t mass{};
      if (budget == UINT64_MAX || __builtin_mul_overflow(denominator, budget + 1, &mass)) return overflow();
      if (!path.terms.push({why.row, mass}, err)) return false;
    } else {
      // Dropping y_i from the dual adds y_i * (a_i.z - b_i) to its
      // residual expression. On the wrong side of an equality this is
      // at least y_i > gap. The plain row alone cannot prove this side.
      if (!work.take(rows.size())) return false;
      for (size_t i = 0; i < rows.size(); ++i) {
        if (i == why.row || !rows[i].mass) continue;
        const auto mass = (__uint128_t(rows[i].mass) * denominator + scale / 2) / scale;
        if (mass > UINT64_MAX) return overflow();
        if (mass && !path.terms.push({i, uint64_t(mass)}, err)) return false;
      }
      // The v6 grammar needs a nonempty leaf. With a single paid row
      // try the smallest positive payment and recheck strictness below.
      if (why.reverse && start == path.terms.size() && !path.terms.push({why.row, 1}, err)) return false;
    }
    out = {start, path.terms.size() - start};
    // The branch checkpoint has a fixed denominator. If conversion loses
    // strictness, discard the suggestion before editing the live search.
    return out.count && exclude_hybrid_box(bank, path.terms.data() + start, out.count, denominator,
                                            trial, budget, memory, work, err);
  }

  bool explain() noexcept {
    // Materializing every affordable cap would swamp the actual proof.
    // Trace only a contradiction or an integer bound cutting the LP point.
    if (!contradiction && violated == SIZE_MAX) return true;
    size_t n = log.size();
    if (contradiction) {
      ++stats.conflicts;
      if (!dependencies(last)) return false;
    } else {
      n = violated + 1;
      const auto& a = log[violated];
      auto& c = cols[a.column];
      (a.upper ? c.high : c.low) = true;
    }
    size_t use[fixing_path::capacity]{}, count{};
    if (!work.take(n)) return false;
    while (n) {
      const auto& a = log[--n];
      auto& c = cols[a.column];
      auto& need = a.upper ? c.high : c.low;
      if (!need) continue;
      if (count == fixing_path::capacity) return true;
      need = false;
      use[count++] = n;
      if (!dependencies(a.why, a.column)) return false;
    }
    buffer<hybrid_range> trial{memory, true};
    if (!work.take(box.size()) || !trial.resize(box.size(), err)) return false;
    for (size_t j = 0; j < box.size(); ++j) trial[j] = box[j];
    while (count) {
      const auto a = log[use[--count]];
      auto& x = trial[a.column];
      auto& step = path.steps[path.count++];
      step = {a.column, a.cut, a.upper};
      const auto prior = x;
      (a.upper ? x.low : x.high) = a.upper ? a.cut + 1 : a.cut;
      if (!witness(a.why, trial, step.discarded)) return false;
      x = prior;
      (a.upper ? x.high : x.low) = a.upper ? a.cut : a.cut + 1;
    }
    return !contradiction || witness(last, trial, path.terminal);
  }
};

} // namespace

bool fix_hybrid_box(const hybrid_bank& bank, topology_weight_slate_view root,
                    const buffer<hybrid_multiplier>& payments, uint64_t denominator,
                    const buffer<hybrid_range>& box, uint64_t budget, const double* lp,
                    const topology_bound_input* input, memory_budget& memory, topology_bound_meter& work,
                    buffer<hybrid_range>& tightened, fixing_path& path, fixing_report& stats, error& err) noexcept {
  path = fixing_path{memory};
  propagation p{bank, box, budget, denominator, lp, memory, work, tightened, path, stats, err};
  return p.initialize(root, payments) && p.run(input, root.size != 0) && p.explain();
}

} // namespace matsen::larch3::topology_receipt_detail
