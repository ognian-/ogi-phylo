#pragma once

#include <ogi_phylo/dag_fitch_chart.hpp>
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/sampling.hpp>

namespace ogi_phylo::larch3 {

struct native_dag_chart_policy {
  // All six numerical core bounds must be positive and finite; zero is invalid.
  dag_fitch_chart_limits limits{.max_work=100000000,.max_combinations=100000,
    .max_states=100000,.max_patterns=100000};
  // Zero computes a value only; one permits a single owned checked winner.
  // A retained session has ONE admitted finish attempt, including failure.
  uint64_t max_outputs{1};
};
enum class native_dag_chart_outcome : uint8_t {
  unavailable, exact_score_only, exact_witness, incomplete_witness,
  incomplete_no_witness, invalid, unsupported
};
struct native_dag_chart_budget {
  uint64_t limit_bytes{},current_bytes{},peak_bytes{},scratch_peak_bytes{};
  uint64_t allocations{},tracked_copy_bytes{};
};
struct resident_native_dag_chart_report {
  native_dag_chart_policy policy{};
  native_dag_chart_outcome outcome{native_dag_chart_outcome::unavailable};
  dag_fitch_chart_metrics chart{};
  dag_fitch_chart_witness_metrics materialization{};
  sampling_validation_metrics embedding{};
  fitch_metrics reassignment{};
  fitch_validation_metrics verification{};
  native_dag_chart_budget controller{},scratch{},working{},output{};
  uint64_t reserved_bytes{},total_ns{};
  uint32_t source_slot{__UINT32_MAX__},output_slot{__UINT32_MAX__};
  uint64_t source_generation{},output_generation{};
  bool attempted{},score_available{},source_verified{},reassigned{},verified{},published{},cancelled{};
};

} // namespace ogi_phylo::larch3
