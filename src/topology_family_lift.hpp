#pragma once

#include "topology_family_commands.hpp"

namespace matsen::larch3::family_commands {

struct lift_stats {
  uint64_t tuple_limit{}, partitions{}, candidates{}, nodes{}, edges{}, slots{}, choices{}, targets{},
      local_unique{}, local_double{}, local_multiple{}, self_tuples{}, cross_tuples{}, component_tuples{};
  const char* fallback{};
  void write(json_writer& j) const noexcept {
    j.key("lift").object()
        .field("verified", !fallback)
        .field("fallback", fallback ? fallback : "")
        .field("tuple_limit", tuple_limit)
        .field("partitions", partitions)
        .field("candidates", candidates)
        .field("nodes", nodes)
        .field("edges", edges)
        .field("slots", slots)
        .field("choices", choices)
        .field("targets", targets)
        .field("self_tuples", self_tuples)
        .field("cross_tuples", cross_tuples)
        .field("component_tuples", component_tuples)
        .field("local_unique", local_unique)
        .field("local_double", local_double)
        .field("local_multiple", local_multiple)
        .end();
  }
};

// Build a liftable display grammar. If its expansion or the synchronized
// charts exceed their tuple cap, fall back to suffix counting. On success
// return the independent synchronized root for the circuit check.
bool compile_lift(run&, const family_graph&, family_circuit&, lift_stats&, family_totals&) noexcept;

}  // namespace matsen::larch3::family_commands
