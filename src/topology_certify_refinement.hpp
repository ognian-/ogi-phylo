#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::topology_certify_detail {

inline constexpr size_t topology_refinement_chart_arity = 16;

// Each row names the side of a cut that excludes the fixed reference.
// The caller establishes scope authority for the target before using a result.
struct topology_refinement_scope {
  const uint64_t* required{};
  size_t required_count{};
  const uint64_t* forbidden{};
  size_t forbidden_count{};
  size_t words{};
};

struct topology_refinement_report {
  uint64_t minimum{}, possible{}, tested{}, feasible{}, maximum_arity{}, active_columns{};
  uint64_t subsets{}, joins{}, profiles{}, skipped_regions{}, local_exclusion{};
  bool complete{}, minimum_available{}, possible_available{}, target_excluded{};
  bool chart{};
};

enum class topology_refinement_method : uint8_t { automatic, chart };

// Named leaves have ranks [0,n). Join i makes node n+i from earlier
// nodes. The final node is the child of the fixed UA (leaf 0 if n=1).
struct topology_refinement_join { size_t left{}, right{}; };

// Test all binary refinements avoiding the forbidden clades. Small cases
// enumerate; larger cases share responses across local subsets and only
// retain candidates that can satisfy the cutoff. The report's available
// minimum is attained in the supplied scope and includes the fixed UA
// edge. A complete chart with no minimum proves exclusion at the cutoff.
// Optional traceback returns n-1 joins when a minimum is available on
// success. The buffer is cleared on failure or absence of an attainment.
bool prove_topology_refinements(topology_bound_input, topology_refinement_scope, uint64_t target,
                               memory_budget&, topology_bound_meter&, topology_refinement_report&,
                               error&, topology_refinement_method = topology_refinement_method::automatic,
                               buffer<topology_refinement_join>* traceback = nullptr) noexcept;

// Converts one-based original binary sites to non-reference cut masks.
// Rows have input.leaves / 64 + 1 words, with the UA and padding bits zero.
bool topology_refinement_site_masks(topology_bound_input, const uint64_t* sites, size_t count,
                                    memory_budget&, topology_bound_meter&, buffer<uint64_t>&,
                                    error&) noexcept;

} // namespace matsen::topology_certify_detail
