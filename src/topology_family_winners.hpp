#pragma once

#include "topology_family.hpp"

namespace matsen::family {

// Check every represented derivation for distinct named topology, required
// clades and declared score on 2 to 127 tips, using both mask words.
// Completeness and the global lower bound need separate proofs. On
// resource exhaustion the check is incomplete.
bool replay_winners(topology_bound_input, const buffer<forced_clade>&, const family_dag&, memory_budget&,
                    topology_bound_meter&, uint64_t& examined, error&) noexcept;

}  // namespace matsen::family
