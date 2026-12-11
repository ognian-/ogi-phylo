#pragma once

#include <larch3/topology_certify.hpp>

namespace matsen {

struct topology_counted_block;

struct topology_projected_observations {
  const uint64_t* rows{};
  const uint64_t* names_to_row{};
  size_t distinct{};
  size_t names{};
};

enum class topology_structure_rule : uint8_t {
  bridge_crossing,
  split_opposite,
  split_crossing,
  network_repeat,
  network_pair
};

struct topology_structure_block {
  topology_projected_block block{};
  uint64_t lower{}, distinct{}, components{};
  uint64_t count_floor{}, metric_floor{}, network_exclusions{};
};

struct topology_structure_rank {
  size_t left{}, right{};
  uint64_t rank{};
};

struct topology_structure_clause {
  topology_structure_rule rule{};
  size_t left{}, right{};
  uint64_t left_debit{}, right_debit{};
  size_t left_cut{SIZE_MAX}, right_cut{SIZE_MAX};
};

// Hints have zero-based block indices. Supplied blocks keep their order;
// every uncovered active coordinate is appended as a singleton in increasing
// coordinate order. Named masks are fixed-width row-major arrays and exclude
// the reference rank. A split request addresses these rows by ordinal.
struct topology_structure_proposals {
  const topology_projected_block* blocks{};
  size_t block_count{};
  const topology_structure_rank* ranks{};
  size_t rank_count{};
  const topology_structure_clause* clauses{};
  size_t clause_count{};
  const uint64_t* cut_words{};
  size_t cut_count{};
  const uint64_t* floor_goals{};
  size_t floor_count{};
  uint64_t pair_limit{131072};
  uint64_t split_limit{96};
  uint64_t network_limit{12};
  bool automatic{true};
};

struct topology_structure_bank {
  buffer<topology_structure_block> blocks;
  buffer<topology_structure_rank> ranks;
  buffer<topology_structure_clause> clauses;
  buffer<uint64_t> cuts;
  uint64_t intrinsic{}, pairs_examined{}, split_cases_examined{}, catalogues_examined{};
  bool available{}, complete{}, rank_screen_complete{}, split_screen_complete{}, network_screen_complete{};

  explicit topology_structure_bank(memory_budget& m) noexcept
      : blocks{m}, ranks{m}, clauses{m}, cuts{m} {}
};

// Projected label arrays have the named ranks followed by the fixed reference.
// The rank is computed on the simple bipartite graph, with duplicate edges
// collapsed. An interruption grants no rank for the unfinished pair.
bool topology_incidence_rank(const uint64_t* left, size_t left_distinct,
                             const uint64_t* right, size_t right_distinct, size_t names,
                             memory_budget&, topology_bound_meter&, uint64_t& rank, error&) noexcept;

// Recheck all admitted rows on the same original coordinate partition. A work
// or storage stop can leave a completed intrinsic bank and the earlier sealed
// obligations. Numeric hint values request a check and carry no authority.
bool build_topology_structure(topology_bound_input, const topology_structure_proposals&,
                              memory_budget&, topology_bound_meter&, topology_structure_bank&,
                              error&) noexcept;

// Price one complete named split case on one previously checked block. The
// cut is oriented away from the reference and contains ceil((leaves+1)/64)
// words. This is a scoped lower bound on that block, including its initial
// intrinsic floor, and can be used without other split assumptions.
bool price_topology_structure_cut(topology_bound_input, const topology_structure_block&,
                                  const uint64_t* cut, bool present, memory_budget&,
                                  topology_bound_meter&, uint64_t& lower, error&) noexcept;

namespace topology_structure_detail {

bool valid_cut(const uint64_t*, size_t named, topology_bound_meter&,
               size_t& cardinality, error&) noexcept;
bool cuts_cross(const uint64_t*, const uint64_t*, size_t words,
                topology_bound_meter&, bool& crossing) noexcept;
bool metric_floor(const topology_counted_block&, size_t width, memory_budget&,
                  topology_bound_meter&, uint64_t& lower, error&) noexcept;
bool project_cut(topology_bound_input, const topology_structure_block&,
                 topology_projected_observations, const uint64_t* cut,
                 bool present, bool mandatory_bridge, memory_budget&,
                 topology_bound_meter&, uint64_t& lower, error&) noexcept;

} // namespace topology_structure_detail

} // namespace matsen
