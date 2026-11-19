#pragma once

#include <ogi_phylo/dag_fitch_chart.hpp>
#include <ogi_phylo/spr.hpp>

namespace ogi_phylo {

inline constexpr uint64_t chart_spr_guidance_capacity=64;
struct chart_spr_guidance_options {
  uint64_t max_work{10000000},max_chart_nodes{1000000},max_source_nodes{1000000};
  uint64_t max_work_slots{1000000},max_rows{1000000},top_k{64};
  // Missing/incomplete local comparisons are skipped in this explicit mode.
  // Without it, attachment/frontier pressure can supply heuristic guidance.
  bool require_inside_gap{},attachment_record_pressure{true};
};
struct chart_spr_source_choice {
  uint64_t source_node{},work_node{},inside_gap{},frozen_attachment_records{},frontier_rows{};
  bool inside_gap_available{},attachment_records_available{},frontier_available{},unfinished_frontier{};
};
struct chart_spr_guidance_result {
  // Borrowed identities only. Both graphs and this copied result outlive the
  // consuming synchronous optimizer call; no source/merge authority is owned.
  const graph* priority_source{};
  const graph* chart_source{};
  uint64_t work_sources[chart_spr_guidance_capacity]{};
  chart_spr_source_choice selected[chart_spr_guidance_capacity]{};
  uint64_t count{};
  bool ready{};
};
struct chart_spr_guidance_report {
  bool attempted{},completed{},cancelled{},work_limited{},unavailable{};
  uint64_t max_work{},work{},index_work{},map_work{},work_node_work{},attachment_work{},row_work{},rank_work{},output_work{};
  uint64_t chart_nodes{},source_nodes{},work_slots{},map_entries{},proper_sources{},unmapped_work_nodes{};
  uint64_t rows_examined{},mapped_rows{},absent_rows{},nonproper_rows{},unavailable_gap_rows{},comparable_gap_rows{},positive_gap_rows{};
  uint64_t attachment_available_sources{},attachment_unavailable_sources{},frontier_rows_available{},unavailable_pressure_rows{};
  uint64_t rank_comparisons{},rank_shifts{},selected_sources{},scratch_payload_bytes{},total_ns{};
};

// Rank COPIED summaries from one frozen chart SOURCE, using an explicit frozen
// WORK.source() runtime -> chart SOURCE map. Never infer it from node.source_id.
// Every map entry must be unique/in range and preserve node kind; its provenance
// and the copied rows' common chart generation are caller preconditions. WORK
// may use graph or view coordinates: spr_node.source_node maps both back to the
// frozen graph. New grafts and absent/retired/nonproper nodes cannot be selected.
//
// Positive COMPLETE comparable coherent-inside minus relaxed-inside gaps rank
// first. Seed-only/incomplete comparisons are unavailable. Then rank descending
// frozen attachment mutation-record count, unfinished frontier, frontier size,
// and ascending (chart SOURCE,WORK) IDs. The attachment lookup uses one frozen
// incoming edge only when its parent matches current WORK provenance. With a
// fresh independently Fitch-verified witness this is its real edge contribution;
// in general it is explicitly stored-record HEURISTIC pressure, never a score.
// Profiles/aggregate baselines are not per-pattern tension measurements.
//
// This orders a bounded search prefix only. No local/partial chart bound prunes
// an SPR move or certifies convergence; retain the ordinary full source tail,
// exact current revalidation and independent owned-output verification. Rebind
// maps after publication/rematerialization; later clade meanings can change.
// The first-strict-pass priority hook consumes result.work_sources/count; its
// own fresh-direct-basis checks still apply. Neutral shuffle is unaffected.
//
// All numerical bounds are positive finite; top_k is at most64. QUERY differs
// from SOURCE/chart/WORK budgets and owns one chart-sized temporary index.
// WORK counts initialized index slots, inspected map/WORK/summary records,
// attachment edge reads, rank comparisons/writes and selected output rows.
// There are no genome/site/child-adjacency scans. All spans and owner/provider
// lifetimes remain valid and immutable; result/report/error storage is mutually
// disjoint and does not overlap inputs. Preflight preserves result/report;
// admitted failure leaves result empty, with a truthful report prefix. Only a
// complete successful ranking publishes a ready result; no partial shortlist.
bool rank_chart_spr_sources(const graph& chart_source,const working_tree&,
    const uint64_t* source_to_chart,size_t map_count,
    const dag_fitch_chart_node_metrics* rows,size_t row_count,
    memory_budget& query,chart_spr_guidance_options,
    chart_spr_guidance_result&,chart_spr_guidance_report&,error&,ogi::stop_token={}) noexcept;

} // namespace ogi_phylo
