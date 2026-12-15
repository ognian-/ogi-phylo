#pragma once

#include <larch3/topology_certify.hpp>

namespace matsen {

// Optional producer scratch. Keep the top two original proposals per
// width without copying the counted proof or changing its tie order.
struct topology_width_candidates {
  struct entry {
    buffer<topology_projected_block> blocks;
    uint64_t counted{};
  };
  entry by_width[topology_projected_block::capacity + 1]{}, runners[topology_projected_block::capacity + 1]{};
  size_t primary{};
};

// Null means the sealed incumbent won. On a stop keep the strongest fully
// measured alternative. No pricing result is itself a certificate.
bool select_topology_width(topology_bound_input, topology_width_candidates&,
                           uint64_t incumbent, memory_budget&, topology_bound_meter&,
                           topology_width_candidates::entry*& selected, error&) noexcept;

// Every candidate is a proof over the same original basis. Keep the
// strongest sealed candidate even when a later search exhausts its cap.
bool prove_topology_multiblock(topology_bound_input, uint64_t singleton_floor,
                              const buffer<topology_projected_block>& supplied,
                              const uint64_t* scores, topology_incumbent_kind witness,
                              memory_budget&, topology_bound_meter&, topology_multiblock_certificate&,
                              topology_multiblock_report&, error&,
                              topology_width_candidates* = nullptr, bool seal_prefix = false) noexcept;

} // namespace matsen
