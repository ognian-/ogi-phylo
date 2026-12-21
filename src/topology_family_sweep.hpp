#pragma once

#include "topology_family_priced.hpp"

namespace matsen::larch3::family_commands {

// Evaluate pair forecasts on a held-out set of original seed lineages.
// Every rejection has a fresh price under the actual receiving constraints.
bool sweep_pairs(priced_extension&) noexcept;

}  // namespace matsen::larch3::family_commands
