#pragma once

#include "topology_family_priced.hpp"

namespace matsen::larch3::family_commands {

// Recount a pinned unconditional continuation. Only the upper bound on the
// number of global optima can use substitutions across different boxes.
bool blocks(priced_extension&) noexcept;

// Keep only boxes with at least one retained local response in every cut.
// The new masses count all candidates satisfying the extra requirements.
// They intentionally do not impose the full regional response grammar.
bool amended(priced_extension&, adaptive_inputs&) noexcept;

}  // namespace matsen::larch3::family_commands
