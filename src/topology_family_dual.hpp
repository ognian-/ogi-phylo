#pragma once

#include "topology_certify_verify.hpp"

namespace matsen::family {

struct dual_clade {
  // One-based representative, multiplicity, summed site price at the
  // report's scale, and the certified integer lower bound on omission.
  uint64_t site, weight, residual, omission;
};

struct dual_report {
  buffer<dual_clade> clades;
  buffer<uint64_t> masks;  // [clade * words + word], first leaf in the low bit
  buffer<uint64_t> sites;  // clade representatives in the same order
  size_t words{};
  uint64_t numerator{}, denominator{}, binary{}, tied{}, work{};
  explicit dual_report(memory_budget& m) noexcept : clades{m}, masks{m}, sites{m} {}
};

// Caller verifies the receipt, its observation and reference pins, and
// the feasible upper endpoint. The original columns must be in pin order.
bool dual(topology_bound_input input, uint64_t upper, const larch3::topology_site_prices&, memory_budget&,
          topology_bound_meter&, dual_report&, error&) noexcept;

}  // namespace matsen::family
