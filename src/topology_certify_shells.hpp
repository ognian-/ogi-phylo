#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::topology_certify_detail {

// Strictly increasing one-based original coordinates. A zero third
// coordinate denotes a pair. No site can belong to two groups.
struct topology_shell_group {
  uint64_t left{}, right{}, third{};
};

struct topology_shell_report {
  uint64_t distinct{}, shells{}, retained_lower{}, singleton_floor{}, pairs{}, triangles{};
  uint64_t complement_lower{}, lower{}, radii{};
  bool complete{};
};

// The strictly increasing complement determines both sides of the partition.
// The recipe reconstructs every retained projection, including the fixed UA,
// and recomputes the same greedy packings in lexicographic genotype order.
// On failure no endpoint is published. Optional exposure is a proposal-only
// count for each original site (zero-based array), valid only on success.
bool prove_topology_shells(topology_bound_input, const uint64_t* complement, size_t count,
                          const topology_shell_group* groups, size_t group_count, uint64_t radius_limit,
                          memory_budget&, topology_bound_meter&, topology_shell_report&, error&,
                          buffer<uint64_t>* exposure = nullptr) noexcept;

bool select_topology_shell_groups(topology_bound_input, const uint64_t* complement, size_t count,
                                  memory_budget&, topology_bound_meter&, buffer<topology_shell_group>&,
                                  error&) noexcept;

// Propose returning some complementary sites to the retained projection.
// The caller must rebuild the groups and prove the resulting partition.
bool propose_topology_shell_restoration(topology_bound_input, const uint64_t* complement, size_t count,
                                        const topology_shell_group*, size_t group_count,
                                        memory_budget&, topology_bound_meter&, buffer<uint64_t>&,
                                        error&) noexcept;

} // namespace matsen::topology_certify_detail
