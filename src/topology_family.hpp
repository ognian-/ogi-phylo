#pragma once

#include <larch3/graph.hpp>
#include <larch3/topology_bound.hpp>

namespace matsen::family {

// A1. Masks use bytewise named tip ranks from the original observations.
// The fixed unary reference is outside the mask. Only strict exclusions
// above the inclusive feasible upper score can enter this hierarchy.
struct forced_clade {
  uint64_t mask, site, weight, omission, round;
  uint64_t high{};
};
struct dag_pair {
  size_t left, right;
};
struct dag_node {
  uint64_t mask;
  size_t begin, count;
  uint64_t high{};
};
struct family_dag {
  buffer<dag_node> nodes;
  buffer<dag_pair> choices;
  uint64_t score{}, profiles{}, joins{}, max_arity{}, pruned{};
  explicit family_dag(memory_budget& m) noexcept : nodes{m}, choices{m} {}
};
bool force(topology_bound_input, uint64_t upper, memory_budget&, topology_bound_meter&, buffer<forced_clade>&,
           error&) noexcept;
bool chart(topology_bound_input, const buffer<forced_clade>&, memory_budget&, topology_bound_meter&,
           family_dag&, error&) noexcept;
// Inclusive upper bound. An empty feasible family is an error. Pruned
// counts rejected joins in the forward score pass, including repeated sets.
bool chart(topology_bound_input, uint64_t upper, const buffer<forced_clade>&, memory_budget&,
           topology_bound_meter&, family_dag&, error&) noexcept;
// Includes ranks 64 through 126 in the high words of both masks.
bool wide_chart(topology_bound_input, uint64_t upper, const buffer<forced_clade>&, memory_budget&,
                topology_bound_meter&, family_dag&, error&) noexcept;
bool admit_replay(size_t leaves, const buffer<forced_clade>&, topology_bound_meter&, error&) noexcept;
// This proves completeness conditional on the hierarchy. Only force()
// derives the premises for the global claim from the original observations.
bool replay(topology_bound_input, const buffer<forced_clade>&, const family_dag&, memory_budget&,
            topology_bound_meter&, uint64_t& examined, uint64_t& winners, error&) noexcept;
bool insertion_upper(topology_bound_input, memory_budget&, topology_bound_meter&, uint64_t& upper,
                     error&) noexcept;

// B1. Slot keys are exact descendant-set IDs. Each node spans sorted slots,
// each slot spans child node indices. Child indices precede the parent.
// The final node is the unary UA and has the full mask of its children.
struct family_node {
  size_t clade, begin, count;
};
struct family_slot {
  size_t clade, begin, count;
};
struct family_graph {
  buffer<family_node> nodes;
  buffer<family_slot> slots;
  buffer<size_t> children;
  buffer<uint64_t> tips;   // rank -> node index in the original graph
  buffer<uint64_t> masks;  // [clade * words + i], least significant word first
  size_t words{}, clades{};
  explicit family_graph(memory_budget& m) noexcept : nodes{m}, slots{m}, children{m}, tips{m}, masks{m} {}
};
bool intake(const graph&, bool node_ids, memory_budget&, topology_bound_meter&, family_graph&,
            error&) noexcept;

// Gate 0 is the literal 1. Gate i+1 is gates[i], with earlier operands.
// Only completed proper nontrivial clades are marked, never prefix gates.
struct family_gate {
  size_t left, right;
  bool product;
};
struct family_mark {
  size_t gate, clade;
};
struct family_circuit {
  buffer<family_gate> gates;
  buffer<family_mark> marks;
  size_t root{};
  uint64_t states{}, products{}, max_prefix{}, max_partition_nodes{};
  explicit family_circuit(memory_budget& m) noexcept : gates{m}, marks{m} {}
  bool append(size_t a, size_t b, bool product, size_t& result, error& err) noexcept {
    if (!gates.push({a, b, product}, err)) return false;
    result = gates.size();
    return true;
  }
};
bool compile_counts(const family_graph&, bool distinct, bool support, memory_budget&, topology_bound_meter&,
                    family_circuit&, error&) noexcept;

struct decimal_range {
  size_t begin, count;
};
struct family_totals {
  buffer<char> digits;
  decimal_range root{};
  buffer<decimal_range> support;  // by clade ID. Unmarked entries may be empty.
  explicit family_totals(memory_budget& m) noexcept : digits{m}, support{m} {}
};
// Passing zero clades requests the root count only.
bool evaluate(const family_circuit&, size_t clades, size_t max_limbs, memory_budget&, topology_bound_meter&,
              family_totals&, error&) noexcept;

}  // namespace matsen::family
