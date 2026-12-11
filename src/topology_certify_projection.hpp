#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen {

// Propose a complement without granting any proof authority to fingerprints.
// A recoverable resource refusal returns success with usable=false, so the
// caller may try its cheaper coordinate-only strategy.
bool propose_topology_complement(topology_bound_input, bool reverse, memory_budget&,
                                 topology_bound_meter&, buffer<uint8_t>& complement,
                                 bool& usable, error&) noexcept;

// Sweep the full original-column order while preserving distinct projected
// fingerprints. A local work stop can retain a usable checked proposal prefix.
// Verify the resulting retained and complementary floors on the original rows.
bool propose_topology_complement_full(topology_bound_input, bool reverse, memory_budget&,
                                      topology_bound_meter&, buffer<uint8_t>& complement,
                                      bool& usable, error&) noexcept;

} // namespace matsen
