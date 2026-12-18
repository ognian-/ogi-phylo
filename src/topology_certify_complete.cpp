#include "topology_certify_complete.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

// Drop reentered slacks from the active block, including slacks that
// reentered in a different slot. After independent row/column permutations
// the old basis is [D 0; E I]. Its inverse restricted to decision variables
// and capacities without basic slacks is exactly D^-1. Retain zero basics.
// The solver will verify this submatrix against the current sparse bank.
bool translate(const hybrid_bank& bank, size_t primitives, const completion_append& delta,
               hybrid_carry& state, memory_budget& memory, topology_bound_meter& work) noexcept {
  const auto p = state.active.size(), old = state.rows, stride = state.stride;
  const auto page = hybrid_carry::page_rows;
  if (state.owner != &bank || state.columns != bank.columns || state.sites != bank.sites ||
      old >= bank.rows.size() || state.primitives > old || delta.first > old ||
      (delta.second_added && (delta.second < delta.first || delta.second > old)) ||
      delta.added > bank.rows.size() - old || delta.second_added != bank.rows.size() - old - delta.added ||
      primitives != state.primitives + (bank.rows.size() - old) ||
      !p || p > stride || stride > hybrid_carry::max_active || !work.take(bank.columns + 5 * p))
    return false;
  for (size_t j = 0; j < p; j += page)
    if (state.inverse[j / page].size() != (p - j < page ? p - j : page) * stride) return false;

  // Scratch unavailable is an advisory miss. The ordinary solver has
  // its own allocation checks and can release the entire old inverse.
  error scratch{};
  buffer<uint8_t> used{memory, true};
  buffer<size_t> kept{memory, true};
  if (!used.resize(bank.columns, scratch) || !kept.reserve(p, scratch)) return false;
  for (const auto& k : state.active) {
    if (k.column >= bank.columns || used[k.column]) return false;
    used[k.column] = 1;
  }
  for (const auto& k : state.active) {
    if (k.row < old) continue;
    const auto column = k.row - old;
    if (column >= bank.columns || used[column] != 1) return false;
    used[column] = 2;
  }
  for (size_t t = 0; t < p; ++t)
    if (used[state.active[t].column] == 1 && !kept.push(t, scratch)) return false;
  const auto n = kept.size();
  if (!n || (n < p && !work.take(n * p))) return false;
  auto line = [&](size_t j) noexcept {
    return state.inverse[j / page].data() + (j % page) * stride;
  };
  // Both lists are increasing, so every source lies on or after its
  // destination. Clear vacated columns before any subsequent slot growth.
  for (size_t i = 0, t = 0; t < p; ++t) {
    const auto k = state.active[t].row;
    if (k >= old) continue;
    const auto row = k + (k >= delta.first ? delta.added : 0) +
                     (k >= delta.second ? delta.second_added : 0);
    state.active[i] = {row, state.active[kept[i]].column};
    if (n < p) {
      auto* dst = line(i);
      const auto* src = line(t);
      for (size_t j = 0; j < n; ++j) dst[j] = src[kept[j]];
      for (size_t j = n; j < p; ++j) dst[j] = 0;
    }
    ++i;
  }
  if (!state.active.resize(n, scratch)) return false;
  for (size_t j = 0; j < p; j += page) {
    auto& block = state.inverse[j / page];
    if (j >= n) block = buffer<double>{memory, true};
    else if (!block.resize((n - j < page ? n - j : page) * stride, scratch)) return false;
  }
  state.rows = bank.rows.size();
  state.primitives = primitives;
  state.restores = state.fallbacks = state.basics = state.zero = state.work = 0;
  return true;
}

bool run(const hybrid_bank& bank, topology_weight_slate_view warm,
         const buffer<hybrid_basis_index>* binding, size_t primitives, memory_budget& memory,
         topology_bound_meter& work, hybrid_repack& out, completion_stats& stats,
         error& err, hybrid_carry* carry) noexcept {
  stats.rows = bank.rows.size();
  stats.columns = bank.columns;
  stats.warm_rows = warm.size;
  stats.basis_rows = binding ? binding->size() : 0;
  if (primitives > stats.rows || stats.warm_rows > stats.rows || (warm.size && !warm.data) ||
      stats.basis_rows > stats.rows || stats.basis_rows > bank.columns)
    return fail(err, errc::malformed, primitives, "invalid fixed bank extent");

  buffer<uint8_t> named{memory, true};
  if (!work.take(stats.rows) || !named.resize(stats.rows, err) ||
      !work.take(stats.warm_rows) || !work.take(stats.basis_rows)) return false;
  for (size_t i = 0; i < warm.size; ++i) {
    const auto row = warm.data[i].row;
    if (row >= stats.rows || named[row])
      return fail(err, errc::malformed, row, "invalid fixed bank warm support");
    named[row] = 1;
    ++stats.active;
  }
  if (binding) {
    for (const auto& k : *binding) {
      if (k.row >= stats.rows || k.column >= bank.columns || (named[k.row] & 2))
        return fail(err, errc::malformed, k.row, "invalid fixed bank binding");
      if (!named[k.row]) {
        ++stats.zero_basics;
        ++stats.active;
      }
      named[k.row] |= 2;
    }
  }
  stats.dormant = stats.rows - stats.active;

  // No row filter or discovery pivot quota. Preserve named capacities
  // across duplicate compression. A singular or incompatible basis falls
  // back to pricing warm support first, then the entire bank. The solver
  // replays the slate and keeps it if exact rounding loses objective.
  if (!repack_hybrid(bank, memory, work, out, err, warm, SIZE_MAX, nullptr, true, binding,
                     carry, primitives, true, binding, true, stats.fast)) return false;
  stats.basis_used = out.restarted;
  if (!work.take(out.selected.size())) return false;
  for (const auto& pick : out.selected)
    if (!named[pick.row]) ++stats.awakened;

  // Every final basic decision must be tight, including zero-valued ones.
  // A stale inverse can overprice a basic row without any positive reduced
  // cost. Read its status from the final basis, never the rounded slate.
  if (carry && carry->restores) {
    if (!work.take(carry->active.size())) return false;
    for (const auto& k : carry->active)
      if (k.row < stats.rows) named[k.row] |= 4;
  }
  // Check prices after expansion to the original coordinates and clipping
  // negative roundoff. Nonbasic rows need only satisfy the inequality.
  // Residuals are diagnostics, never an LP ceiling or a proof of optimality.
  if (!work.take(stats.rows)) return false;
  for (size_t j = 0; j < stats.rows; ++j) {
    const auto& row = bank.rows[j];
    if (!work.take(row.count)) return false;
    double delta = double(row.rhs), scale = 1;
    for (size_t k = 0; k < row.count; ++k) {
      const auto& c = bank.coefficients[row.first + k];
      delta -= double(c.value) * out.dual[c.column];
      const auto magnitude = __builtin_fabs(double(c.value));
      if (magnitude > scale) scale = magnitude;
    }
    delta /= scale;
    if (named[j] & 4) delta = __builtin_fabs(delta);
    if (!__builtin_isfinite(delta) || delta > 1e-7) ++stats.violations;
    if (__builtin_isfinite(delta) && delta > stats.max_violation) stats.max_violation = delta;
  }
  stats.limited = !out.converged;
  stats.converged = out.converged = out.converged && !stats.violations;
  return work.take(0);
}

} // namespace

bool complete_refit(const hybrid_bank& bank, topology_weight_slate_view warm,
                    const buffer<hybrid_basis_index>* binding, size_t primitives,
                    memory_budget& memory, topology_bound_meter& work, hybrid_repack& out,
                    completion_stats& stats, error& err, hybrid_carry* final_basis, bool fast,
                    const completion_append* appended) noexcept {
  // The input slate may alias out.selected. Publish only once all checks
  // have succeeded. Only an explicit append may consume the old inverse.
  stats = {};
  stats.fast = fast;
  const auto start = work.used;
  hybrid_repack result{memory};
  hybrid_carry carry{memory};
  if (appended) {
    stats.reuse_attempted = true;
    if (final_basis && binding != &final_basis->active) {
      stats.reuse_slots = final_basis->active.size();
      if (translate(bank, primitives, *appended, *final_basis, memory, work))
        carry = static_cast<hybrid_carry&&>(*final_basis);
      else
        *final_basis = hybrid_carry{memory};
    }
    stats.reuse_work = work.used - start;
  }
  bool ok = run(bank, warm, binding, primitives, memory, work, result, stats, err,
                final_basis ? &carry : nullptr);
  if (appended) {
    stats.reused = carry.restores != 0;
    stats.reuse_fallback = !stats.reused;
    stats.reuse_basics = carry.basics;
    stats.reuse_zero = carry.zero;
    stats.reuse_work += carry.work;
    const bool memory_miss = !ok && carry.owner && err.code == errc::resource_limit &&
                             work.stop == topology_bound_stop::none;
    if (memory_miss || (ok && stats.reused && (carry.fallbacks || (!stats.limited && stats.violations)))) {
      // Discard a failed ratio test, failed price audit or advisory
      // allocation. A fresh solve sizes its stride after indexing and can
      // fit a smaller inverse. Retry once with the remaining work, never
      // after malformed input, arithmetic errors or hard meter stops.
      completion_stats retry{};
      retry.fast = fast;
      retry.reuse_attempted = retry.reuse_fallback = true;
      retry.reuse_slots = stats.reuse_slots;
      retry.reuse_work = work.used - start;
      retry.pivots = result.pivots;
      retry.scans = result.iterations;
      retry.full_scans = result.full_scans;
      retry.partial_scans = result.partial_scans;
      retry.priced_rows = result.priced_rows;
      stats = retry;
      carry = hybrid_carry{memory};
      result = hybrid_repack{memory};
      if (memory_miss) err = {};
      ok = run(bank, warm, binding, primitives, memory, work, result, stats, err, &carry);
    }
  }
  stats.work = work.used - start;
  stats.pivots += result.pivots;
  stats.scans += result.iterations;
  stats.full_scans += result.full_scans;
  stats.partial_scans += result.partial_scans;
  stats.priced_rows += result.priced_rows;
  if (!ok) {
    stats.limited = work.stop != topology_bound_stop::none;
    stats.converged = false;
    out = hybrid_repack{memory};
    if (final_basis) *final_basis = hybrid_carry{memory};
    return false;
  }
  out = static_cast<hybrid_repack&&>(result);
  if (final_basis) *final_basis = static_cast<hybrid_carry&&>(carry);
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
