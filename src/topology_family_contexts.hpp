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
  bool stream{}, batch{};
  uint64_t omitted{}, skipped_columns{}, suffix_peak{}, suffix_before_eviction{}, suffix_retired{};
  uint64_t frontier_peak{}, suffix_allocated_peak{}, batches{};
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
        .field("arithmetic_work", arithmetic_work);
    if (stream || batch)
      j.field("stream_suffix", stream).field("batch_suffix", batch)
          .field("omitted_tables", omitted).field("skipped_columns", skipped_columns)
          .field("suffix_peak_bytes", suffix_peak).field("suffix_retired_bytes", suffix_retired)
          .field("suffix_allocated_peak", suffix_allocated_peak)
          .field("suffix_before_eviction", suffix_before_eviction)
          .field("frontier_peak_bytes", frontier_peak).field("evictions", batches);
    j.end();
  }
};
bool compile_context_counts(const family_graph&, bool support, bool generators, memory_budget&,
                            topology_bound_meter&, family_circuit&, context_stats&, ogi::io::byte_sink,
                            error&, bool stream = false, bool batch = false) noexcept;

}  // namespace matsen::family
