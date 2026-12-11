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

} // namespace matsen::topology_certify_detail
