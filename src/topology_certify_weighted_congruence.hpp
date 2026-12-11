#pragma once

#include "topology_certify_weighted.hpp"

namespace matsen {

// Finds and replays a parity contradiction in the exact integer score face
// shared by these slates. Publishes output only after a contradiction checks.
bool find_topology_weighted_parity(const topology_weighted_bank&, const topology_weight_slate_view*, size_t,
                                  buffer<topology_weight_congruence>&, uint64_t& excluded,
                                  memory_budget&, topology_bound_meter&, error&) noexcept;

// Try the current sealed slate, preserving it on a cap or a failed search.
bool strengthen_topology_weighted_parity(topology_weighted_certificate&, topology_weighted_report&,
                                        memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen
