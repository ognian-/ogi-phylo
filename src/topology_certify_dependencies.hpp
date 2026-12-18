#pragma once

#include "topology_certify_repack.hpp"
#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct dependency_source {
  const topology_structure_bank& structure;
  const topology_weighted_bank& weights;
  const wide_recipe& rows;
};

struct dependency_transfer {
  wide_recipe rows;
  buffer<hybrid_basis_index> binding;
  // Source flat row ordinal -> merged ordinal. blocks maps donor block
  // ordinals to target ordinals. SIZE_MAX denotes an unavailable entry.
  buffer<size_t> target_rows, donor_rows, blocks;
  size_t shared_blocks{}, dropped_bridges{}, dropped_incidence{}, dropped_cuts{}, dropped_other{};
  size_t connectors{};
  uint64_t duplicate_primitives{}, duplicate_cuts{}, retained_aliases{}, dedup_work{};

  explicit dependency_transfer(memory_budget& m) noexcept
      : rows{m}, binding{m, true}, target_rows{m, true}, donor_rows{m, true}, blocks{m, true} {}
};

// Both premise banks must be verified for the same observations and fixed
// reference. Keep target primitives and cuts in order, appending donor
// primitives before all cuts. Only target masses and basis hints survive.
// Optional deduplication reuses equal donor recipes after remapping,
// keeping distinct operands available for every imported dependency.
// The caller must rebuild the merged rows and cuts against the target,
// then recheck the packing. Failure leaves the destination unchanged.
bool transfer_dependencies(topology_bound_input, dependency_source target, dependency_source donor,
                           const buffer<hybrid_basis_index>* target_binding, memory_budget&,
                           topology_bound_meter&, dependency_transfer&, error&,
                           bool shapes_only = false, bool deduplicate = false) noexcept;

// Recover one complete warm slate on a larger reconstructed bank using
// the same column domain. A missing row clears the slate without failing.
// The caller must independently verify every packing, including this hint.
bool restore_selection(const hybrid_bank& packed, const wide_recipe& decoded,
                       const hybrid_bank& expanded, wide_recipe& rows, memory_budget&,
                       topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
