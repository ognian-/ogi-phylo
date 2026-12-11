#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::topology_certify_detail {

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
  bool complete{}, minimum_available{}, possible_available{}, target_excluded{};
};

// Enumerate all binary refinements of the required clades and reject those
// containing a forbidden clade. The score is conditional on the supplied
// scope, and only a completed case can exclude a target. The minimum does
// not grant witness authority or report an assigned UA cost.
bool prove_topology_refinements(topology_bound_input, topology_refinement_scope, uint64_t target,
                               memory_budget&, topology_bound_meter&, topology_refinement_report&,
                               error&) noexcept;

// Converts one-based original binary sites to non-reference cut masks.
// Rows have input.leaves / 64 + 1 words, with the UA and padding bits zero.
bool topology_refinement_site_masks(topology_bound_input, const uint64_t* sites, size_t count,
                                    memory_budget&, topology_bound_meter&, buffer<uint64_t>&,
                                    error&) noexcept;

} // namespace matsen::topology_certify_detail
