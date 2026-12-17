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
                           topology_width_candidates::entry*& selected, error&,
                           bool include_primary = false) noexcept;

// Keep the full portfolio for small instances, scale-oriented methods
// and budgets too small to check both a metric seed and a refinement.
constexpr bool topology_structure_starter(uint64_t leaves, uint64_t active_sites,
                                          uint64_t work_limit) noexcept {
  return leaves >= 128 && leaves <= 1024 && active_sites >= 1536 && work_limit >= 2'000'000'000;
}

// Both short portfolios need the same space and work to compare widths.
// Only automatic discovery without a grammar or supplied plan opts in.
constexpr topology_starter resolve_topology_starter(topology_starter requested, bool eligible) noexcept {
  if (!eligible || requested == topology_starter::classic) return topology_starter::classic;
  return requested == topology_starter::challenger ? topology_starter::challenger : topology_starter::early;
}

// Every candidate is a proof over the same original basis. Keep the
// strongest sealed candidate even when a later search exhausts its cap.
bool prove_topology_multiblock(topology_bound_input, uint64_t singleton_floor,
                              const buffer<topology_projected_block>& supplied,
                              const uint64_t* scores, topology_incumbent_kind witness,
                              memory_budget&, topology_bound_meter&, topology_multiblock_certificate&,
                              topology_multiblock_report&, error&,
                              topology_width_candidates* = nullptr, bool seal_prefix = false,
                              topology_starter starter = topology_starter::classic) noexcept;

} // namespace matsen
