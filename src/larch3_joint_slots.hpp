#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::larch3 {

// Observation for the reduced slot pilot. The last literal is the purchased
// donor. All earlier literals (including source) form the installed context.
// The scalar is a forecast bucket on one pinned basis, never proof evidence.
bool joint_slots(const char* source, const char* const* donors, size_t count,
                 memory_budget&, topology_bound_meter&, uint64_t& signal, error&) noexcept;

} // namespace matsen::larch3
