#pragma once

#include "topology_family.hpp"
#include <ogi/io/json_writer.hpp>

namespace matsen::family {

// Suffix equivalence preserves distinct counts and support. Its compressed
// labels cannot serve as physical-parent witnesses for the B2 proof.
struct suffix_stats {
  uint64_t incoming_edges{}, column_entries{}, address_comparisons{}, suffix_comparisons{};
  uint64_t relation_entries{}, owner_visits{}, strict_drops{}, equivalent_swaps{};
  uint64_t planned_partitions{}, skipped_partitions{}, peak_plan_bytes{}, planning_work{};

  void write(ogi::io::json_writer& j) const noexcept {
    j.key("suffix").object()
        .field("incoming_edges", incoming_edges)
        .field("column_entries", column_entries)
        .field("address_comparisons", address_comparisons)
        .field("suffix_comparisons", suffix_comparisons)
        .field("relation_entries", relation_entries)
        .field("owner_visits", owner_visits)
        .field("strict_drops", strict_drops)
        .field("equivalent_swaps", equivalent_swaps)
        .field("planned_partitions", planned_partitions)
        .field("skipped_partitions", skipped_partitions)
        .field("peak_plan_bytes", peak_plan_bytes)
        .field("planning_work", planning_work)
        .end();
  }
};

bool compile_suffix_counts(const family_graph&, bool support, memory_budget&, topology_bound_meter&,
                           family_circuit&, suffix_stats&, error&) noexcept;

}  // namespace matsen::family
