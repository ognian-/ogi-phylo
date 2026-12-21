#pragma once

#include "topology_family_local.hpp"

namespace matsen::larch3::family_commands {

// Local tip ranks and clade masks are dense. Keep every variable column,
// including singleton supports whose preferred entry states can vary.
bool incoming_profiles(conditional_cache&, topology_bound_input local, symbolic_masks required,
                       symbolic_masks banned, conditional_cache::entry&, uint64_t& joins) noexcept;

// Independent minimum-palette relaxation on the outside, without the stem.
bool exterior_response(run&, topology_bound_input, const symbolic_result&, size_t region,
                       buffer<uint8_t>& states, uint64_t& base) noexcept;

}  // namespace matsen::larch3::family_commands
