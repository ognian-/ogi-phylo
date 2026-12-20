#pragma once

#include "topology_family_plan.hpp"

#include <ogi/io/byte_sink.hpp>

namespace matsen::family {

// The caller verifies the packing and compulsory hierarchy for this
// ceiling. Test the distinct-state minimum at each remaining informative
// partition. Rejecting that minimum excludes the clade for binary sites.
bool target(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
            const plan_prices& price, memory_budget&, topology_bound_meter&, ogi::io::byte_sink,
            error&) noexcept;

}  // namespace matsen::family
