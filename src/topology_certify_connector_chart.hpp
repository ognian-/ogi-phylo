#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::topology_certify_detail {

struct topology_connector_candidate { uint64_t genome{}, components{}; };

struct topology_connector_chart_report {
  uint64_t work{}, mask_covers{}, mask_connected{}, assignments{}, neighbor_tests{};
  bool complete{}, excluded{};
};

// Every unseen unit neighbor of an observed component occurs once in the
// catalog, with its packed two-bit genome and complete component contact set.
// The proved minimum number of neighbors covering all components is minimum.
// At that cutoff all selected unseen vertices touch an observed component.
// A complete result either finds such a connected selection or excludes it.
// On a resource stop the caller retains its previously proved cover floor.
bool prove_topology_connector_chart(const topology_connector_candidate*, size_t count,
                                    uint64_t all_components, uint64_t minimum,
                                    memory_budget&, topology_bound_meter&,
                                    topology_connector_chart_report&, error&) noexcept;

} // namespace matsen::topology_certify_detail
