#pragma once
#include <ogi_phylo/native_grammar_price.hpp>
#include <ogi_phylo/dag_fitch_chart.hpp>
namespace ogi_phylo {
inline constexpr size_t native_chart_part_capacity=8;
inline constexpr size_t native_chart_part_ranked_capacity=64;
inline constexpr size_t native_chart_part_parent_capacity=8;
enum class native_chart_part_kind : uint8_t {ordinary,parent_context};
struct native_chart_part_parent_request {uint64_t child{},parent{},clade{},trigger_slot{};};
struct native_chart_part_parent_requests {
 const graph* source{};native_chart_part_parent_request requests[native_chart_part_parent_capacity]{};
 uint64_t count{},max_leaves{128};
 const uint64_t* protected_roots{};uint64_t protected_count{};
};
enum class native_chart_part_parent_eligibility : uint8_t {
 eligible,invalid_coordinate,not_edge,parent_kind,sibling_groups,not_nested,leaf_cap,duplicate_parent,prefix_cap,no_ordinary_prefix
};
enum class native_chart_part_stop : uint8_t {none,source_limit,part_limit,work_limit,memory_limit,cancelled,invalid,unsupported};
struct native_chart_part_selection_limits {uint64_t min_leaves{128},max_leaves{2048},max_parts{4},max_source_nodes{1000000},max_source_edges{4000000},max_work{100000000},multiplicity_cap{1000000};};
// Child-group/alternative-edge counts are IMMEDIATE at this root;
// alternative_edges=sum(group edge count-1), ranked descending.
struct native_chart_part_choice {
 uint64_t source_root{},leaves{},child_groups{},alternative_edges{};native_grammar_price_count direct_combinations{},derivations{};
 native_chart_part_kind kind{native_chart_part_kind::ordinary};uint64_t trigger_child{__UINT64_MAX__},trigger_clade{__UINT64_MAX__},trigger_slot{__UINT64_MAX__};
};
struct native_chart_part_parent_report {
 native_chart_part_parent_request request{};native_chart_part_parent_eligibility eligibility{native_chart_part_parent_eligibility::eligible};
 uint64_t leaves{};bool eligible{},in_prefix{},child_band_bypassed{};
};
struct native_chart_part_selection_report {
 native_chart_part_stop stop{native_chart_part_stop::none};native_chart_part_choice selected[native_chart_part_capacity]{};validation_metrics source_validation{};
 uint64_t source_nodes{},source_edges{},source_leaves{},eligible{},count{},omitted{},work{},scratch_payload_bytes{};
 uint64_t query_entry_bytes{},query_exit_bytes{},query_peak_bytes{},source_validation_ns{},selection_ns{},total_ns{};
 bool attempted{},source_validated{},completed{},truncated{},cancelled{};
};
// Scalar ranked prefix for joined consumers needing to continue past rejected
// clades. MAX_PARTS in the existing limits is1..64 for this entry point only;
// plan_native_chart_parts retains its original1..8 admission and report.
struct native_chart_part_ranked_prefix_report {
 native_chart_part_stop stop{native_chart_part_stop::none};native_chart_part_choice selected[native_chart_part_ranked_capacity]{};validation_metrics source_validation{};
 uint64_t source_nodes{},source_edges{},source_leaves{},eligible{},count{},omitted{},work{},scratch_payload_bytes{};
 uint64_t query_entry_bytes{},query_exit_bytes{},query_peak_bytes{},source_validation_ns{},selection_ns{},total_ns{};
 bool attempted{},source_validated{},completed{},truncated{},cancelled{};
 native_chart_part_parent_report parent[native_chart_part_parent_capacity]{};
 uint64_t ordinary_count{},parent_requested{},parent_eligible{},parent_in_prefix{},parent_leaf_caps{},parent_prefix_caps{},parent_prefix_evictions{};
 bool parent_source_bound{},parent_focus_active{},parent_focus_inactive{};
};
// max_part_nodes/edges include the emitted synthetic UA/attachment. Report
// selected_nodes/edges exclude them; output_nodes/edges add one. max_part_leaves
// counts selected physical Source leaves (ordinary uncondensed scope).
struct native_chart_part_extraction_limits {uint64_t max_source_nodes{1000000},max_source_edges{4000000},max_part_nodes{100000},max_part_edges{400000},max_part_leaves{2048},max_work{100000000};};
struct native_chart_part_extraction_report {
 native_chart_part_stop stop{native_chart_part_stop::none};validation_metrics source_validation{},part_validation{};
 uint64_t source_root{},source_nodes{},source_edges{},selected_nodes{},selected_edges{},selected_leaves{},output_nodes{},output_edges{},root_genome_entries{},node_map_entries{},edge_map_entries{};
 uint64_t work{},closure_work{},emission_work{},map_work{},copy_bytes{},scratch_payload_bytes{},query_entry_bytes{},query_exit_bytes{},query_peak_bytes{},output_current_bytes{},output_peak_bytes{};
 uint64_t source_validation_ns{},part_validation_ns{},finalization_ns{},total_ns{};
 bool attempted{},source_validated{},closure_complete{},emitted{},validated{},maps_ready{},completed{},cancelled{},whole_context_gain_available{},source_bound_available{};
};
struct native_chart_frontier_summary_limits {uint64_t max_nodes{1000000},max_work{100000000};};
struct native_chart_frontier_heavy {uint64_t local_node{},rows{};bool complete{};};
struct native_chart_frontier_summary {
 native_chart_part_stop stop{native_chart_part_stop::none};dag_fitch_chart_metrics chart{};
 uint64_t nodes{},nonua_nodes{},started_nodes{},complete_nodes{},unstarted_nodes{},started_zero_width_nodes{},frontier_rows{},max_frontier_rows{},frontier_histogram[64]{},heavy_count{};
 native_chart_frontier_heavy heavy[native_chart_part_capacity]{};uint64_t work{},total_ns{};
 bool attempted{},completed{},all_nonua_frontiers_complete{},cancelled{},whole_context_gain_available{},source_bound_available{},future_frontier_prediction_available{},whole_peak_prediction_available{};
};
// No pattern/chart preparation. Exclude UA/leaves/all-taxa roots. Rank raw
// derivations (capped first/value descending), alternative edges, direct products
// (capped first/value descending), leaves descending, runtime Source ID ascending.
// Stored clades only: natural/original provenance is a caller property. Roots
// can have equal taxon sets, overlap or nest; no disjointness/benefit claim.
bool plan_native_chart_parts(const graph&,memory_budget&,native_chart_part_selection_limits,
 native_chart_part_selection_report&,error&,ogi::stop_token={}) noexcept;
// Same exact scalar scan/ranking and no pattern preparation as the legacy
// planner. Completed prefix may omit roots; TRUNCATED is no span certificate.
// Optional exact-Source parent requests share this SAME scan and MAX_PARTS.
// A requested root must be a proper INNER parent with >=2 child groups and an
// actual parent/clade/child production, childLeaves<parentLeaves<allLeaves.
// Parent MAX_LEAVES is independent of the ordinary child band. At least one
// ordinary row remains; parents evict only lowest ordinary nonrequested rows.
// Request children and bounded PROTECTED_ROOTS are retained when in the prefix.
// Provenance is diagnostic; triggers and structural price grant no benefit.
bool rank_native_chart_part_candidates(const graph&,memory_budget&,native_chart_part_selection_limits,
 native_chart_part_ranked_prefix_report&,error&,ogi::stop_token={},const native_chart_part_parent_requests* =nullptr) noexcept;
// Complete closed descendant DAG, retaining alternatives/shared descendants once.
// Proper INNER root only (exclude all-taxa alternate roots/unary chains too).
// Extraction currently admits concrete singleton source records only.
// Fresh ordinary reference-UA attachment reconstructs
// the root's ABSOLUTE Source genome. Full reference identity/coordinates and
// selected leaf observations are copied; output owns all bytes/genomes.
// This is a NEW LOCAL REFERENCE-UA objective, without exact original exterior
// coupling, whole-context gain or transferable Source lower-bound authority.
// Optional maps use exactly the GRAPH OUTPUT provider. Synthetic UA/edge=
// UINT64_MAX; remaining cells are
// exact runtime Source IDs (not payload source_id). maps_ready means all requested
// maps completed, vacuously true when neither is requested. Nodes follow filtered Source
// topological order; edges follow physical order after synthetic attachment.
bool extract_native_chart_part(const graph&,uint64_t source_root,graph& output,const load_options&,
 memory_budget& query,native_chart_part_extraction_limits,native_chart_part_extraction_report&,
 error&,buffer<uint64_t>* node_map=nullptr,buffer<uint64_t>* edge_map=nullptr,ogi::stop_token={}) noexcept;
// Pure inspect_node walk; both chart identities must match immutable local_graph.
// Positive-width histogram bin=floor(log2(width)); unstarted/started-zero nodes
// separate. Leaves count, UA excluded; partial widths are observed prefixes.
// Heavy rows include started POSITIVE-width nodes only; rank width descending/
// local ID ascending. Completed means SUMMARY
// completion. CHART retains actual work/profile/backpointer/owner peak separately.
bool summarize_native_chart_frontiers(const graph& local_graph,const dag_fitch_chart&,
 native_chart_frontier_summary_limits,native_chart_frontier_summary&,error&,ogi::stop_token={}) noexcept;
// Common policy: positive finite numeric/provider caps, max_parts<=8 (the
// ranked-prefix entry point instead admits1..64),
// min_leaves<=max_leaves. Query differs from all input/output providers. Source
// and providers outlive joined calls. Semantic validations are separately timed
// and graph/provider-capped, outside traversal WORK. No retained Source views.
// Extraction requires fresh empty output, ordinary UA options and distinct
// output-owned map buffers. Report/error do not alias inputs. Configuration/
// provider-alias refusal preserves reports/output/maps. Admitted failure clears
// maps, withdraws completed, and leaves partial graph destroy-only. Query scratch
// always retires. No whole-context gain or Source-bound transfer is performed.
} // namespace ogi_phylo
