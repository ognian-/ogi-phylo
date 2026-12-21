#pragma once

#include "topology_family_adaptive.hpp"

namespace matsen::larch3::family_commands {

// Inherit only the terminal masks of a previously verified disjoint run.
// Each new seed is keyed by its box ID, with its original seed in origins.
// The caller recomputes all masses from these masks.
bool read_terminals(run&, string_view result_json, size_t tips, uint64_t ceiling,
                    adaptive_inputs& seeds, buffer<size_t>& origins) noexcept;

// Optional historical forecasts use the same pinned trial bytes as
// the reader. A row is evidence for ranking only, never for pruning.
struct paired_history {
  struct observation {
    uint64_t origin;
    size_t begin;
    unsigned occupied, rejected;
  };
  buffer<observation> rows;
  buffer<uint64_t> masks;
  uint64_t capture{};
  explicit paired_history(memory_budget& m) noexcept : rows{m}, masks{m} {}
};

// Both continuations include schedule.tsv and local.tsv in the pin.
// Version 2 also authenticates passes.tsv, conditional.tsv and inside.tsv.
// The schedule maps each inherited box back to its original A7 seed.
bool read_continuation(run&, string_view result_json, size_t tips, uint64_t ceiling,
                       adaptive_inputs& seeds, buffer<size_t>& origins,
                       paired_history* history = nullptr) noexcept;

}  // namespace matsen::larch3::family_commands
