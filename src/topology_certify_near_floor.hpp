#pragma once

#include "topology_certify_network.hpp"

namespace matsen {

struct topology_near_floor_limits {
  topology_network_limits catalogue{35'000, 250'000, 20'000, 12, 10, 50'000};
  size_t vertices{256}, families{20'000}, edge_sets{2'500'000}, shapes{400'000};
  size_t factor_rows{80'000}, scopes{64}, dpll_states{4096};
  // Test one or two required cuts on each occurrence graph before
  // generating its spanning trees. The unfiltered visitor is unchanged.
  bool cut_basis{};
};

enum class topology_near_floor_cap : uint8_t {
  none, score_range, vertices, catalogue, families, edge_sets, shapes, factor_rows, scopes, dpll,
};

struct topology_near_floor_report {
  topology_near_floor_cap cap{};
  topology_network_cap catalogue_cap{};
  size_t catalogue_vertices{}, prefixes{}, families{}, edge_sets{}, shapes{};
  size_t repeated_families{}, symbolic_states{}, shared_vetoes{}, scoped_checks{};
  bool catalogue_complete{}, complete{}, retained{};
  size_t basis_families{}, basis_max_unpinned{}, basis_assignments{}, basis_ranks{};
  size_t basis_vetoes{}, basis_singles{}, basis_pairs{};
};

// Views are valid only during the call to the visitor. The named masks have
// mask_words low-word-first lanes per vertex, including the final UA rank.
// A child side contains every fixed attachment away from the UA. Its tag
// is 0 for no clone, 1 for the first, 2 for the second, or 3 for both. The
// variable contribution is respectively empty, X, free_names minus X, or
// all of free_names. X is shared by every side in the same shape.
struct topology_near_floor_shape {
  uint64_t score{};
  size_t vertices{}, names{}, mask_words{}, root{};
  size_t first_clone{SIZE_MAX}, second_clone{SIZE_MAX};
  const uint64_t* genomes{};
  const size_t* parents{};
  const size_t* order{};
  const uint64_t* groups{};
  const uint64_t* sides{};
  const uint64_t* free_names{};
  const uint8_t* tags{};
};

using topology_near_floor_visit =
  bool (*)(void*, const topology_near_floor_shape&, bool& retained, error&) noexcept;

// Enumerate a covering family for minima of fixed named topologies. The
// caller supplies a completed projection census and a proved intrinsic floor
// for exactly its original columns. The admitted scores are floor and
// floor+1. A callback can intentionally end visitation by marking retained.
// Only complete means exhausted.
bool visit_topology_near_floor(const topology_counted_block&, size_t width, uint64_t checked_floor,
                               uint64_t score, memory_budget&, topology_bound_meter&,
                               topology_near_floor_report&, topology_near_floor_visit, void*, error&,
                               topology_near_floor_limits = {}) noexcept;

enum class topology_near_floor_outcome : uint8_t { open, excluded, relaxed_survivor };

// Test an inclusive range whose bounds hold in every supplied named scope.
// Required cuts must be compatible with every positive side. Forbidden cuts
// may not equal a positive side. Zero refinements otherwise remain relaxed.
// Thus excluded is a proof and relaxed_survivor confers no attainment.
bool check_topology_near_floor(const topology_counted_block&, size_t width, uint64_t checked_floor,
                                uint64_t minimum, uint64_t maximum, const topology_network_scope*,
                                size_t scope_count, memory_budget&, topology_bound_meter&,
                                topology_near_floor_report&, topology_near_floor_outcome*, error&,
                                topology_near_floor_limits = {}) noexcept;

} // namespace matsen
