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

// Probe both values of the predicate "this partition is perfect". Carry
// the resulting necessities into later rounds until no value is excluded.
// If supplied, perfect_sites receives newly established binary supports
// in discovery order, one representative original coordinate per group.
// In this mode a contradiction fails instead of producing usable clades.
bool joint(topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
           const plan_prices& price, memory_budget&, topology_bound_meter&, ogi::io::byte_sink,
           error&, buffer<uint64_t>* perfect_sites = nullptr,
           buffer<uint64_t>* forbidden_sites = nullptr) noexcept;

}  // namespace matsen::family
