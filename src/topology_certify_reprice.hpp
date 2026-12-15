#pragma once

#include <larch3/topology_certify.hpp>

namespace matsen {
struct topology_counted_block;
struct topology_weighted_bank;
struct topology_weight_selection;
struct topology_structure_bank;
}

namespace matsen::topology_certify_detail {

struct conflict_basis;
struct topology_surplus_range;

// Each cut is a row of named ranks, oriented away from the fixed UA.
// The stride is original.leaves / 64 + 1 and includes the zero UA bit.
struct topology_reprice_scope {
  const uint64_t* required{};
  size_t required_count{};
  const uint64_t* forbidden{};
  size_t forbidden_count{};
};

struct topology_reprice_block {
  topology_projected_block block{};
  uint64_t floor{};
};

struct topology_reprice_equality {
  const uint64_t* sites{}; // Distinct one-based original coordinates, in any order.
  size_t count{};
  uint64_t score{};
};

struct topology_reprice_score_range {
  uint64_t minimum{};
  uint64_t maximum{UINT64_MAX};
};

struct topology_reprice_scoped_budget {
  buffer<topology_reprice_score_range> points;   // Original coordinate minus one.
  buffer<topology_reprice_score_range> blocks;   // Index in input.blocks.
  buffer<topology_reprice_score_range> weighted; // Index in input.selection. Nonunit rows are open.

  explicit topology_reprice_scoped_budget(memory_budget& m) noexcept
      : points{m, true}, blocks{m, true}, weighted{m, true} {}
};

struct topology_reprice_branch_limits {
  size_t pairs{150};
  uint64_t probe_work{80'000'000};
};

struct topology_reprice_branch_report {
  uint64_t lower{};
  size_t checked{}, admitted{};
  bool excluded{}, work_cap{};
};

struct topology_reprice_network_hint {
  size_t ordinal{};
  bool weighted{};
};

struct topology_reprice_input {
  topology_bound_input original{};
  uint64_t cutoff{};
  const topology_reprice_block* blocks{}; // Independently certified and disjoint, or empty.
  size_t block_count{};
  const uint64_t* candidate_sites{}; // One-based binary original coordinates.
  size_t candidate_count{};
  const uint64_t* candidate_masks{}; // Optional named Source splits, same stride as scope.
  size_t mask_count{};
  const topology_weighted_bank* bank{};
  const topology_weight_selection* selection{};
  size_t selection_count{};
  const topology_structure_bank* structure{}; // Optional verified clause provenance on these blocks.
  bool prefer_selected_cuts{}; // Put selected-term cuts ahead of automatic Source proposals.
  // One range per original block. Automatic callers supply the complete
  // proved ranges at this exact cutoff on the same partition.
  const topology_surplus_range* binding_ranges{};
  // Advisory owner IDs from an earlier cutoff on these same proof banks.
  // Every scope, catalog and charge is independently rebuilt at this cutoff.
  const topology_reprice_network_hint* network_hints{};
  size_t network_hint_count{};
};

enum class topology_reprice_admission : uint8_t { neither, required, forbidden, excluded };

struct topology_reprice_case {
  uint64_t site{}; // Zero denotes a named split nominated without an original coordinate.
  size_t cut_offset{}; // Offset into the owned cut words.
  uint64_t present_lower{}, omitted_lower{};
  size_t prior_required{}, prior_forbidden{};
  topology_reprice_admission admitted{};
  bool palettes{};
  size_t prior_catalogues{};
};

// Optional producer-local memory for one frozen grammar prefix. Only an
// order is exported to the search. No price in this table enters a proof.
struct topology_obligation_priority {
  static constexpr size_t capacity = 32;
  struct observation {
    uint64_t present{}, omitted{}, cost{};
    bool feedback{};
  };
  observation last[capacity]{};
  uint64_t seed{}, work{}, probe_updates{}, receipt_updates{}, rounds{}, ranked{}, feedback{}, moved{};
  uint64_t competitive{}, reordered{}, first_target{};
  size_t count{}, first_count{};
  uint64_t first_order[capacity]{}, first_before[capacity]{}, first_tiers[capacity]{};
  uint64_t first_scores[capacity]{}, first_costs[capacity]{};
  uint64_t first_present[capacity]{}, first_omitted[capacity]{};
  bool shuffle{};
};

struct topology_reprice_limits {
  size_t rounds = 4;
  size_t pairs = 1800;
  size_t cuts = 768;
  bool palettes = true;
  bool networks = true;
  bool automatic_search{};
  size_t priority_masks{}; // Optional prefix of candidate_masks, ahead of the selected-bank candidates.
  topology_obligation_priority* obligations{}; // Stable, distinct grammar masks only.
  bool advisory_probe{};
};

struct topology_reprice_network {
  size_t block{}, prior_required{}, prior_forbidden{};
  uint64_t lower{}, exact_graphs{}, next_graphs{};
  size_t weighted_row{SIZE_MAX};
  bool coherent{};
};

struct topology_reprice_result {
  buffer<topology_reprice_case> cases;
  buffer<uint64_t> cuts;
  buffer<uint64_t> required;
  buffer<uint64_t> forbidden;
  buffer<topology_reprice_network> catalogues;
  size_t words{};
  uint64_t cutoff{}, lower{}, scope_lower{}, checks{}, rounds{};
  uint64_t partition_prices{}, weighted_prices{}, palette_prices{}, network_checks{}, network_capped{};
  uint64_t network_revisits{};
  bool excluded{}, complete{};
  explicit topology_reprice_result(memory_budget& m) noexcept
      : cases{m, true}, cuts{m, true}, required{m, true}, forbidden{m, true}, catalogues{m, true} {}
};

// Start with an empty scope. Only exhaustive exclusion at this cutoff
// grants a new unrestricted lower. A stopped branch retains earlier proved
// implications and adds neither a fact nor an endpoint.
bool prove_topology_reprice(const topology_reprice_input&, const topology_reprice_limits&,
                            memory_budget&, topology_bound_meter&, topology_reprice_result&,
                            error&) noexcept;

// Price an explicit named scope with exact projected score assumptions. All
// dependencies remain conditional. A false return grants no new proof.
// Optional budget intervals apply when lower <= cutoff, on successful return.
bool price_topology_cutoff_scope(const topology_reprice_input&, topology_reprice_scope,
                                 const topology_reprice_equality*, size_t equality_count,
                                 memory_budget&, topology_bound_meter&, uint64_t& lower,
                                 error&, topology_reprice_scoped_budget* = nullptr) noexcept;

// Test Source binary splits under one exact component score. The supplied
// owned scope grows only by independently excluded opposite arms. A local
// probe cap preserves the last fully checked scope and score budget.
bool tighten_topology_cutoff_branch(const topology_reprice_input&, const topology_reprice_equality&,
                                    buffer<uint64_t>& required, buffer<uint64_t>& forbidden,
                                    memory_budget&, topology_bound_meter&, topology_reprice_scoped_budget&,
                                    topology_reprice_branch_report&, error&,
                                    topology_reprice_branch_limits = {}) noexcept;

// Recheck a sealed cutoff transcript from an empty scope. Prior_lower is an
// independently confirmed unconditional floor on the same observations.
bool replay_topology_reprice(const topology_reprice_input&, const topology_reprice_result& transcript,
                             uint64_t prior_lower, memory_budget&, topology_bound_meter&,
                             topology_reprice_result& checked, error&) noexcept;

// Price an independently checked packed projection under explicit split
// assumptions. The result is conditional on the supplied scope.
bool price_topology_cutoff_block(topology_bound_input, const topology_counted_block&,
                                 const uint64_t* sites, size_t count, uint64_t intrinsic,
                                 const topology_reprice_scope&, memory_budget&, topology_bound_meter&,
                                 uint64_t& lower, error&) noexcept;

// Price the original site groups on an already checked laminar scaffold.
// The prices may already include extra payments on forbidden binary cuts.
bool price_topology_cutoff_palettes(const conflict_basis&, const topology_reprice_scope&,
                                    buffer<uint64_t>&, memory_budget&, topology_bound_meter&,
                                    error&) noexcept;

} // namespace matsen::topology_certify_detail
