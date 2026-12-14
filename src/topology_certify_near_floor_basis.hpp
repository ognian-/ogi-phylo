#pragma once

#include "topology_certify_near_floor.hpp"

namespace matsen::topology_network_detail {

// Only the symbolic search constructs this view, after validating every
// named scope. A veto applies to the present occurrence graph only.
struct cut_basis_request {
  const topology_network_scope* scopes{};
  const topology_near_floor_outcome* outcomes{};
  size_t count{};
  topology_network_scope common{};
};

struct occurrence_view {
  const uint64_t* genomes{};
  const uint64_t* fixed{};
  const uint64_t* free_names{};
  size_t count{}, words{}, first_clone{}, second_clone{};
};

bool veto_cut_basis(const cut_basis_request&, occurrence_view, memory_budget&, topology_bound_meter&,
                    topology_near_floor_report&, bool& veto, error&) noexcept;

bool visit_filtered_near_floor(const topology_counted_block&, size_t width, uint64_t checked_floor,
                                uint64_t score, memory_budget&, topology_bound_meter&,
                                topology_near_floor_report&, topology_near_floor_visit, void*, error&,
                                topology_near_floor_limits, const cut_basis_request*) noexcept;

} // namespace matsen::topology_network_detail
