#pragma once

#include "topology_bound_internal.hpp"
#include <larch3/topology_certify.hpp>

namespace matsen::topology_certify_detail {

// Original-coordinate groups, with the fixed reference at bit index leaves.
// A residual solve may remove weights after a disjoint block or paid split.
struct conflict_basis {
  size_t leaves{}, state_words{}, graph_words{};
  buffer<uint64_t> masks;
  buffer<topology_bound_detail::partition> groups;
  buffer<uint64_t> capacities;
  buffer<uint64_t> site_group; // Inactive/excluded positions are UINT64_MAX.
  buffer<uint64_t> conflicts;
  uint64_t distinct_floor{}, conflict_tests{}, conflict_edges{};
  bool groups_complete{}, graph_complete{};

  explicit conflict_basis(memory_budget& memory) noexcept
      : masks{memory, true}, groups{memory, true}, capacities{memory, true},
        site_group{memory, true}, conflicts{memory, true} {}
};

struct cover_result {
  uint64_t lower{}, compatible_weight_upper{}, branches{};
  bool complete{};
};

bool build_conflicts(topology_bound_input, const uint8_t* included, conflict_basis&,
                     memory_budget&, topology_bound_meter&, error&) noexcept;
bool weighted_cover(const conflict_basis&, const uint64_t* weights, memory_budget&,
                     topology_bound_meter&, cover_result&, error&, uint64_t sufficient = 0) noexcept;

bool certify_blocks(const conflict_basis&, const topology_certify_proposals&, memory_budget&,
                    topology_bound_meter&, buffer<topology_block_receipt>&,
                    buffer<uint64_t>& remaining, error&) noexcept;

// Reuse fixed-UA bitset representation and canonical grouping from the
// existing cheap bound. Masks and mappings retain original coordinates.
bool prepare_conflict_partitions(topology_bound_input, const uint8_t* included,
                                 buffer<topology_bound_detail::partition>&, buffer<uint64_t>&,
                                 topology_bound_report&, topology_bound_meter&, error&) noexcept;
bool group_conflict_partitions(const topology_bound_detail::partition*, size_t count,
                               conflict_basis&, memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::topology_certify_detail
