#pragma once

#include "topology_family_adaptive.hpp"

namespace matsen::larch3::family_commands {

// result_json is the caller's verified RESULT.json, width is the number of tips.
// The external pin attests to coverage. The caller recounts each retained node.
bool read_seeds(run&, string_view result_json, size_t width, adaptive_inputs& seeds) noexcept;

}  // namespace matsen::larch3::family_commands
