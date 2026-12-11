#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::topology_certify_detail {

struct topology_complement_component {
  static constexpr size_t capacity = 6;
  uint64_t sites[capacity]{};
  uint64_t genotypes{}, hamming_components{}, singleton_floor{}, local_cover{}, connector_floor{}, surplus{};
  size_t count{};
  bool one_connector{};
};

struct topology_complement_report {
  uint64_t singleton_floor{}, cover_floor{}, surplus{}, lower{};
  uint64_t groups{}, conflict_edges{}, components{}, checked_projections{};
  bool complete{};
};

// A complete proof replaces local exact cover charges on disjoint whole
// components. No forced splits or retained-column payments enter this solve.
bool prove_topology_complement_components(topology_bound_input, const uint8_t* included, memory_budget&,
                                          topology_bound_meter&, buffer<topology_complement_component>&,
                                          topology_complement_report&, error&) noexcept;

} // namespace matsen::topology_certify_detail
