#pragma once

#include <larch3/topology_certify.hpp>

namespace matsen {

// Ordered physical productions and their exact named-rank binding.
// The observation/reference digests pin the terminal data separately.
bool pin_topology_source(const graph&, topology_bound_input, const uint64_t* named_ids,
                         memory_budget&, topology_bound_meter&, ogi::sha256_digest&, error&) noexcept;

// Replay a compact root selection against the exact Source production pin
// and the independently checked original observation basis. The optional
// original-column profile has input.sites entries and is scratch until success.
bool replay_topology_attainment(const graph&, topology_bound_input, const uint64_t* named_ids,
                                 const topology_attainment_choice*, size_t count,
                                 const ogi::sha256_digest& source_pin,
                                 memory_budget&, topology_bound_meter&,
                                 uint64_t& total, uint64_t& ua, error&,
                                 uint64_t* original_scores = nullptr) noexcept;

} // namespace matsen
