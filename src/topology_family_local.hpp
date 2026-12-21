#pragma once

#include "topology_family_commands.hpp"

namespace matsen::larch3::family_commands {

// Diagnostic for one verified nonempty box. The subtree stem is attached
// directly to the reference. Its score cannot be used to exclude the box.
bool local_chart(run&, topology_bound_input, symbolic_masks required, symbolic_masks banned,
                 size_t box, byte_sink) noexcept;

}  // namespace matsen::larch3::family_commands
