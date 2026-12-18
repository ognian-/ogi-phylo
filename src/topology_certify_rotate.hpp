#pragma once

#include "topology_certify_hybrid_math.hpp"
#include "topology_certify_structure.hpp"
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3::topology_receipt_detail {

struct wide_recipe;
struct rotation_costs {
  const topology_weighted_bank& weights;
  const wide_recipe& rows;
  bool directional{};
  bool portable{};
};

struct rotation_report {
  // peak_sites counts coordinates owned by blocks with nonzero
  // occurrence prices. changed counts blocks and rotated counts moves.
  uint64_t disputed{}, screened{}, scored{}, rotated{}, changed{}, before{}, after{}, peak_sites{};
  // Selective diagnostics describe the winner or best rejected finalist.
  // left/right are the original one-based sites, zero if none was tested.
  uint64_t evaluated{}, rejected_floor{}, rejected_loss{};
  uint64_t lost_rows{}, lost_cuts{}, lost_n{}, lost_d{}, split_ppm{}, left{}, right{};
  // Return probes run against the original bank. Rescue probes run
  // against the changed partition. A zero denominator means no result.
  uint64_t return_rows{}, return_pivots{}, return_work{}, return_n{}, return_d{}, return_hits{};
  uint64_t return_ties{}, return_paid{}, return_limited{}, rejected_return{}, directional_rows{};
  uint64_t rescue_attempts{}, rescue_hits{}, rescue_work{}, rescue_n{}, rescue_d{}, rescue_limited{};
  uint64_t portable_tested{}, portable_offered{}, portable_width{}, portable_work{}, portable_limited{};
  uint64_t portable_violations{}, portable_paid{};
};

// Propose up to rotations disjoint exchanges of original site coordinates.
// The prices come from one checked native partition, ordered as in bank.
// Only the rebuilt structure supplies proof premises. No imported prices
// or ordinal occurrence matches survive the rotation. Supplying costs
// compares one exchange to retaining the original verified partition.
// Success with zero rotations then leaves donor unavailable.
bool rotate_structure(topology_bound_input, const topology_structure_bank&, const hybrid_bank&,
                      const buffer<double>& prices, size_t rotations, uint64_t seed,
                      memory_budget&, topology_bound_meter&, topology_structure_bank& donor,
                      rotation_report&, error&, const rotation_costs* costs = nullptr) noexcept;

// Standard PLAN2, without automatic discovery. A fresh certification run
// independently constructs and verifies the new opening on the same input.
bool write_rotation_plan(ogi::io::byte_sink, const topology_structure_bank&,
                         topology_bound_meter&, error&) noexcept;

// Append independently reconstructible site inequalities from the exchanged
// blocks to a fresh primitive menu. Rebuild all recipes before pricing.
bool append_rotation_connectors(topology_bound_input, const topology_structure_bank& original,
                                const topology_structure_bank& fresh, wide_recipe&,
                                memory_budget&, topology_bound_meter&, error&, bool portable = false) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
