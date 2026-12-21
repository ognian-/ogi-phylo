#pragma once

#include "topology_family_priced.hpp"

namespace matsen::larch3::family_commands {

// Rebuild the complementary response panels and condition their count
// bounds on disjoint required subtrees of a common cut.
bool nested(priced_extension&) noexcept;

}  // namespace matsen::larch3::family_commands
