#pragma once

#include "topology_family_adaptive.hpp"

namespace matsen::larch3::family_commands {

// Base and all live family masses must be verified nonzero counts in
// totals. Append unanimous decisions in the base question order after
// the corresponding base masks. The two output buffers are replaced.
bool common_clades(run& job, topology_bound_input input, const joint_state& state,
                   symbolic_masks required, symbolic_masks forbidden, natural base,
                   const adaptive_inputs& live, family_math& totals, buffer<uint64_t>& out_required,
                   buffer<uint64_t>& out_forbidden, byte_sink sink) noexcept;

}  // namespace matsen::larch3::family_commands
