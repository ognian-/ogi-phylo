#pragma once

#include "topology_family.hpp"
#include <ogi/io/byte_sink.hpp>
#include <ogi/io/json_writer.hpp>

namespace matsen::family {

// A context trace describes a named-display automaton. It cannot witness
// physical routes. A capped planner emits only the B15 fallback marker.
struct context_stats {
  bool generators{}, fallback{};
  uint64_t raw{}, probes{}, boolean_peak{}, removed{}, grouped{}, transitions{};
  uint64_t inside_work{}, outside_work{}, arithmetic_work{};
  void write(ogi::io::json_writer& j) const noexcept {
    j.key("contexts").object()
        .field("generators", generators)
        .field("fallback", fallback)
        .field("raw", raw)
        .field("boolean_peak", boolean_peak)
        .field("probes", probes)
        .field("removed", removed)
        .field("grouped", grouped)
        .field("transitions", transitions)
        .field("inside_work", inside_work)
        .field("outside_work", outside_work)
        .field("arithmetic_work", arithmetic_work)
        .end();
  }
};
bool compile_context_counts(const family_graph&, bool support, bool generators, memory_budget&,
                            topology_bound_meter&, family_circuit&, context_stats&, ogi::io::byte_sink,
                            error&) noexcept;

}  // namespace matsen::family
