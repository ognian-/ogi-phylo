#pragma once

#include "topology_certify_branch.hpp"

namespace matsen::larch3::topology_receipt_detail {

// Project a detached survivor basis into the next augmented LP. Ordinary
// rows use the controller's increasing physical-row map. A bound pair
// follows its split column, independent of order of first use. Neither
// prices nor right-hand sides transfer. repack_hybrid must still validate
// B*Z and reconstruct feasible masses and residuals on the current matrix.
inline bool remap_branch_basis(branch_basis& prior, const size_t* mapping, size_t count,
                               const hybrid_bank& lp, const buffer<size_t>& shadow, size_t n,
                               topology_bound_meter& work) noexcept {
  auto& basis = prior.carry;
  const auto p = basis.active.size(), c = shadow.size(), rows = lp.rows.size();
  if (basis.owner || !mapping || !count || count > n || n >= rows || basis.primitives != count ||
      basis.rows <= count || !p || p > basis.stride || basis.stride > hybrid_carry::max_active ||
      basis.stride > lp.columns || !lp.sites || lp.sites > lp.columns || basis.sites != lp.sites ||
      basis.columns != lp.columns || prior.shadow.size() != c || c >= SIZE_MAX / 4 ||
      lp.columns != c + 1 || rows > SIZE_MAX - lp.columns)
    return false;
  const auto old_pairs = (basis.rows - count - 1) / 2, pairs = (rows - n - 1) / 2;
  if ((basis.rows - count) % 2 != 1 || (rows - n) % 2 != 1 || old_pairs > pairs || pairs > c ||
      count > (work.limit - work.used) / 4 || !work.take(count))
    return false;
  for (size_t j = 0; j < count; ++j)
    if (mapping[j] >= n || (j && mapping[j] <= mapping[j - 1])) return false;
  if (!work.take(2 * p)) return false;
  constexpr auto page = hybrid_carry::page_rows;
  for (size_t i = 0; i < p; i += page) {
    const auto extent = p - i < page ? p - i : page;
    if (basis.inverse[i / page].size() != extent * basis.stride) return false;
  }
  for (const auto& k : basis.active)
    if (k.column >= lp.columns || (k.row >= basis.rows && k.row - basis.rows >= lp.columns))
      return false;

  // Use the detached shadow's own memory budget for a reverse index
  // and a uniqueness check on both sets. Preserve its original entries.
  error ignored{};
  if (!work.take(2 * c + old_pairs + pairs) ||
      !prior.shadow.resize(c + old_pairs + pairs, ignored)) return false;
  struct restore_extent {
    buffer<size_t>& shadow;
    size_t count;
    ~restore_extent() { error ignored{}; shadow.resize(count, ignored); }
  } restore{prior.shadow, c};
  size_t seen{}, old_seen{};
  for (size_t j = 0; j < c; ++j) {
    const auto src = prior.shadow[j], dst = shadow[j];
    if (!dst) {
      if (src) return false;
      continue;
    }
    if (dst <= n || dst >= rows - 1 || (dst - n) % 2 != 1) return false;
    auto& used = prior.shadow[c + old_pairs + (dst - n - 1) / 2];
    if (used) return false;
    used = 1;
    ++seen;
    if (!src) continue;
    if (src <= count || src >= basis.rows - 1 || (src - count) % 2 != 1) return false;
    auto& slot = prior.shadow[c + (src - count - 1) / 2];
    if (slot) return false;
    slot = dst;
    ++old_seen;
  }
  if (seen != pairs || old_seen != old_pairs || !work.take(p)) return false;
  for (auto& key : basis.active) {
    auto& row = key.row;
    if (row < count) row = mapping[row];
    else if (row == count) row = n; // penalty
    else if (row < basis.rows) {
      const auto offset = row - count - 1;
      row = prior.shadow[c + offset / 2] + offset % 2;
    } else row = rows + (row - basis.rows); // slack
  }
  basis.primitives = n;
  basis.rows = rows;
  basis.owner = &lp;
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
