#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::topology_certify_detail {

// Indices are zero based. A unary clause has right_threshold == 0.
struct topology_surplus_rank { uint64_t left{}, right{}, rank{}; };
struct topology_surplus_clause { uint64_t left{}, left_threshold{}, right{}, right_threshold{}; };
struct topology_surplus_input {
  const uint64_t* floors{};
  size_t blocks{};
  const topology_surplus_rank* ranks{};
  size_t rank_count{};
  const topology_surplus_clause* clauses{};
  size_t clause_count{};
  // Optional additive model allocation, checked against all the rows before
  // use. It never establishes attainment by a tree.
  const uint64_t* allocation_hint{};
};
struct topology_surplus_limits {
  uint64_t nodes{4096};
  bool bindings{};
};
struct topology_surplus_range {
  uint64_t minimum{}, maximum{};
  size_t offset{}, count{};
};
struct topology_surplus_report {
  uint64_t intrinsic{}, lower{}, allocation_score{}, root_relaxation_twice{};
  uint64_t nodes{}, flow_calls{}, flow_arcs{};
  bool available{}, allocation_available{}, relaxation_available{}, exact{};
  bool node_cap{}, bindings_complete{};
};
struct topology_surplus_result {
  topology_surplus_report report{};
  buffer<uint64_t> allocation;
  buffer<topology_surplus_range> ranges;
  buffer<uint64_t> binding_values;
  explicit topology_surplus_result(memory_budget& memory) noexcept
    : allocation{memory}, ranges{memory}, binding_values{memory} {}
};

// Ranks and clauses have already been proved for this original-coordinate
// partition. This kernel certifies the induced integer relaxation. A local
// node cap returns successfully; external stops preserve any sealed floor.
bool solve_topology_surplus(topology_surplus_input, topology_surplus_limits,
                            memory_budget&, topology_bound_meter&,
                            topology_surplus_result&, error&) noexcept;

struct topology_unit_surplus_report {
  uint64_t lower{}, vertices{}, edges{}, states{};
  bool applicable{}, complete{}, relaxed{}, state_cap{};
};

// After fixed payments, every unpaid pair requires at least one endpoint.
// Complete solves this unit cover exactly. A relaxed cover may drop stronger
// charges. A cap retains the fixed payments and checked disjoint edge debit.
bool solve_topology_unit_surplus(topology_surplus_input, uint64_t state_limit,
                                 memory_budget&, topology_bound_meter&,
                                 topology_unit_surplus_report&, error&) noexcept;

struct topology_surplus_cutoff_input {
  topology_surplus_input model{};
  const uint64_t* scoped_floors{}; // Optional absolute per-block floors at this cutoff.
  const size_t* block_widths{};   // Optional original column counts for probe ordering.
  uint64_t residue{}, cutoff{};
};
struct topology_surplus_cutoff_limits {
  uint64_t flow_arcs{80'000}, residual_probes{};
};
struct topology_surplus_cutoff_range {
  uint64_t minimum{}, maximum{}, normalized_maximum{};
};
struct topology_surplus_cutoff_report {
  uint64_t lower{}, fixed_total{}, doubled_flow{}, doubled_slack{};
  uint64_t thresholds{}, flow_arcs{}, residual_probes{}, residual_vetoes{};
  bool excluded{}, ranges_complete{}, graph_cap{}, slack_saturated{};
};
struct topology_surplus_cutoff_result {
  topology_surplus_cutoff_report report{};
  buffer<topology_surplus_cutoff_range> ranges;
  explicit topology_surplus_cutoff_result(memory_budget& memory) noexcept : ranges{memory} {}
};

// Original block owners and residue must be disjoint, with ranks/clauses on
// surplus above model.floors. All bounds are conditional on this inclusive
// cutoff and scope. Complete ranges are necessary intervals for all feasible
// totals, including payments beyond the stored thresholds.
bool bound_topology_surplus_cutoff(topology_surplus_cutoff_input, topology_surplus_cutoff_limits,
                                   memory_budget&, topology_bound_meter&,
                                   topology_surplus_cutoff_result&, error&) noexcept;

} // namespace matsen::topology_certify_detail
