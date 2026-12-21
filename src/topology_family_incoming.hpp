#pragma once

#include "topology_family_local.hpp"

namespace matsen::larch3::family_commands {

inline constexpr char parents_header[] =
    "source\tprofile\tscore\ttrees\tstatus\tdominator\tgap\tmax_advantage\tparent_edits\n";
inline constexpr char response_header[] =
    "source\tnode\tmask\tscore\ttrees\tprofile\tleft\tright\n";

// For each root class, either exhibit a concrete parent at which it
// minimizes total cost, or exclude every parent by strict inequalities.
// The surviving union is local. A witness need not occur in the exterior.
bool parent_witnesses(conditional_cache&, conditional_cache::entry&) noexcept;

// Local tip ranks and clade masks are dense. Keep every variable column,
// including singleton supports whose preferred entry states can vary.
bool incoming_profiles(conditional_cache&, topology_bound_input local, symbolic_masks required,
                       symbolic_masks banned, conditional_cache::entry&, uint64_t& joins) noexcept;

// Independent minimum-palette relaxation on the outside, without the stem.
bool exterior_response(run&, topology_bound_input, const symbolic_result&, size_t region,
                       buffer<uint8_t>& states, uint64_t& base) noexcept;

// Same palette relaxation inside a single clade, with the stem open.
bool clade_response(run&, topology_bound_input, const symbolic_result&, size_t region,
                    buffer<uint8_t>& states, uint64_t& base) noexcept;

}  // namespace matsen::larch3::family_commands
