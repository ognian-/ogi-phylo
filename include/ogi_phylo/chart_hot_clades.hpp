#pragma once

#include <ogi_phylo/dag_fitch_chart.hpp>

namespace ogi_phylo {

inline constexpr uint64_t chart_hot_clade_candidate_capacity=64,chart_hot_clade_capacity=8;
struct chart_hot_clade_options {
  uint64_t max_work{10000000},max_chart_nodes{1000000},max_witness_nodes{1000000};
  uint64_t max_witness_edges{4000000},max_rows{1000000};
  uint64_t min_leaves{4},max_leaves{512},max_candidates{64},max_clades{4};
};
struct chart_hot_clade_choice {
  uint64_t source_node{},witness_root{},parent{},incoming_edge{};
  uint64_t preorder_begin{},preorder_end{},subtree_nodes{},subtree_leaves{};
  uint64_t coherent_inside{},relaxed_inside{},inside_gap{},estimated_pairs{},internal_records{};
};
struct chart_hot_clade_result {
  // Borrowed graph identities only. Roots are fresh direct-WORK runtime IDs;
  // no atlas handle, retained query buffer or merge capability escapes.
  const graph* chart_source{};
  const graph* region_source{};
  chart_hot_clade_choice candidates[chart_hot_clade_candidate_capacity]{};
  chart_hot_clade_choice selected[chart_hot_clade_capacity]{};
  uint64_t work_roots[chart_hot_clade_capacity]{};
  uint64_t candidate_count{},count{},covered_nodes{},covered_leaves{},witness_leaves{};
  bool ready{},candidate_truncated{};
};
struct chart_hot_clade_report {
  bool attempted{},completed{},cancelled{},work_limited{},unavailable{},candidate_truncated{};
  uint64_t max_work{},work{},index_work{},map_work{},topology_work{},record_work{},row_work{},rank_work{},portfolio_work{},output_work{};
  uint64_t chart_nodes{},witness_nodes{},witness_edges{},witness_leaves{},witness_records{},map_entries{},rows_examined{};
  uint64_t absent_rows{},nonproper_rows{},incomplete_rows{},zero_gap_rows{},leaf_limit_rows{},eligible_rows{};
  uint64_t retained_candidates{},discarded_candidates{},overlap_rejections{},selected_clades{},covered_nodes{},covered_leaves{};
  uint64_t ratio_comparisons{},rank_shifts{},overlap_checks{},scratch_payload_bytes{},total_ns{};
};

// Rank COPIED summaries on a frozen chart SOURCE, through an explicit current
// independently Fitch-verified witness-runtime -> chart-SOURCE map. Never infer
// it from payload source_id. The map/rows' common chart generation and exact
// witness embedding are caller preconditions; this helper checks unique map
// entries, kinds/UA and the complete ordinary TREE's initial topology.
//
// Only proper INNER clades with positive COMPLETE comparable inside gaps and
// configured leaf counts qualify. UA/whole-tree roots and seed-only/incomplete
// comparisons are excluded. Rank gap / (subtree_nodes-1)^2 descending, then gap,
// internal stored-record pressure, smaller leaf count and stable SOURCE/runtime
// IDs. The checked square is an estimated raw internal pair envelope; exact
// unsigned-128 cross-products compare ratios. Neither it nor gap predicts cost
// or authorizes pruning. Internal records exclude the carrier's incoming edge.
//
// Retain at most64 ranked candidates, then greedily select at most8 disjoint
// DFS intervals. Candidate truncation and coverage are explicit; this is a
// bounded heuristic portfolio, not a maximum coverage or independent-benefit
// proof. One direct fresh whole-WORK job can consume each copied root. The
// optimizer must enforce CURRENT source+destination containment and exact whole
// TOTAL/actual-UA acceptance, including neutral exploration. Local chart bounds
// remain in their original family/subtree scope after SPR changes the family.
//
// QUERY differs from both graph budgets. Pure DFS/map/rank planning owns only
// O(chart nodes + witness nodes) query storage and fixed output arrays; no text,
// genome/site scan or per-proposal topology copy occurs. All numeric bounds
// are positive finite; max_candidates<=64 and max_clades<=8/max_candidates.
// WORK counts initialized index slots, inspected map/topology/record/row entries,
// rank comparisons/writes, overlap checks and selected output rows. Allocation
// refusal does not claim completed initialization. Providers/spans remain live
// and immutable; result/report/error are disjoint from inputs and each other.
// Preflight preserves result/report; admitted failure leaves no ready output.
bool rank_chart_hot_clades(const graph& chart_source,const graph& witness,
    const uint64_t* witness_to_chart,size_t map_count,
    const dag_fitch_chart_node_metrics* rows,size_t row_count,
    memory_budget& query,chart_hot_clade_options,
    chart_hot_clade_result&,chart_hot_clade_report&,error&,ogi::stop_token={}) noexcept;

} // namespace ogi_phylo
