#pragma once

#include <larch3/topology_certify.hpp>

namespace matsen {

// Every candidate is a proof over the same original basis. Keep the
// strongest sealed candidate even when a later search exhausts its cap.
bool prove_topology_multiblock(topology_bound_input, uint64_t singleton_floor,
                              const buffer<topology_projected_block>& supplied,
                              const uint64_t* scores, topology_incumbent_kind witness,
                              memory_budget&, topology_bound_meter&, topology_multiblock_certificate&,
                              topology_multiblock_report&, error&) noexcept;

} // namespace matsen
