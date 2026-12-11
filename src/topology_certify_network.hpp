#pragma once

#include "topology_certify_block_count.hpp"

namespace matsen {

inline constexpr size_t topology_network_arity = 10;

struct topology_network_case {
  uint64_t genomes[topology_network_arity]{};
  size_t split_offset{}, split_count{};
  size_t count{};
};

enum class topology_network_cap : uint8_t { none, unseen, components, vertices, prefixes, cases };

enum class topology_network_scope_check : uint8_t { independent, coherent };

struct topology_network_limits {
  size_t vertices{12000}, prefixes{60000}, cases{2000};
  size_t components{12}, unseen{6};
  size_t spanning_visits{50'000};
};

struct topology_network_family {
  buffer<topology_network_case> cases;
  buffer<uint64_t> split_masks;
  uint64_t floor{};
  size_t width{}, names{}, mask_words{}, catalog_vertices{}, prefixes{};
  ogi::sha256_digest rows_pin{}, names_pin{};
  topology_network_cap cap{};
  bool complete{};

  explicit topology_network_family(memory_budget& m) noexcept : cases{m}, split_masks{m} {}
};

struct topology_network_scope {
  const uint64_t* required{};
  const uint64_t* forbidden{};
  size_t required_count{}, forbidden_count{};
};

struct topology_network_scope_report {
  uint64_t lower{};
  size_t exact_tested{}, repeat_tested{}, distinct_tested{};
  size_t spanning_tested{}, spanning_retained{}, spanning_capped{};
  topology_network_cap cap{};
  bool exact_complete{}, exact_excluded{}, next_complete{}, next_excluded{}, spanning_excluded{};
};

struct topology_network_decision {
  size_t catalog_vertices{};
  topology_network_cap cap{};
  bool complete{}, excluded{};
};

// Decide floor attainment without listing every attaining graph. On the
// complete radius graph, a contracted vertex-weighted Steiner chart
// needs at most one unit per selected latent genotype.
bool decide_topology_network_floor(const topology_counted_block&, size_t width, uint64_t checked_floor,
                                    memory_budget&, topology_bound_meter&, topology_network_decision&,
                                    error&, topology_network_limits = {}) noexcept;

// Each unseen row set contributes the full unit graph on those rows and the
// observed rows, retaining possible spanning trees and named attachments.
// The supplied floor must already bound the unconstrained block. A complete
// empty family excludes that floor. A partial family grants no exclusion.
bool enumerate_topology_networks(const topology_counted_block&, size_t width, uint64_t checked_floor,
                                 memory_budget&, topology_bound_meter&, topology_network_family&,
                                 error&, topology_network_limits = {}) noexcept;

// Masks are consecutive, low word first, and oriented away from the fixed
// reference (the last observed rank). Check every graph under the same named
// scope. The independent pass checks each required cut separately. The
// coherent option can additionally exclude small exact-floor graphs when
// their spanning trees cannot realize the required cuts together while
// avoiding forbidden cuts on positive edges.
bool check_topology_network_scope(const topology_counted_block&, size_t width,
                                  const topology_network_family&, topology_network_scope, bool next_floor,
                                  memory_budget&, topology_bound_meter&, topology_network_scope_report&,
                                  error&, topology_network_limits = {},
                                  topology_network_scope_check = topology_network_scope_check::independent) noexcept;

// For each possible attaining graph, a mandatory bridge must require
// at least debit extra occurrences in the other original-coordinate block.
bool prove_topology_network_repeat_obligation(const topology_network_family&,
                                              const uint64_t* other_labels, size_t other_names,
                                              size_t other_distinct,
                                              memory_budget&, topology_bound_meter&,
                                              uint64_t& debit, error&,
                                              const uint64_t* other_bridges = nullptr,
                                              size_t other_bridge_count = 0) noexcept;

// Every pair of complete attaining graphs must conflict or forbid a bridge
// forced by its partner. Spanning tree and attachment choices remain open.
bool compare_topology_network_families(const topology_counted_block& left, size_t left_width,
                                       const topology_network_family&,
                                       const topology_counted_block& right, size_t right_width,
                                       const topology_network_family&,
                                       memory_budget&, topology_bound_meter&,
                                       bool& excluded, error&) noexcept;

} // namespace matsen
