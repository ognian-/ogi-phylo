#pragma once

#include "topology_family_boxes.hpp"

namespace matsen::larch3::family_commands {

// The caller pins a previously verified propagation. Only masks and
// exclusions are inherited. Every surviving family is counted afresh.
bool read_inherited(run&, string_view result_json, size_t tips, adaptive_inputs& seeds,
                    joint_pairs& clauses) noexcept;

}  // namespace matsen::larch3::family_commands
