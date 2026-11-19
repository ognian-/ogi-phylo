#pragma once
#include <ogi_phylo/dag_fitch_chart.hpp>
namespace ogi_phylo {
enum class dag_witness_tension_stop : uint8_t {none,work_limit,memory_limit,cancelled,invalid,unsupported};
struct dag_witness_tension_limits {
  uint64_t max_work{600000000000ULL},max_source_nodes{1000000},max_source_edges{4000000};
  uint64_t max_witness_nodes{1000000},max_patterns{1000000},max_rows{1000000};
};
struct dag_witness_tension_row {
  uint64_t preorder{},witness_node{},source_node{},parent_witness{__UINT64_MAX__};
  uint64_t subtree_nodes{},subtree_leaves{},tau{};
  bool is_ua{},is_leaf{},is_tree_root{},proper{},complete{};
};
struct dag_witness_tension_metrics {
  dag_witness_tension_stop stop{dag_witness_tension_stop::none};
  uint64_t source_nodes{},source_edges{},witness_nodes{},witness_edges{},leaves{},sites{},patterns{};
  uint64_t work{},preparation_work{},initial_dp_work{},clamp_work{},output_work{};
  uint64_t patterns_completed{},clamps{},pattern_clamps{},ancestor_updates{},rows{};
  uint64_t initial_lower_bound{},final_clamped_total{},checked_witness_total{},tau_sum{};
  // copy_bytes is QUERY's observed buffer-growth copy delta; arithmetic row
  // writes and caller-output construction are covered by WORK, not this field.
  uint64_t scratch_payload_bytes{},copy_bytes{},total_ns{},validation_ns{};
  bool attempted{},initialized{},completed{},cancelled{},telescoping_verified{},witness_total_verified{},pattern_basis_relaxation_checked{};
};
// PATTERN_BASIS has complete original descriptors for these exact captured
// SOURCE/OBSERVATIONS objects; caller pins their common immutable generation.
// Neither a coherent frontier nor an optimal chart is required. Only copied
// representative-site/weight/reference descriptors are used: chart masks and
// aggregate baselines are not pattern costs. This call computes its own relaxed
// DP; a completed chart relaxation, when available, is an extra equality check.
// WITNESS is an independently whole-Fitch checked ordinary TREE, explicitly
// embedded by runtime->SOURCE IDs. Original leaves/reference/UA, complete TREE
// geometry and one selected edge per SOURCE child-group are checked here.
//
// Four-state per-pattern relaxed DP, followed by whole witness production
// clamps in stable stored-child preorder (including UA), never mutates SOURCE.
// Already-clamped witness ancestors propagate each root-bound increment. Tau
// is nonnegative, sum(tau)=U-L0, and final clamped TOTAL equals supplied U.
// U may exceed the current span minimum; neither U nor this decomposition
// certifies a coherent span optimum or an unrestricted-tree lower bound.
// Literal unary/n-ary joins retain SOURCE group scope. All witness rows include
// the actual UA/root increments and zero-valued leaves; PROPER marks inner
// clades strictly below the real root.
// Overlap is permitted. Bounds/decomposition apply only to this grammar span.
//
// QUERY differs from graph providers. ROWS uses a caller-owned output budget
// distinct from QUERY and graph providers. Positive finite caps are mandatory.
// Map, mutable rows, metrics and error storage are disjoint for the call.
// Preflight preserves rows/metrics. Admitted failure leaves all row COMPLETE
// flags false; accumulated tau may be partial. Only completed+telescoping_verified
// authorizes ranking. Work covers text/genome/topology/pattern/DP/output cells;
// validate_semantics is separately timed. No whole candidate is constructed.
bool compute_dag_witness_tension(const dag_fitch_chart& pattern_basis,
    const graph& source,const graph& observations,const graph& witness,
    const uint64_t* witness_to_source,size_t map_count,uint64_t checked_witness_total,
    memory_budget& query,dag_witness_tension_limits,
    buffer<dag_witness_tension_row>& rows,dag_witness_tension_metrics&,error&,
    ogi::stop_token={}) noexcept;
} // namespace ogi_phylo
