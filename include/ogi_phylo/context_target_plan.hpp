#pragma once
#include <ogi_phylo/dag_witness_tension.hpp>

namespace ogi_phylo {
enum class context_target_origin : uint8_t {coverage,exploration};
enum class context_target_stop : uint8_t {none,work_limit,memory_limit,cancelled,invalid};
struct context_target_limits {
  uint64_t min_leaves{32},max_leaves{96},max_hot_carriers{8},max_targets{8},coverage_targets{4};
  uint64_t max_witness_nodes{1000000},max_work{100000000};
};
struct context_target {
  uint64_t tension_row{},witness_node{},carrier_row{},carrier_witness{};
  uint64_t own_tau{},inherited_pressure{},subtree_nodes{},subtree_leaves{},descendant_distance{};
  // Structural price heuristic only: nodes*leaves, saturated on overflow.
  uint64_t estimated_structural_work{};
  context_target_origin origin{context_target_origin::coverage};
  bool estimate_saturated{};
};
struct context_target_report {
  context_target_stop stop{context_target_stop::none};
  uint64_t rows{},eligible_rows{},hot_carriers_available{},hot_carriers_selected{},hot_carriers_omitted{};
  uint64_t coverage_candidates{},exploration_candidates{},candidate_rows{},selected{};
  uint64_t coverage_selected{},exploration_selected{},zero_tau_selected{},represented_carriers{},overlapping_pairs{};
  uint64_t unselected_candidates{},unselected_frontier{};
  uint64_t work{},validation_work{},carrier_work{},expansion_work{},selection_work{},output_work{};
  uint64_t scratch_payload_bytes{},output_payload_bytes{},scratch_copy_bytes{},output_row_bytes{},total_ns{};
  bool attempted{},completed{},truncated{},cancelled{};
};
// Caller pins one independently whole-verified ordinary witness TREE and its
// complete exact tension generation. ROWS contains every witness node, in the
// stored-child preorder emitted by compute_dag_witness_tension. This planner
// checks tree geometry, row identity/flags/parents/preorder and subtree counts;
// it does not repeat observation/score or the numerical tension proof.
//
// Hot carriers are positive-tau proper clades with at least MIN_LEAVES, ranked
// by tau descending, then preorder/runtime ascending. Up to MAX_HOT_CARRIERS
// contribute all proper descendant clades in the inclusive affordable band,
// including those with zero own tau. A carrier itself is a descendant here.
// Coverage candidates are its maximal affordable clades: the carrier itself,
// or a clade whose parent inside that carrier exceeds MAX_LEAVES. Choose up to
// COVERAGE_TARGETS coverage rows, then fill MAX_TARGETS from all descendants.
// Both stages rank inherited carrier tau descending, leaf coverage descending,
// then preorder/runtime ascending. Each candidate uses its strongest eligible
// origin for that stage; carrier ties use their stable ranking. Exact witness
// runtime identity is deduplicated, while nested/overlapping clades are allowed.
// No topology/leaf-set hashes, dataset IDs or scientific pruning occur here.
//
// Work includes initialization, row/adjacency validation, carrier and candidate
// scans, and output cells. Scratch capacity/growth copies and retained output
// capacity/direct row bytes are separate observations. Counts of overlapping
// clades are not disjoint leaf coverage. TRUNCATED records any omitted carrier
// or candidate, including a coverage quota omission; it is not a search proof.
//
// QUERY is distinct from WITNESS and the caller-owned TARGETS provider. Input,
// targets, report and error storage are disjoint and live through this joined
// call. Finite positive caps are required; COVERAGE_TARGETS may be zero.
// Preflight preserves TARGETS/REPORT. An admitted failure clears TARGETS and
// leaves COMPLETED false. Only COMPLETED authorizes consuming a plan.
bool plan_context_targets(const graph& witness,const dag_witness_tension_row* rows,size_t row_count,
    memory_budget& query,context_target_limits,buffer<context_target>& targets,
    context_target_report&,error&,ogi::stop_token={}) noexcept;
} // namespace ogi_phylo
