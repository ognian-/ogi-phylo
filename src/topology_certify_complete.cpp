#include "topology_certify_complete.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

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

  // Check prices after expansion to the original coordinates and clipping
  // negative roundoff. This includes all basic decisions and dormant rows.
  // Residuals are diagnostics, never an LP ceiling or a proof of optimality.
  if (!work.take(stats.rows)) return false;
  for (const auto& row : bank.rows) {
    if (!work.take(row.count)) return false;
    double delta = double(row.rhs), scale = 1;
    for (size_t k = 0; k < row.count; ++k) {
      const auto& c = bank.coefficients[row.first + k];
      delta -= double(c.value) * out.dual[c.column];
      const auto magnitude = __builtin_fabs(double(c.value));
      if (magnitude > scale) scale = magnitude;
    }
    delta /= scale;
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
                    completion_stats& stats, error& err, hybrid_carry* final_basis, bool fast) noexcept {
  // The input slate may alias out.selected. Publish only once all checks
  // have succeeded and never reuse a caller's old inverse on a new bank.
  stats = {};
  stats.fast = fast;
  const auto start = work.used;
  hybrid_repack result{memory};
  hybrid_carry carry{memory};
  const bool ok = run(bank, warm, binding, primitives, memory, work, result, stats, err,
                      final_basis ? &carry : nullptr);
  stats.work = work.used - start;
  stats.pivots = result.pivots;
  stats.scans = result.iterations;
  stats.full_scans = result.full_scans;
  stats.partial_scans = result.partial_scans;
  stats.priced_rows = result.priced_rows;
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
