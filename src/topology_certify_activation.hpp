#pragma once

#include "topology_certify_counter.hpp"

namespace matsen::larch3::topology_receipt_detail {

// The preview ends at spectral_share. No outcome is available until a
// separate completed fit supplies its checked payment slate. Mass, means
// and energy fractions use millionths. The fingerprint is for comparison
// across experimental arms only. None of these fields grants proof credit.
struct activation_report {
  bool frozen{}, evaluated{}, limited{};
  uint64_t work{}, observed{}, fingerprint{}, dormant{}, checked{}, rounded{};
  uint64_t violated{}, checked_violated{}, rounded_violated{}, top_k{}, overlap{};
  uint64_t direct_mean{}, residual_mean{}, spectral_share{};
  uint64_t activated{}, activated_mass{}, direct_hits{}, direct_mass{}, residual_hits{}, residual_mass{};
};

class activation_tracker {
  static constexpr size_t family = 4, width = 2 * family, controls = 4, k = 64;
  static constexpr size_t max_rows = 1U << 19, max_columns = 1U << 20;
  static constexpr uint8_t paid = 1, direct = 2, residual = 4, seen = 8;
  memory_budget& memory;
  buffer<uint32_t> history{memory, true};
  buffer<uint8_t> prim_birth{memory, true}, cut_birth{memory, true}, flags{memory, true};
  size_t cols{}, exact{}, rounded{}, next_exact{}, next_rounded{};
  uint64_t epoch{};

  struct row {
    double z[controls], v[width];
    size_t index;
  };

  struct ranking {
    size_t size{}, id[k]{};
    double score[k]{};
    bool offer(size_t index, double x, topology_bound_meter& work) noexcept {
      if (!work.take()) return false;
      // Preserve ordinal tie order, including for a zero-energy control.
      if (size == k && x <= score[k - 1]) return true;
      if (!work.take(size + 1)) return false;
      size_t i = size < k ? size++ : k - 1;
      while (i && x > score[i - 1]) {
        score[i] = score[i - 1];
        id[i] = id[i - 1];
        --i;
      }
      score[i] = x;
      id[i] = index;
      return true;
    }
  };

  static uint64_t fixed(double x) noexcept {
    x *= 1'000'000;
    return x >= double(UINT64_MAX) ? UINT64_MAX : uint64_t(x + 0.5);
  }

  static void mix(uint64_t& hash, uint64_t x) noexcept {
    hash = (hash ^ x) * 1099511628211ULL;
  }

  template<class Run>
  static bool account(activation_report& r, topology_bound_meter& work, Run run) noexcept {
    if (r.limited) return false;
    const auto start = work.used;
    const bool ok = work.take(0) && run() && work.take(0);
    r.work += work.used - start;
    if (!ok) r.limited = true;
    return ok;
  }

  bool extend(buffer<uint8_t>& ages, size_t count, topology_bound_meter& work, error& err) noexcept {
    if (count < ages.size()) return false;
    while (ages.size() < count) {
      if (!work.take(1 + (ages.size() == ages.capacity() ? ages.size() : 0)) ||
          !ages.push(uint8_t(epoch), err)) return false;
    }
    return true;
  }

  uint32_t* slot(size_t i) noexcept { return history.data() + i * cols; }
  uint32_t* sample(size_t i) noexcept { return slot(i < exact ? i : family + i - exact); }

  // Distinct assignments only. A real survivor displaces an identical
  // rounded hint. A hint can never evict a real survivor.
  bool remember(const uint32_t* x, bool checked, topology_bound_meter& work) noexcept {
    const auto bytes = cols * sizeof(uint32_t);
    for (size_t j = 0; j < exact + rounded; ++j) {
      if (!work.take(cols)) return false;
      if (__builtin_memcmp(sample(j), x, bytes)) continue;
      if (!checked || j < exact) return true;
      if (!work.take(cols)) return false;
      if (j + 1 != exact + rounded)
        __builtin_memcpy(sample(j), sample(exact + rounded - 1), bytes);
      --rounded;
      break;
    }
    auto& count = checked ? exact : rounded;
    auto& cursor = checked ? next_exact : next_rounded;
    const auto which = count < family ? count++ : cursor++ % family;
    if (!work.take(cols)) return false;
    __builtin_memcpy(slot((checked ? 0 : family) + which), x, bytes);
    return true;
  }

  bool history_step(const wide_recipe& rows, const hybrid_bank& bank, const counter_points& points,
                    const hybrid_repack* fit, topology_bound_meter& work) noexcept {
    const auto n = bank.rows.size();
    if (epoch >= 255 || n > max_rows || !bank.columns || bank.columns > max_columns ||
        bank.sites > bank.columns || (cols && cols != bank.columns) ||
        rows.primitives.size() > n || n - rows.primitives.size() != rows.cuts.size()) return false;
    error err{};
    if (!cols) {
      cols = bank.columns;
      if (!work.take(width * cols) || !history.resize(width * cols, err)) return false;
    }
    if (!extend(prim_birth, rows.primitives.size(), work, err) ||
        !extend(cut_birth, rows.cuts.size(), work, err)) return false;
    if (points.full && points.viable) {
      // Even at checkpoint intake, never infer viability from stored bits.
      if (points.count > 64 || (points.count < 64 && (points.viable >> points.count)) ||
          points.stride != cols || points.coordinates.size() != cols * points.count) return false;
      if (!work.take(n) || !work.take(bank.coefficients.size())) return false;
      for (const auto& b : bank.rows)
        if (b.first > bank.coefficients.size() || b.count > bank.coefficients.size() - b.first)
          return false;
      for (const auto& cell : bank.coefficients)
        if (cell.column >= cols) return false;
      uint64_t live{};
      if (!points.survivors(bank, live, work, err)) return false;
      for (; live; live &= live - 1)
        if (!remember(points.coordinates.data() + cols * __builtin_ctzll(live), true, work)) return false;
    }
    if (!fit) return true;
    if (fit->dual.size() != cols || !work.take(cols)) return false;
    buffer<uint32_t> x{memory, true};
    if (!x.resize(cols, err)) return false;
    // Two deterministic offsets preserve the rounded aggregate on each
    // of the site and occurrence blocks. These hints need not be feasible.
    for (unsigned pass = 0; pass < 2; ++pass) {
      if (!work.take(cols)) return false;
      double tail = 0.5 * pass;
      for (size_t j = 0; j < cols; ++j) {
        if (j == bank.sites) tail = 0.5 * pass;
        const double v = fit->dual[j];
        if (!(v >= 0 && v <= UINT32_MAX)) return false;
        const auto y = v + tail;
        if (!(y < double(UINT32_MAX) + 1)) return false;
        x[j] = uint32_t(y);
        tail = y - x[j];
      }
      if (!remember(x.data(), false, work)) return false;
    }
    ++epoch;
    return true;
  }

  // Orthogonally remove the intercept, row support, fractional slack and
  // age from each violation column. Modified Gram-Schmidt skips dependent
  // controls, common on the first observation of a homogeneous bank.
  static bool regress(buffer<row>& a, size_t h, topology_bound_meter& work) noexcept {
    for (size_t i = 0; i < controls; ++i) {
      if (!work.take(a.size())) return false;
      double norm{};
      for (auto& r : a) norm += r.z[i] * r.z[i];
      if (norm <= 1e-20 * a.size()) continue;
      for (size_t j = i + 1; j < controls + h; ++j) {
        if (!work.take(2 * a.size())) return false;
        const auto target = [j](row& r) -> double& {
          return j < controls ? r.z[j] : r.v[j - controls];
        };
        double dot{};
        for (auto& r : a) dot += r.z[i] * target(r);
        const auto beta = dot / norm;
        for (auto& r : a) target(r) -= beta * r.z[i];
      }
    }
    return true;
  }

  // Power iterations on the assignment Gram matrix avoid a quadratic
  // row operator. Try every coordinate seed, then orient the best mode
  // toward positive aggregate violation and normalize its L1 length.
  static bool spectrum(buffer<row>& a, size_t h, double energy, activation_report& r,
                       ranking& best, topology_bound_meter& work) noexcept {
    if (!regress(a, h, work)) return false;
    double gram[width][width]{}, axis[width]{}, trace{}, largest{};
    if (!work.take(a.size() * h * h)) return false;
    for (auto& line : a)
      for (size_t i = 0; i < h; ++i)
        for (size_t j = 0; j < h; ++j) gram[i][j] += line.v[i] * line.v[j];
    for (size_t j = 0; j < h; ++j) trace += gram[j][j];
    if (trace > energy * 1e-20) {
      for (size_t seed = 0; seed < h; ++seed) {
        if (!work.take(10 * h * (h + 4))) return false;
        double x[width]{};
        x[seed] = 1;
        for (size_t step = 0; step < 10; ++step) {
          double y[width]{}, length{}, norm{}, dot{}, sign{};
          for (size_t i = 0; i < h; ++i) {
            for (size_t j = 0; j < h; ++j) y[i] += gram[i][j] * x[j];
            length += __builtin_fabs(y[i]);
            sign += x[i];
            norm += x[i] * x[i];
            dot += x[i] * y[i];
          }
          if (!length) break;
          if (dot > largest * norm) {
            largest = dot / norm;
            for (size_t j = 0; j < h; ++j) axis[j] = sign < 0 ? -x[j] : x[j];
          }
          for (size_t j = 0; j < h; ++j) x[j] = y[j] / length;
        }
      }
      r.spectral_share = fixed(largest < trace ? largest / trace : 1);
    }
    if (!work.take(a.size() * h)) return false;
    double total{};
    for (auto& line : a) {
      double score{};
      for (size_t j = 0; j < h; ++j) score += line.v[j] * axis[j];
      if (score < 0) score = 0;
      if (!best.offer(line.index, score, work)) return false;
      total += score;
    }
    if (a.size()) r.residual_mean = fixed(total / a.size());
    return true;
  }

  bool preview(const wide_recipe& rows, const hybrid_bank& bank, const hybrid_repack& fit,
               activation_report& r, topology_bound_meter& work) noexcept {
    const auto n = bank.rows.size(), p = prim_birth.size(), h = exact + rounded;
    if (!epoch || !h || cols != bank.columns || fit.dual.size() != cols ||
        p != rows.primitives.size() || cut_birth.size() != rows.cuts.size() ||
        p + cut_birth.size() != n || rows.selection.size() > n) return false;
    error err{};
    if (!work.take(n + rows.selection.size()) || !flags.resize(n, err)) return false;
    auto& hash = r.fingerprint;
    hash = 14695981039346656037ULL;
    mix(hash, n); mix(hash, p); mix(hash, bank.sites); mix(hash, cols); mix(hash, bank.base);
    mix(hash, exact); mix(hash, rounded); mix(hash, epoch); mix(hash, rows.selection.size());
    for (auto& pick : rows.selection) {
      if (pick.row >= n || !pick.weight.numerator || !pick.weight.denominator || flags[pick.row])
        return false;
      flags[pick.row] = paid;
      mix(hash, pick.row); mix(hash, pick.weight.numerator); mix(hash, pick.weight.denominator);
    }
    buffer<row> a{memory, true};
    const auto count = n - rows.selection.size();
    if (!work.take(count * (controls + width + 1)) || !a.resize(count, err)) return false;
    r.dormant = count;
    r.checked = exact;
    r.rounded = rounded;
    if (!work.take((h + 1) * cols + n)) return false;
    for (double value : fit.dual) mix(hash, __builtin_bit_cast(uint64_t, value));
    for (size_t j = 0; j < h; ++j)
      for (size_t t = 0; t < cols; ++t) mix(hash, sample(j)[t]);

    ranking direct_rank{}, residual_rank{};
    double total{}, energy{};
    size_t cursor{};
    for (size_t i = 0; i < n; ++i) {
      const auto& b = bank.rows[i];
      if (!b.divisor || b.first > bank.coefficients.size() ||
          b.count > bank.coefficients.size() - b.first ||
          !work.take(b.count) || !work.take(h + 1)) return false;
      const auto birth = i < p ? prim_birth[i] : cut_birth[i - p];
      const auto age = epoch > birth ? epoch - 1 - birth : 0;
      mix(hash, age); mix(hash, flags[i]); mix(hash, b.rhs); mix(hash, b.divisor); mix(hash, b.count);
      double slack = -double(b.rhs);
      __int128_t sums[width]{};
      for (size_t t = 0; t < b.count; ++t) {
        const auto cell = bank.coefficients[b.first + t];
        if (cell.column >= cols) return false;
        mix(hash, cell.column); mix(hash, uint64_t(cell.value));
        if (flags[i]) continue;
        slack += double(cell.value) * fit.dual[cell.column];
        if (!work.take(h + 1)) return false;
        for (size_t j = 0; j < h; ++j) {
          const auto term = __int128_t(cell.value) * sample(j)[cell.column];
          if (__builtin_add_overflow(sums[j], term, &sums[j])) return false;
        }
      }
      if (flags[i]) continue;
      auto& line = a[cursor++];
      line.index = i;
      slack /= double(b.divisor);
      if (!__builtin_isfinite(slack)) return false;
      mix(hash, __builtin_bit_cast(uint64_t, slack));
      line.z[0] = 1;
      line.z[1] = double(b.count) / (1.0 + b.count);
      line.z[2] = slack / (1 + __builtin_fabs(slack));
      line.z[3] = double(age) / (1.0 + age);
      double sum{};
      bool real{}, hint{};
      for (size_t j = 0; j < h; ++j) {
        if (sums[j] >= b.rhs) continue;
        __int128_t deficit{};
        if (__builtin_sub_overflow(__int128_t(b.rhs), sums[j], &deficit)) return false;
        const double v = double(deficit) / double(b.divisor);
        line.v[j] = v;
        sum += v;
        energy += v * v;
        real |= j < exact;
        hint |= j >= exact;
      }
      r.violated += real || hint;
      r.checked_violated += real;
      r.rounded_violated += hint;
      total += sum;
      if (!direct_rank.offer(i, sum, work)) return false;
    }
    if (count) r.direct_mean = fixed(total / (count * h));
    if (!spectrum(a, h, energy, r, residual_rank, work) || !work.take(2 * direct_rank.size)) return false;
    r.top_k = direct_rank.size;
    for (size_t i = 0; i < direct_rank.size; ++i) flags[direct_rank.id[i]] |= direct;
    for (size_t i = 0; i < residual_rank.size; ++i) {
      auto& bits = flags[residual_rank.id[i]];
      r.overlap += (bits & direct) != 0;
      bits |= residual;
    }
    return true;
  }

  bool evaluate(const wide_recipe& rows, activation_report& r, topology_bound_meter& work) noexcept {
    const auto n = rows.primitives.size();
    if (n < prim_birth.size() || rows.cuts.size() < cut_birth.size() ||
        !work.take(rows.selection.size())) return false;
    double total{}, direct_total{}, residual_total{};
    for (const auto& pick : rows.selection) {
      if (!pick.weight.numerator || !pick.weight.denominator ||
          (pick.row >= n && pick.row - n >= rows.cuts.size())) return false;
      // Primitive insertion shifts every old cut in the flattened slate.
      if (pick.row < n ? pick.row >= prim_birth.size() : pick.row - n >= cut_birth.size()) continue;
      const auto old = pick.row < n ? pick.row : prim_birth.size() + (pick.row - n);
      if (old >= flags.size()) return false;
      const auto bits = flags[old];
      if (bits & seen) return false;
      flags[old] |= seen;
      if (bits & paid) continue;
      const double amount = double(pick.weight.numerator) / double(pick.weight.denominator);
      ++r.activated;
      total += amount;
      if (bits & direct) {
        ++r.direct_hits;
        direct_total += amount;
      }
      if (bits & residual) {
        ++r.residual_hits;
        residual_total += amount;
      }
    }
    r.activated_mass = fixed(total);
    r.direct_mass = fixed(direct_total);
    r.residual_mass = fixed(residual_total);
    return true;
  }

 public:
  explicit activation_tracker(memory_budget& m) noexcept : memory{m} {}

  bool seed(const wide_recipe& rows, const hybrid_bank& bank, const counter_points& points,
            activation_report& r, topology_bound_meter& work) noexcept {
    return account(r, work, [&] { return !r.frozen && history_step(rows, bank, points, nullptr, work); });
  }

  bool observe(const wide_recipe& rows, const hybrid_bank& bank, const counter_points& points,
               const hybrid_repack& fit, activation_report& r, topology_bound_meter& work) noexcept {
    const bool ok = account(r, work, [&] { return !r.frozen && history_step(rows, bank, points, &fit, work); });
    if (ok) r.observed = epoch;
    return ok;
  }

  bool freeze(const wide_recipe& rows, const hybrid_bank& bank, const hybrid_repack& fit,
              activation_report& r, topology_bound_meter& work) noexcept {
    const bool ok = account(r, work, [&] { return !r.frozen && preview(rows, bank, fit, r, work); });
    if (ok) {
      r.frozen = true;
      history = buffer<uint32_t>{memory, true};
    }
    return ok;
  }

  bool finish(const wide_recipe& rows, activation_report& r, topology_bound_meter& work) noexcept {
    const bool ok = account(r, work, [&] { return r.frozen && !r.evaluated && evaluate(rows, r, work); });
    if (ok) r.evaluated = true;
    return ok;
  }
};

} // namespace matsen::larch3::topology_receipt_detail
