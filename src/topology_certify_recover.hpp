#pragma once

#include "topology_certify_counter.hpp"

namespace matsen::larch3::topology_receipt_detail {

// Per call, in full bank coordinates. exact and restored count newly
// activated rows, hits counts distinct live points, and dependencies
// counts additional primitive ingredients. No field grants proof credit.
struct recovery_report {
  uint64_t scanned{}, dormant{}, exact{}, hits{}, priced{}, restored{}, dependencies{}, work{};
};

// Call after shifting cut ordinals and protecting the warm slate and basis.
// Restore *all* dormant exclusions of integer points still feasible in the
// active bank. Then optionally restore up to price_limit further violations
// of the supplied binary64 LP prices. The point mask is left to filter().
// Both bank and recipe must have been checked and aligned by reconstruction.
// Failure leaves keep unchanged and reports only the work spent.
bool recover_dormant(const hybrid_bank&, const wide_recipe&, const counter_points&,
                     const hybrid_repack* fit, buffer<uint8_t>& keep, size_t price_limit,
                     recovery_report&, memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
