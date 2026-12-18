#pragma once

#include "topology_certify_branch.hpp"
#include "topology_certify_counter.hpp"

namespace matsen::larch3::topology_receipt_detail::challenger_detail {

// Start from a full assignment. For a failed point choose a term of
// the first violated inequality and move it in the favorable direction.
// Repair one more violated row or pay for a site increase by decreasing
// another site. A transposed index updates every affected inequality,
// including occurrence rows with negative coefficients.
struct neighborhood {
  const hybrid_bank& bank;
  uint64_t budget;
  memory_budget& memory;
  topology_bound_meter& work;
  branch_experiment& stats;

  static constexpr size_t capacity = 16;
  struct edge { size_t row; int64_t value; };
  size_t c{bank.columns}, n{bank.rows.size()};
  buffer<size_t> offset{memory, true}, failed{memory, true};
  buffer<edge> incidence{memory, true};
  buffer<__int128_t> slack{memory, true};
  buffer<uint32_t> x{memory, true};
  counter_points pool{memory};
  error ignored{};
  uint64_t cost{};
  size_t unsatisfied{};
  bool invalid_primary{};

  bool prepare() noexcept {
    // At most UINT32_MAX terms of magnitude INT64_MIN in a row,
    // with uint32 coordinates, fit in a signed 128-bit accumulator.
    if (!c || bank.sites > c || c > UINT32_MAX || n > UINT32_MAX ||
        bank.coefficients.size() > UINT32_MAX || !work.take(3*c + n + 1) ||
        !offset.resize(c + 1, ignored) || !x.resize(c, ignored) ||
        !slack.resize(n, ignored) || !failed.reserve(n, ignored) ||
        !pool.coordinates.reserve(capacity * c, ignored)) return false;
    pool.full = true;
    pool.sites = bank.sites;
    pool.stride = c;
    for (const auto& r : bank.rows) {
      if (r.first > bank.coefficients.size() || r.count > bank.coefficients.size() - r.first ||
          !work.take(r.count + 1)) return false;
      for (size_t t = 0; t < r.count; ++t) {
        const auto j = bank.coefficients[r.first + t].column;
        if (j >= c) return false;
        ++offset[j];
      }
    }
    for (size_t j = 1; j <= c; ++j) offset[j] += offset[j - 1];
    if (!work.take(offset[c]) || !incidence.resize(offset[c], ignored)) return false;
    for (size_t i = 0; i < n; ++i) {
      const auto& r = bank.rows[i];
      if (!work.take(r.count + 1)) return false;
      for (size_t t = 0; t < r.count; ++t) {
        const auto cell = bank.coefficients[r.first + t];
        incidence[--offset[cell.column]] = {i, cell.value};
      }
    }
    return true;
  }

  bool load(const uint32_t* source) noexcept {
    failed.clear();
    cost = 0;
    if (!work.take(c)) return false;
    for (size_t j = 0; j < c; ++j) {
      x[j] = source[j];
      if (j < bank.sites) cost += x[j];
    }
    for (size_t i = 0; i < n; ++i) {
      const auto& r = bank.rows[i];
      if (!work.take(r.count + 1)) return false;
      __int128_t sum = -__int128_t(r.rhs);
      for (size_t t = 0; t < r.count; ++t) {
        const auto cell = bank.coefficients[r.first + t];
        sum += __int128_t(cell.value) * x[cell.column];
      }
      slack[i] = sum;
      if (sum < 0 && !failed.push(i, ignored)) return false;
    }
    unsatisfied = failed.size();
    return true;
  }

  bool admit(bool changed = false, bool repair = false) noexcept {
    if (unsatisfied || cost > budget || pool.count >= capacity) return true;
    for (size_t i = 0; i < pool.count; ++i) {
      if (!work.take(c)) return false;
      if (!__builtin_memcmp(pool.coordinates.data() + i*c, x.data(), c * sizeof(uint32_t))) return true;
    }
    if (!work.take(c)) return false;
    for (auto v : x) if (!pool.coordinates.push(v, ignored)) return false;
    pool.viable |= uint64_t{1} << pool.count++;
    stats.neighbors += changed;
    stats.repaired += repair;
    return true;
  }

  bool legal(size_t j, int d) const noexcept {
    return d < 0 ? x[j] > 0 : x[j] < budget;
  }

  bool move(size_t j, int d, size_t& bad) noexcept {
    if (!work.take(1 + offset[j + 1] - offset[j])) return false;
    if (d < 0) --x[j]; else ++x[j];
    if (j < bank.sites) {
      if (d < 0) --cost; else ++cost;
    }
    for (size_t t = offset[j]; t < offset[j + 1]; ++t) {
      const auto e = incidence[t];
      auto& remaining = slack[e.row];
      unsatisfied -= remaining < 0;
      remaining += __int128_t(e.value) * d;
      if (remaining < 0) {
        ++unsatisfied;
        bad = e.row;
      }
    }
    return true;
  }

  bool second(size_t j, int d, bool repair) noexcept {
    if (!legal(j, d)) return true;
    ++stats.neighbor_attempts;
    size_t unused{};
    return move(j, d, unused) && admit(true, repair) && move(j, -d, unused);
  }

  bool first(size_t j, int d, bool repair, size_t limit) noexcept {
    if (!legal(j, d)) return true;
    ++stats.neighbor_attempts;
    size_t bad = SIZE_MAX;
    if (!move(j, d, bad)) return false;
    if (unsatisfied) {
      if (bad == SIZE_MAX || slack[bad] >= 0) {
        if (!work.take(failed.size())) return false;
        for (auto i : failed) if (slack[i] < 0) { bad = i; break; }
      }
      if (bad != SIZE_MAX) {
        const auto& row = bank.rows[bad];
        if (!work.take(row.count)) return false;
        for (size_t t = 0; t < row.count && pool.count < limit; ++t) {
          const auto cell = bank.coefficients[row.first + t];
          if (cell.column != j && !second(cell.column, cell.value > 0 ? 1 : -1, repair)) return false;
        }
      }
    } else if (cost > budget) {
      if (!work.take(bank.sites)) return false;
      for (size_t l = 0; l < bank.sites && pool.count < limit; ++l)
        if (l != j && !second(l, -1, repair)) return false;
    } else if (!admit(true, repair)) return false;
    return move(j, -d, bad);
  }

  bool explore(size_t limit) noexcept {
    if (cost > budget + 2 || pool.count >= limit) return true;
    if (unsatisfied) {
      const auto& row = bank.rows[failed[0]];
      if (!work.take(row.count)) return false;
      for (size_t t = 0; t < row.count && pool.count < limit; ++t) {
        const auto cell = bank.coefficients[row.first + t];
        if (!first(cell.column, cell.value > 0 ? 1 : -1, true, limit)) return false;
      }
      return true;
    }
    // Probe site transfers before occurrence-only perturbations.
    if (!work.take(2 * c)) return false;
    for (unsigned phase = 0; phase < 2; ++phase) {
      const size_t start = phase ? bank.sites : 0, end = phase ? c : bank.sites;
      for (int d = -1; d <= 1; d += 2)
        for (size_t j = start; j < end && pool.count < limit; ++j)
          if (offset[j] != offset[j + 1] && !first(j, d, cost > budget, limit)) return false;
    }
    return true;
  }

  bool search(const counter_points& prior, const buffer<uint32_t>& survivor) noexcept {
    if (!prepare()) return false;
    if (!survivor.empty()) {
      if (!load(survivor.data())) return false;
      if (unsatisfied || cost > budget) {
        invalid_primary = true;
        return false;
      }
      if (!admit()) return false;
    }
    if (prior.full && prior.sites == bank.sites && prior.stride == c && prior.count <= 64 &&
        prior.coordinates.size() == prior.count * c) {
      // Preserve viable old points first. Even a point marked dead
      // remains useful as a center for the second pass.
      for (unsigned pass = 0; pass < 2; ++pass) {
        for (size_t i = 0; i < prior.count && pool.count < capacity; ++i) {
          const bool alive = (prior.viable >> i) & 1;
          if (alive != (pass == 0)) continue;
          if (!load(prior.coordinates.data() + i*c) || !admit()) return false;
          if ((unsatisfied || cost > budget) && !explore(capacity)) return false;
        }
      }
    }
    // Buffer capacity was reserved before taking any view into this pool.
    const auto count = pool.count;
    for (size_t i = 0; i < count && pool.count < capacity; ++i)
      if (!load(pool.coordinates.data() + i*c) || !explore(capacity)) return false;
    return true;
  }
};

} // namespace matsen::larch3::topology_receipt_detail::challenger_detail
