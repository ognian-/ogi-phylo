#pragma once

#include "topology_certify_reprice.hpp"

namespace matsen::topology_certify_detail {

struct topology_unit_owner {
  size_t weighted_row{SIZE_MAX}, site_offset{}, site_count{};
  uint64_t floor{};
};

struct topology_unit_owners {
  buffer<topology_unit_owner> owners;
  buffer<uint64_t> sites;
  uint64_t floor{};
  bool available{};
  explicit topology_unit_owners(memory_budget& m) noexcept : owners{m}, sites{m} {}
};

// Reconstruct the unconditioned original-coordinate charges of a checked
// weighted slate. An overlap, nonunit coefficient or fractional owner
// leaves this special partition unavailable. Residual active sites are
// individual owners with weighted_row == SIZE_MAX.
bool collect_topology_unit_owners(const topology_reprice_input&, memory_budget&, topology_bound_meter&,
                                  topology_unit_owners&, error&) noexcept;

struct topology_one_spend_limits {
  size_t owners{256}, projections{2}, vertices{150000}, prefixes{90000}, supports{2000};
};

struct topology_one_spend_result {
  uint64_t cutoff{}, lower{}, ledger{};
  size_t owners{}, tested{}, direct_excluded{}, priced_excluded{}, bridge_excluded{};
  size_t projections{}, vertices{}, supports{}, exact_graphs{}, repeated_graphs{}, open{};
  bool available{}, complete{}, excluded{};
};

// The supplied scope must cover every tree through input.cutoff. The prior
// checked lower removes the zero-spend arm. Any other unresolved arm
// preserves the prior endpoint, including unsupported connector cases.
bool prove_topology_one_spend(const topology_reprice_input&, topology_reprice_scope, uint64_t checked_lower,
                              memory_budget&, topology_bound_meter&, topology_one_spend_result&,
                              error&, topology_one_spend_limits = {}) noexcept;

} // namespace matsen::topology_certify_detail
