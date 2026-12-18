#pragma once

#include "topology_certify_hybrid_math.hpp"
#include "topology_certify_structure.hpp"
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3::topology_receipt_detail {

struct rotation_report {
  // peak_sites counts coordinates owned by blocks with nonzero
  // occurrence prices. changed counts blocks and rotated counts moves.
  uint64_t disputed{}, screened{}, scored{}, rotated{}, changed{}, before{}, after{}, peak_sites{};
};

// Propose up to rotations disjoint exchanges of original site coordinates.
// The prices come from one checked native partition, ordered as in bank.
// Only the rebuilt structure supplies proof premises. No imported prices
// or ordinal occurrence matches survive the rotation.
bool rotate_structure(topology_bound_input, const topology_structure_bank&, const hybrid_bank&,
                      const buffer<double>& prices, size_t rotations, uint64_t seed,
                      memory_budget&, topology_bound_meter&, topology_structure_bank& donor,
                      rotation_report&, error&) noexcept;

// Standard PLAN2, without automatic discovery. A fresh certification run
// independently constructs and verifies the new opening on the same input.
bool write_rotation_plan(ogi::io::byte_sink, const topology_structure_bank&,
                         topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
