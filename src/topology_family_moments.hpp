#pragma once

#include "topology_family_commands.hpp"

namespace matsen::larch3::family_commands {

// Replayable raw and signature-folded route moments. A nonempty root
// certifies the number of distinct trees. An empty root calls for the
// physical-parent counter. The tuple cap applies per graph and order.
bool route_moments(run&, const family_graph&, family_totals& shapes) noexcept;

}  // namespace matsen::larch3::family_commands
