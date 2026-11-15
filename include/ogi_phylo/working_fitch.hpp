#pragma once

#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/spr.hpp>

namespace ogi_phylo {

enum class working_fitch_leaf_access { point, stream };
enum class working_fitch_scoring : uint8_t { full_tree, affected_ancestors };
// ONE scan: dense baseline construction is separate from affected trial work.
// workspace_bytes is a conservative cache plus scratch-peak payload bound,
// not an observed simultaneous peak; it can include retired discovery buffers.
// Diagnostic bounds saturate on overflow. SCORE records the actual envelope
// including allocation headers. Scientific work and mask sizes stay checked.
struct working_fitch_index_metrics {
  bool prepared{};
  uint64_t query_attempts{}, queries{}, active_nodes{}, active_sites{}, mask_cells{}, mask_bytes{};
  uint64_t baseline_node_site_cells{}, baseline_edge_site_cells{};
  uint64_t affected_nodes{}, node_site_cells{}, edge_site_cells{}, workspace_bytes{};
  // Private query scratch ONLY; excludes the retained shared index.
  uint64_t query_workspace_bytes{};
  uint64_t prepare_ns{}, query_ns{};
  uint64_t baseline_topology_ns{},baseline_discovery_ns{},baseline_dp_lane_ns{};
  uint64_t ancestor_visits{},topology_edge_visits{};
  // Actual query scratch allocations and dense marked/dependency entries
  // initialized once per binding. Sparse reset counts both entries for every
  // touched row, including suppressed inactive rows and the virtual graft.
  uint64_t scratch_allocations{},scratch_initialized_entries{},scratch_reset_entries{};
  // Prepared sparse high-degree support cache: actual selected rows and owned
  // payload, not a full node/site plane. Build/query cells count node/site
  // support writes/reads; delta cells count actual old/new child-mask reads.
  // edge_site_cells includes these reads instead of untouched child scans.
  uint64_t support_cache_rows{},support_cache_bytes{},support_cache_build_cells{};
  uint64_t support_cache_query_cells{},support_cache_delta_cells{};
  // First-packet request preview, distinct from the complete CAP count pass.
  // Scratch bytes are a peak; entries/pairs/ancestor visits are actual work.
  // Weight is the selected frequency*degree sum, an estimate, not saved work.
  bool support_cache_request_planned{};
  uint64_t support_cache_plan_pairs{},support_cache_plan_entries{},support_cache_plan_ancestor_visits{};
  uint64_t support_cache_plan_bytes{},support_cache_plan_weight{},support_cache_plan_ns{};
  // Sparse ordinary SPR uses native active-site indices, not RS class IDs.
  // Records include hidden support deviations even with reference output and
  // zero local cost. Local costs are node increments; their sum is TOTAL.
  bool sparse_prepared{},query_cancelled{};
  uint64_t baseline_mask_bytes{}; // temporary build plane; sparse retires it
  // Capture cells count each successfully processed node/site, including
  // skipped defaults and a completed prefix before a later allocation refusal.
  uint64_t sparse_records{},sparse_bytes{},sparse_capture_cells{},sparse_capture_ns{};
  uint64_t sparse_seed_sites{},sparse_row_sites{},sparse_changed_masks{},sparse_unchanged_masks{};
  uint64_t sparse_support_lookups{},sparse_default_lookups{},sparse_edge_deltas{},sparse_queue_pops{};
  // Serial full-baseline reduction completed, even if later sparse capture or
  // index publication fails. This does not imply a ready cache/score receipt;
  // parallel range preparation leaves it false. Diagnostic only, not saved.
  bool serial_baseline_objective{};
  // Complete sparse trial reductions, before a later cancellation/output gate;
  // excludes promotion/replay validation. Queries counts successful returns.
  uint64_t sparse_trial_objectives{};
  // Exact source-removal cohorts are lane-private and baseline-epoch bound.
  // Counts include paid prefixes on failure; workspace is a payload maximum.
  uint64_t source_cohort_builds{},source_cohort_hits{},source_cohort_rebinds{};
  uint64_t source_ancestor_visits{},source_edge_visits{},source_seed_rows{},source_seed_entries{},source_seed_sites{};
  // Explicit completed cohort/member-buffer writes; provider copy counters
  // additionally include allocation-growth copies. Epoch is last observed.
  uint64_t source_copy_bytes{},source_workspace_bytes{},source_prepare_ns{},source_epoch{};
  // Parent/dependency visits replace whole child-adjacency scans in the
  // prepared sparse route. They are actual visits, not saved-work estimates.
  uint64_t parent_dependency_visits{};
  bool direct_sparse_build{};
  // Actual numerical forest construction, separate from destination query
  // reductions and promotion. Counts retain completed failed prefixes; bytes
  // and live record counts are maxima; copy bytes are the provider-reported
  // construction transfer delta, including explicit writes and growth copies.
  uint64_t numeric_source_builds{},numeric_source_completed{},numeric_source_hits{},numeric_source_work{};
  uint64_t numeric_source_node_site_cells{},numeric_source_edge_site_cells{},numeric_source_lookups{};
  uint64_t numeric_source_rows{},numeric_source_record_writes{},numeric_source_peak_records{};
  uint64_t numeric_source_map_initializations{},numeric_source_copy_bytes{};
  uint64_t numeric_source_payload_bytes{},numeric_source_workspace_bytes{},numeric_source_prepare_ns{};
};
// Coordinator-only maintenance, separate from candidate queries. Mask bytes
// count only dirty writes; parent_writes counts changed values, not all rows.
struct working_fitch_index_promotion_metrics {
  working_fitch_index_metrics work{};
  uint64_t mask_write_bytes{},parent_writes{},appended_rows{},reused_rows{};
  // Coordinator-only snapshots and adjusted support writes. Eviction drops
  // metadata ownership; fixed plane capacity remains until index release.
  uint64_t support_cache_old_mask_bytes{},support_cache_write_cells{},support_cache_evicted_rows{};
  uint64_t sparse_rows_replaced{},sparse_records_written{};
};


struct working_fitch_metrics {
  uint64_t nodes{}, edges{}, leaves{}, node_slots{}, edge_slots{}, active_sites{};
  // One bottom-up DP pass. Each active (node,site)/(edge,site) is counted once;
  // leaf lookups exclude fixed-UA lookups. Partial work survives failure.
  uint64_t tiles{}, dp_passes{}, node_site_cells{}, edge_site_cells{}, leaf_lookups{};
  // leaf_lookups above is logical leaf-site cells in BOTH policies. Actual
  // point calls are zero for stream. For a successful nonzero-site stream:
  // initializations=L, entries=sum(leaf sparse entries), advances=entries+L
  // (exactly one EOF per cursor). The UA retains ordinary point lookups.
  uint64_t leaf_point_lookups{}, leaf_cursor_initializations{}, leaf_cursor_advances{}, leaf_cursor_entries{};
  // One ordinary cursor and one lookahead per leaf, private to this query;
  // capacity*record_bytes is the allocated explicit cursor payload. All three
  // values are zero for point policy and zero-site streams.
  uint64_t leaf_cursor_record_bytes{}, leaf_cursor_capacity{}, leaf_cursor_workspace_bytes{};
  uint64_t score{}, ua_score{};
  // Maximum simultaneous explicit scratch payload, excluding allocation
  // headers. The query budget records complete owned/scratch peaks.
  uint64_t workspace_bytes{};
  genome_work genome{};
  genome_work leaf_projection_genome{};
  uint64_t topology_ns{}, discovery_ns{}, score_ns{}, total_ns{};
  // Coarse per-tile phase timers contained in score_ns, never per lookup.
  uint64_t leaf_projection_ns{}, internal_dp_ns{};
};

// Borrow a usable private topology and its frozen source for this call. The
// scratch budget must differ from BOTH input owners; input records, metrics and
// budgets are unchanged, even on failure. Scratch is fully released on return.
// The owner's latched UA is fixed (including an anchored source-parent boundary),
// and UA outgoing changes contribute to both score and ua_score. The UA
// component uses existing Fitch's subtree-optimum-mask tie policy, not the least
// boundary changes among every globally tied assignment. Leaf genomes and
// original reference coordinates determine the active site set; obsolete
// ancestral-only changes need not be visited. This is concrete A/C/G/T unit-cost
// Fitch, not weighted scoring. No snapshot, ancestral genomes or output graph
// are constructed. The one-pass work cap includes the UA node.
bool score_working_tree(const working_tree&, memory_budget&, const fitch_options&,
                        working_fitch_metrics&, error&) noexcept;

// Explicit leaf projection policy. Point is the backward-compatible control;
// stream scans each leaf's sparse entries monotonically over the same ascending
// active sites, using no genome copy, dense leaf/site matrix or persistent
// index. Topology validation, discovery, internal DP and fixed-UA policy are
// identical. All cursor state and observations are private and released on
// every return, including failed admission and budget failures.
bool score_working_tree(const working_tree&, memory_budget&, const fitch_options&,
                        working_fitch_leaf_access, working_fitch_metrics&, error&) noexcept;

}  // namespace ogi_phylo
