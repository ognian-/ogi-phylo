#pragma once

#include "topology_certify_repack.hpp"
#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

// Control for a guard-only insertion. The caller has already shifted the
// paid cut ordinals past [built,end). Keep every old weight, even on a
// degenerate face. The previous dual remains advice for the next separator.
inline bool frozen_refit(const hybrid_bank& bank, wide_recipe& rows, size_t built,
                         hybrid_repack& opt, memory_budget& memory, topology_bound_meter& work,
                         error& err) noexcept {
  const auto end = rows.primitives.size();
  if (built > end || end > bank.rows.size() || bank.rows.size() - end != rows.cuts.size() ||
      !bank.sites || bank.sites > bank.columns)
    return fail(err, errc::malformed, built, "invalid frozen bank extent");

  // Replay the shifted slate on the extended bank. Its first columns
  // give exact residual capacities, including signed bridge payments.
  hybrid_packing residual{memory};
  const auto old = rows.selection.size();
  if (old) {
    if (!check_hybrid_packing(bank, {rows.selection.data(), old}, memory, work, residual, err))
      return false;
  } else {
    residual.numerator = bank.base;
    residual.denominator = 1;
    if (!work.take(bank.sites) || !residual.prices.resize(bank.sites, err)) return false;
    for (auto& price : residual.prices) price = 1;
  }
  buffer<topology_weight_selection> slate{memory, true};
  if (!work.take(old)) return false;
  for (const auto& pick : rows.selection) {
    if (pick.row >= built && pick.row < end)
      return fail(err, errc::malformed, pick.row, "new guard in frozen selection");
    if (!slate.push(pick, err)) return false;
  }

  // Each emitted guard has distinct ordered unit site coefficients.
  // Connector and network upgrades can change its debit but not its
  // support. In insertion order, add the largest feasible payment on the
  // old denominator grid. Never use row slack as a column budget.
  auto numerator = residual.numerator;
  for (size_t i = built; i < end; ++i) {
    if (!work.take()) return false;
    const auto& row = bank.rows[i];
    if (!is_projection(rows.primitives[i].kind) || row.divisor != 1 || !row.rhs || !row.count) continue;
    if (row.first > bank.coefficients.size() || row.count > bank.coefficients.size() - row.first)
      return fail(err, errc::malformed, i, "invalid frozen guard span");
    auto mass = (UINT64_MAX - numerator) / row.rhs;
    const auto* terms = bank.coefficients.data() + row.first;
    for (size_t j = 0; j < row.count && mass; ++j) {
      if (!work.take()) return false;
      const auto site = terms[j].column;
      if (terms[j].value != 1 || site >= bank.sites || (j && terms[j-1].column >= site)) {
        mass = 0;
        break;
      }
      if (residual.prices[site] < mass) mass = residual.prices[site];
    }
    if (!mass) continue;
    if (!work.take(row.count) || !slate.push({i, {mass, residual.denominator}}, err)) return false;
    for (size_t j = 0; j < row.count; ++j) residual.prices[terms[j].column] -= mass;
    numerator += mass * row.rhs;
  }

  // Commit only a fully replayed selection. A fit without a numerical
  // solve contributes zero pivots and makes no claim of convergence.
  hybrid_repack next{memory};
  if (slate.size() != old) {
    if (!check_hybrid_packing(bank, {slate.data(), slate.size()}, memory, work, next.packing, err))
      return false;
  } else if (old) {
    next.packing = static_cast<hybrid_packing&&>(residual);
  }
  next.available = !slate.empty();
  rows.selection = static_cast<decltype(slate)&&>(slate);
  next.dual = static_cast<decltype(opt.dual)&&>(opt.dual);
  opt = static_cast<hybrid_repack&&>(next);
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
