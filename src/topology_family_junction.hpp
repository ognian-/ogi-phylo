#pragma once

#include "topology_family_local.hpp"

namespace matsen::larch3::family_commands {

inline constexpr string_view junction_header{
    "box\tsource\tcut\tprofile\ttrees\texterior\toutside\tlower\tlower_hits\tundominated\n"};

// Count the coherent refinements outside the cut, including the selected
// inside subtree and the fixed UA. cut is an index in tree.regions. If
// the projected chart would exceed its limits, publish no rows for this
// box and return cut == SIZE_MAX. No candidate loss is then claimed.
bool coupled_junction(conditional_cache&, const conditional_cache::entry&, const symbolic_result&,
                      size_t region, symbolic_masks banned, size_t box, byte_sink junction,
                      size_t& cut, uint64_t& junction_all, uint64_t& junction_kept) noexcept;

}  // namespace matsen::larch3::family_commands
