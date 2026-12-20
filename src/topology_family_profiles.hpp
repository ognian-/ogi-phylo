#pragma once

#include "topology_family_symbolic.hpp"

#include <ogi/io/byte_sink.hpp>

namespace matsen::family {

struct junction_profile {
  size_t begin{}, arity{}, local_sites{}, variable_units{}, bans{}, types{}, largest{};
  natural cells{}, residual{};  // Full mixed-radix box and named refinements avoiding local bans.
  bool free{};
};

struct profile_report {
  size_t words{}, active_sites{}, invariant_sites{}, free_regions{}, max_arity{}, max_types{}, max_group{},
      max_local{}, max_bans{};
  uint64_t constant{};
  natural max_cells{}, total_cells{}, residual{};
  buffer<junction_profile> rows;
  buffer<uint64_t> masks;  // Same region order and word width as the symbolic hierarchy.
  buffer<size_t> active;   // Zero-based original coordinates.
  buffer<size_t> group;    // Zero-based local exchangeability type, aligned with tree.children.
  explicit profile_report(memory_budget& m) noexcept : rows{m}, masks{m}, active{m}, group{m} {}
};

// A single symbolic hierarchy with its original named tip ranks.
bool profile_hierarchy(topology_bound_input, const symbolic_result&, symbolic_masks forbidden, family_math&,
                       memory_budget&, topology_bound_meter&, profile_report&, error&) noexcept;
// For comparing candidate hierarchies. Same classes, row cells, maxima and
// site statistics as profile_hierarchy. Omits total_cells and all residuals.
// The box size alone does not establish feasibility under the exclusions.
bool profile_boxes(topology_bound_input, const symbolic_result&, symbolic_masks forbidden, family_math&,
                   memory_budget&, topology_bound_meter&, profile_report&, error&) noexcept;
bool write_profiles(const profile_report&, family_math&, memory_budget&, topology_bound_meter&,
                    ogi::io::byte_sink, error&) noexcept;

}  // namespace matsen::family
