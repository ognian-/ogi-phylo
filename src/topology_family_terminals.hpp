#pragma once

#include "topology_family_adaptive.hpp"

namespace matsen::larch3::family_commands {

// Inherit only the terminal masks of a previously verified disjoint run.
// Each new seed is keyed by its box ID, with its original seed in origins.
// The caller recomputes all masses from these masks.
bool read_terminals(run&, string_view result_json, size_t tips, uint64_t ceiling,
                    adaptive_inputs& seeds, buffer<size_t>& origins) noexcept;

// Both continuations include schedule.tsv and local.tsv in the pin.
// Version 2 also authenticates passes.tsv, conditional.tsv and inside.tsv.
// The schedule maps each inherited box back to its original A7 seed.
bool read_continuation(run&, string_view result_json, size_t tips, uint64_t ceiling,
                       adaptive_inputs& seeds, buffer<size_t>& origins) noexcept;

}  // namespace matsen::larch3::family_commands
