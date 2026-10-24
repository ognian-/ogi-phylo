#pragma once

#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {

class anchored_source;
class anchor_handle;
class working_tree;
class merge_preparation;
struct merge_prepared_add_report;

inline constexpr uint64_t merge_no_id = __UINT64_MAX__;

// IDs index this merge owner, not an imported graph or a transient snapshot.
// Records do not move when subsequent inputs grow the owner. Counts retain
// multiplicity, not original protobuf payloads: this is the documented
// larch-compatible scientific projection, not an archival merge format.
struct merge_node {
  uint64_t genome{}, partition{}, sample{merge_no_id}, leaves{};
  node_kind kind{node_kind::inner};
  uint64_t source_count{};
};
struct merge_edge {
  uint64_t parent{}, child{};
  float weight{};
  uint64_t source_count{};
};
// Attempted work in one ingestion projection path. A record/value counts when
// examined, including the item that fails validation. Shared updates and copied
// materialize/builds count actual calls, not mutation records or new genomes.
// Empty edges inherit without an update or copied batch. All fields are SUM.
struct merge_add_projection_work {
  uint64_t edges{}, mutation_records{}, allele_values{}, shared_updates{};
  uint64_t copied_materializations{}, copied_builds{};
};
struct merge_metrics {
  uint64_t graphs_added{}, source_nodes{}, source_edges{};
  uint64_t duplicate_nodes{}, duplicate_edges{};
  uint64_t unique_strings{}, unique_genomes{}, unique_leaf_sets{}, unique_partitions{};
  uint64_t index_bytes{}, stored_genome_nodes{}, stored_genome_entries{}, sharing_hits{};
  uint64_t add_ns{}, snapshot_ns{};
  // Attempted ingestion observations include rejected unusable-owner calls and
  // failed partial work. Legacy add_ns keeps its existing success-only boundary;
  // other legacy records/counters retain their existing partial-failure scopes.
  uint64_t add_calls{}, add_successes{}, add_failures{}, add_attempt_ns{};
  // Disjoint fixed phases fit inside attempted time (which includes cleanup).
  uint64_t add_setup_ns{}, add_projection_ns{}, add_alternative_ns{}, add_samples_ns{}, add_ranks_ns{};
  uint64_t add_canonical_ns{}, add_edges_ns{}, add_cycle_ns{}, add_statistics_ns{};
  merge_add_projection_work add_projection_work{}, add_alternative_work{};
  // All operation counters count actual entries/calls, including failures.
  // The alternative pass scans ALL edges, even when actual checks are zero.
  uint64_t add_alternative_scanned_edges{}, add_alternative_checks{}, add_genome_intern_attempts{};
  uint64_t add_samples{}, add_generated_names{}, add_rank_builds{}, add_rank_reuses{};
  uint64_t add_canonical_nodes{}, add_clade_edges{}, add_edge_intern_attempts{}, add_cycle_checks{};
  uint64_t add_statistics_leaf_sets{};
  // Actual bottom-up leaf path entries, including partial failures. Fallback
  // counts before normal construction; hit selects a constructed owner recipe.
  // Aliased identities may hit within the first add; these are SUM, not storage.
  uint64_t add_leaf_reuse_hits{}, add_leaf_reuse_fallbacks{};
  // Initial lexical-rank helper attempts only (not later rank reuse/guards).
  // SUM work, including partial helper failure; workspace is MAX touched
  // preallocated rank payload, not additional allocation or charged scratch.
  // Primary writes include copyback; initialization/inverse writes excluded.
  uint64_t add_rank_sort_calls{}, add_rank_sort_failures{}, add_rank_sort_passes{}, add_rank_sort_comparisons{};
  uint64_t add_rank_sort_primary_writes{}, add_rank_sort_auxiliary_writes{}, add_rank_sort_copyback_writes{};
  uint64_t add_rank_sort_workspace_bytes{};
  uint64_t planned_bytes{}, reserved_bytes{}, metadata_bytes{}, virtual_bytes{};
  uint64_t stored_leaf_set_nodes{}, stored_leaf_set_bytes{}, leaf_set_index_bytes{};
  uint64_t logical_leaf_memberships{}, leaf_union_calls{}, leaf_union_visits{}, leaf_sharing_hits{};
  uint64_t leaf_multiway_calls{}, leaf_multiway_operands{}, leaf_multiway_node_visits{};
  uint64_t leaf_multiway_new_branches{}, leaf_multiway_workspace_bytes{};
  uint64_t snapshot_clade_assignments{}, snapshot_plan_bytes{};
  uint64_t leaf_comparison_visits{}, leaf_comparison_shared_skips{}, leaf_members_enumerated{};
  uint64_t snapshot_genome_ns{}, snapshot_structure_ns{};
  uint64_t genome_branch_visits{}, genome_leaf_visits{}, genome_shared_subtrees_skipped{}, genome_shared_entries_skipped{};
  // Snapshot-local work includes failed attempts; durations are disjoint phase
  // totals. Older aggregate/finalization counters above remain success-only.
  uint64_t snapshot_calls{}, snapshot_failures{};
  uint64_t snapshot_key_ns{}, snapshot_order_ns{}, snapshot_clade_ns{}, snapshot_edge_sort_ns{};
  uint64_t snapshot_mutation_count_ns{}, snapshot_emit_ns{}, snapshot_mutation_write_ns{};
  uint64_t snapshot_leaf_placements{}, snapshot_internal_nodes{};
  uint64_t snapshot_genome_identity_comparisons{}, snapshot_genome_cached_comparisons{}, snapshot_genome_direct_comparisons{};
  uint64_t snapshot_partition_identity_comparisons{}, snapshot_partition_cached_comparisons{}, snapshot_partition_direct_comparisons{};
  uint64_t snapshot_genome_key_references{}, snapshot_genome_key_eligible_references{};
  uint64_t snapshot_genome_key_candidate_keys{}, snapshot_genome_key_candidate_references{}, snapshot_genome_key_coverage_rejections{};
  uint64_t snapshot_genome_key_selected_keys{}, snapshot_genome_key_selected_references{}, snapshot_genome_key_comparisons{};
  uint64_t snapshot_partition_key_references{}, snapshot_partition_key_eligible_references{};
  uint64_t snapshot_partition_key_candidate_keys{}, snapshot_partition_key_candidate_references{}, snapshot_partition_key_coverage_rejections{};
  uint64_t snapshot_partition_key_selected_keys{}, snapshot_partition_key_selected_references{}, snapshot_partition_key_comparisons{};
  uint64_t snapshot_key_plan_bytes{}, snapshot_clade_searches{}, snapshot_clade_probes{};
  // Sort work includes attempted calls. Primary writes include copyback;
  // workspace is the maximum reused payload, not an additional allocation.
  uint64_t snapshot_sort_calls{}, snapshot_sort_passes{}, snapshot_sort_comparisons{};
  uint64_t snapshot_sort_primary_writes{}, snapshot_sort_auxiliary_writes{}, snapshot_sort_copyback_writes{};
  uint64_t snapshot_sort_workspace_bytes{};
  // Shared-to-shared transfer work includes failed batches. Failures count
  // prepare/import errors, not later finalization errors (snapshot_failures).
  // Source/map bounds are maxima; zeroed bytes and other work are cumulative.
  // plan_ns is a subset of transfer_ns, not an additional phase to add.
  uint64_t snapshot_transfer_calls{}, snapshot_transfer_failures{}, snapshot_transfer_roots{};
  uint64_t snapshot_transfer_source_branches{}, snapshot_transfer_map_slots{}, snapshot_transfer_map_bytes{};
  uint64_t snapshot_transfer_zeroed_bytes{}, snapshot_transfer_branches{}, snapshot_transfer_memo_hits{};
  uint64_t snapshot_transfer_intern_attempts{}, snapshot_transfer_intern_hits{}, snapshot_transfer_new_branches{};
  uint64_t snapshot_transfer_ns{}, snapshot_transfer_plan_ns{}, snapshot_seed_check_ns{};
  // Last successful snapshot's destination-only retained storage, in all
  // genome modes. These are neither summed attempts nor historical maxima.
  uint64_t snapshot_output_genome_branches{}, snapshot_output_genome_branch_bytes{}, snapshot_output_genome_index_bytes{};
  uint64_t snapshot_mutation_count_edges{}, snapshot_mutation_write_edges{}, snapshot_mutation_count{}, snapshot_mutation_write{};
  genome_work snapshot_key_work{}, snapshot_order_work{}, snapshot_mutation_count_work{}, snapshot_mutation_write_work{};
  // Anchored additions reconstruct only the replacement, but this first
  // contract eagerly propagates unchanged occurrence counts with a serial
  // O(source nodes + source edges) map scan. Scan counters include excluded
  // source-clade records; outside counters count actual inherited increments.
  // Local nodes exclude synthetic UA; local edges include its attachment.
  // Logical counts describe the equivalent complete input, not local visits.
  uint64_t anchored_calls{}, anchored_successes{}, anchored_failures{}, anchored_attempt_ns{};
  uint64_t anchored_bind_ns{}, anchored_mapping_ns{}, anchored_map_bytes{};
  uint64_t anchored_setup_ns{}, anchored_validation_ns{}, anchored_local_ns{}, anchored_count_ns{}, anchored_statistics_ns{};
  uint64_t anchored_local_nodes{}, anchored_local_edges{}, anchored_clade_edges{};
  uint64_t anchored_outside_node_scans{}, anchored_outside_edge_scans{}, anchored_outside_nodes{}, anchored_outside_edges{};
  uint64_t anchored_logical_nodes{}, anchored_logical_edges{}, anchored_statistics_leaf_sets{};
  merge_add_projection_work anchored_projection_work{};
  // Typed working-tree ingestion also participates in ordinary add counters.
  // Validation uses the input working owner's temporary budget; all merge
  // scratch/state belongs to this owner. Slot scans include inactive history;
  // genome work observes exact endpoint-difference traversal, not imports.
  uint64_t working_calls{}, working_successes{}, working_failures{}, working_attempt_ns{};
  uint64_t working_validation_ns{}, working_node_slot_scans{}, working_edge_slot_scans{};
  genome_work working_projection_work{};
  // Proper-subset fragment ingestion is LOCAL occurrence history, not another
  // complete graph. UA/outside occurrences and complete/anchored input totals
  // remain unchanged. Work counts entered items, including the failing item.
  // Context discovery scans the frozen real-node prefix, not all stored edges.
  uint64_t fragment_calls{}, fragment_successes{}, fragment_failures{}, fragment_attempt_ns{};
  uint64_t fragment_setup_ns{}, fragment_validation_ns{}, fragment_local_ns{}, fragment_context_ns{}, fragment_statistics_ns{};
  uint64_t fragment_local_nodes{}, fragment_internal_edges{}, fragment_context_attachments{};
  uint64_t fragment_context_node_scans{}, fragment_context_partition_probes{}, fragment_statistics_leaf_sets{};
  merge_add_projection_work fragment_projection_work{};
};

// Per-call final-context work, separate from every legacy fragment_* counter.
// Phase durations are disjoint active work; the outer batch total also includes
// cleanup. Attempted item counts include partial work on failure.
struct fragment_context_work {
  uint64_t setup_ns{}, validation_ns{}, local_ns{}, context_ns{}, statistics_ns{};
  uint64_t local_nodes{}, internal_edges{}, context_attachments{};
  uint64_t context_node_scans{}, context_partition_probes{}, statistics_leaf_sets{};
  merge_add_projection_work projection{};
};
// One prepared anchored-TREE import. Source geometry includes its synthetic UA;
// actual local node/edge work excludes UA/attachment. No complete-input history
// or outside occurrence is added. Phase times in work are disjoint; genome and
// leaf transfer times below are nested in work.local_ns, not additional phases.
struct merge_prepared_fragment_report {
  bool attempted{}, local_staged{}, attached{};
  uint64_t source_nodes{}, source_edges{}, boundary_entries{}, context_prefix_nodes{}, rank_map_bytes{};
  uint64_t transfer_roots{}, transfer_map_bytes{}, transfer_ns{};
  // Real bottom-up visits include reused leaf occurrences; partition entries
  // count actual mapped inner-clade operands (no UA or reused leaf singleton).
  uint64_t structural_nodes{}, structural_partition_entries{};
  uint64_t leaf_transfer_roots{}, leaf_transfer_source_branches{}, leaf_transfer_map_bytes{};
  uint64_t leaf_transfer_branches{}, leaf_transfer_memo_hits{}, leaf_transfer_union_calls{};
  uint64_t leaf_transfer_union_visits{}, leaf_transfer_new_branches{}, leaf_transfer_ns{};
  fragment_context_work work{};
  uint64_t total_ns{};
  errc problem{errc::none}; uint64_t problem_offset{};
};
struct fragment_context_input_report {
  bool stage_attempted{}, staged{}, attach_attempted{}, attached{};
  errc problem{errc::none};
  uint64_t problem_offset{}, stage_ns{}, attach_ns{};
};
struct fragment_context_batch_report {
  bool attempted{}, complete{};
  uint64_t count{}, stage_attempted{}, staged{}, attach_attempted{}, attached{};
  // Zero until ALL inputs stage; otherwise the frozen prefix INCLUDING UA.
  uint64_t final_prefix_nodes{}, total_ns{};
  errc problem{errc::none};
  uint64_t problem_offset{};
  fragment_context_work work{};
  fragment_context_input_report inputs[3]{};
};
// Stage-only prepared transfer observations. Status/active stage and attachment
// times live in common.inputs; these are not copied single-import totals or
// successful attachments. work is also included in common.work, not extra work.
struct prepared_fragment_stage_work {
  uint64_t source_nodes{}, source_edges{}, boundary_entries{}, rank_map_bytes{};
  uint64_t transfer_roots{}, transfer_map_bytes{}, transfer_ns{};
  uint64_t structural_nodes{}, structural_partition_entries{};
  uint64_t leaf_transfer_roots{}, leaf_transfer_source_branches{}, leaf_transfer_map_bytes{};
  uint64_t leaf_transfer_branches{}, leaf_transfer_memo_hits{}, leaf_transfer_union_calls{};
  uint64_t leaf_transfer_union_visits{}, leaf_transfer_new_branches{}, leaf_transfer_ns{};
  fragment_context_work work{};
};
struct prepared_fragment_context_batch_report {
  fragment_context_batch_report common{};
  prepared_fragment_stage_work stages[3]{};
};
struct prepared_subdag_stage_work : prepared_fragment_stage_work {
  uint64_t source_edge{}, source_parent{}, source_root{}, selected_nodes{}, selected_edges{}, selected_leaves{};
  // Retained-session rows only: actual stage DELTAS. transfer_roots remains
  // this row's logical attempts; transfer_map_bytes is the SHARED capacity
  // high-water after this row, not additive per-row owned memory.
  bool reused_transfer{};
  uint64_t transfer_branches{}, transfer_memo_hits{}, transfer_zeroed_bytes{}, transfer_memo_copy_bytes{};
};
struct prepared_subdag_transfer_work {
  bool attempted{}, prepared{}, poisoned{}, released{};
  // Planned zero-based interval; uses counts actual cache-using stage entries.
  uint64_t first_input{}, last_input{}, uses{};
  // ONE retained session's cumulative work/capacity, including failed prefixes.
  uint64_t source_branches{}, calls{}, roots{}, branches{}, memo_hits{};
  uint64_t zeroed_bytes{}, memo_copy_bytes{}, memo_grows{}, dense_promotions{}, map_slots{}, map_bytes{};
  // plan_ns overlaps allocation work in stage transfer_ns. Cleanup is outside
  // row work, in common.total_ns, before suffix stages/final attachment.
  uint64_t plan_ns{}, cleanup_ns{};
};
struct prepared_subdag_context_batch_report {
  fragment_context_batch_report common{};
  prepared_subdag_stage_work stages[3]{}; // Actual stage-only work, no prep/validation replay.
  // ALL exact borrowed D stores eligible for shared->shared transfer (ABC=3),
  // not graph/byte equality. N<=3 permits at most ONE source used repeatedly.
  uint64_t unique_transfer_sources{};
  prepared_subdag_transfer_work transfer{}; // Repeated source only; otherwise zero.
};

// One directly selected proper-subset DAG; no intermediate graph or borrowed
// state survives return. Selection counters are actual visits; its scratch
// bytes are the sum of live selector buffer capacities. Alternative work is
// nested inside fragment.work.local_ns, not an additional disjoint phase.
struct subdag_selection_report {
  uint64_t source_edge{}, source_parent{}, source_root{}, source_nodes{}, source_edges{};
  uint64_t selected_nodes{}, selected_edges{}, selected_leaves{}, boundary_entries{};
  bool source_validated{}, selection_complete{};
  uint64_t selection_ns{}, selection_scratch_bytes{}, source_node_scans{};
  uint64_t selection_node_visits{}, selection_edge_visits{}, selection_incoming_scans{};
  uint64_t alternative_ns{}, alternative_scanned_edges{}, alternative_checks{};
  merge_add_projection_work alternative_projection{};
};
struct subdag_context_report : subdag_selection_report {
  fragment_context_batch_report fragment{};
};
struct subdag_context_request {
  const graph* donor{};
  uint64_t source_edge{};
};
struct subdag_final_selection_report : subdag_selection_report {
  // First zero-based selection sharing this immutable donor, NOT common row+1.
  uint64_t validation_input{};
  bool validation_attempted{}, validation_reused{};
  uint64_t donor_validation_ns{};
};
struct subdag_context_final_report {
  fragment_context_batch_report fragment{};
  // Distinct donors is set after ALL cheap checks; other totals are actual work.
  uint64_t unique_donors{}, donor_validation_attempts{}, donors_validated{};
  uint64_t donor_validation_reuses{}, donor_validation_ns{};
  subdag_final_selection_report inputs[3]{};
};

struct retained_subdag_state {
  uint64_t intent_count{}, matched_intents{}, reconciled_prefix_nodes{};
  bool dirty{};
};
struct retained_subdag_stage_report {
  subdag_selection_report selection{};
  fragment_context_work work{};
  bool attempted{}, local_staged{}, retained{};
  uint64_t intent_index{merge_no_id}, intent_count{}, total_ns{};
  errc problem{errc::none};
  uint64_t problem_offset{};
};
// Compact TREE staging only, not a selected-DONOR traversal. Source geometry
// includes synthetic UA; local nodes/internal edges exclude it, while projection
// includes its boundary edge. All work is actual current-call work. A completed
// local stage is not an appended intent or overall success; failure can retain
// either partial state or a complete intent in a poisoned destroy-only owner.
struct retained_fragment_stage_report {
  uint64_t source_nodes{}, source_edges{};
  fragment_context_work work{};
  bool attempted{}, local_staged{}, retained{};
  uint64_t intent_index{merge_no_id}, intent_count{}, total_ns{};
  errc problem{errc::none};
  uint64_t problem_offset{};
};
struct retained_subdag_reconcile_report {
  bool attempted{}, waiting{}, ready{};
  uint64_t intent_count{}, waiting_intents{}, first_waiting{merge_no_id}, prefix_nodes{};
  uint64_t preflight_root_visits{}, preflight_node_scans{}, preflight_partition_probes{}, preflight_matches{};
  uint64_t processed_intents{}, preflight_ns{}, total_ns{};
  // Context work is COMMIT only; preflight is a separate disjoint phase.
  fragment_context_work work{};
  errc problem{errc::none};
  uint64_t problem_offset{};
};

// Optional owner-local layout reuse. Counts and durations describe this call,
// including partial failed work, not cumulative owner metrics. plan_bytes is
// retained buffer PAYLOAD capacity; the MERGE budget remains the exact charged
// current/peak. prepare_ns is inside total_ns; transfer_plan_ns is inside
// transfer_ns and seed_check_ns is inside finalize_ns, not additive phases.
struct snapshot_plan_report {
  bool attempted{}, hit{}, built{}, invalidated{}, valid{};
  uint64_t source_nodes{}, source_edges{}, active_edges{}, mutations{};
  uint64_t plan_bytes{}, prepare_ns{}, total_ns{};
  uint64_t key_ns{}, order_ns{}, clade_ns{}, edge_sort_ns{}, mutation_count_ns{};
  uint64_t emit_ns{}, mutation_write_ns{}, transfer_ns{}, transfer_plan_ns{};
  uint64_t seed_check_ns{}, finalize_ns{};
  uint64_t clade_assignments{}, sort_calls{}, mutation_count_edges{}, mutation_write_edges{};
  uint64_t transfer_calls{}, transfer_roots{};
  errc problem{errc::none};
  uint64_t problem_offset{};
};

class merge_dag;
// Borrowed membership view of the owner's call-entry partition prefix. The
// initialized owner outlives this value and every synchronous query. Later
// serial additions may grow indexes, but queries never overlap owner mutation.
struct merge_partition_view {
  const merge_dag* owner{};
  uint64_t partition_prefix{};
};
struct merge_partition_novelty_report {
  bool attempted{}, complete{};
  uint64_t partition_prefix{}, leaves{}, unknown_leaves{}, inner_nodes{};
  uint64_t existing_partitions{}, novel_partitions{};
  uint64_t query_branches{}, memo_bytes{}, lookup_roots{}, lookup_branches{};
  uint64_t lookup_memo_hits{}, lookup_index_probes{}, lookup_missing_branches{}, total_ns{};
  errc problem{errc::none}; uint64_t problem_offset{};
};
struct merge_prepared_partition_novelty_report {
  bool attempted{}, complete{};
  uint64_t partition_prefix{}, source_nodes{}, prepared_nodes{}, names{}, unknown_names{};
  uint64_t physical_inner_nodes{}, unique_inner_labels{}, duplicate_inner_labels{};
  uint64_t existing_labels{}, novel_labels{};
  // Temporary buffers and label hash slots only; excludes leaf-store backing /
  // index, pool overhead and the two separately reported memo maps.
  // rank_map_bytes is INCLUDED in payload_bytes, not an additional charge.
  uint64_t payload_bytes{}, rank_map_bytes{}, transfer_map_bytes{}, lookup_memo_bytes{};
  uint64_t source_branches{}, transfer_roots{}, transfer_branches{}, transfer_memo_hits{};
  uint64_t transfer_union_calls{}, transfer_union_visits{}, query_branches{};
  uint64_t lookup_roots{}, lookup_branches{}, lookup_memo_hits{}, lookup_index_probes{}, lookup_missing_branches{};
  // Whole QUERY budget after scratch retires; peak may include earlier work.
  uint64_t query_current_bytes{}, query_peak_bytes{}, total_ns{};
  errc problem{errc::none}; uint64_t problem_offset{};
};
struct merge_impl;
class merge_dag {
  memory_budget* memory_{};
  merge_impl* impl_{};
  bool snapshot_impl(graph&, const load_options&, snapshot_plan_report*, error&) const noexcept;
 public:
  mutable merge_metrics metrics{};
  merge_dag() noexcept = default;
  ~merge_dag();
  merge_dag(const merge_dag&) = delete;
  merge_dag& operator=(const merge_dag&) = delete;
  // This owner always uses an ordinary reference UA; root_boundary options
  // are unsupported here and for snapshots. Anchored input has its own API.
  bool initialize(const load_options&, error&) noexcept;
  // Native owner revision, independent of metrics. Accepted mutating calls
  // advance once even for duplicate occurrences/weights or a poisoned partial
  // prefix. Real retained reconciliation advances before attachment/cursor
  // writes; READY no-op/WAITING, snapshots and const queries do not advance.
  // Overflow rejects before owner mutation. Zero means no mutation yet (also
  // uninitialized); a poisoned owner's last revision remains observable.
  uint64_t mutation_revision() const noexcept;
  // No owner allocation, interning, ledger/counter or layout mutation. TREE
  // queries count real inner-node child-clade partitions (UA/leaves excluded),
  // independent of genotypes. Unique nonempty explicit leaf names are required;
  // an unknown name makes every containing inner partition novel. Proper rank
  // holes map by exact binary names into this owner's lexical ranks. This is
  // not general-DAG canonical-label multiplicity. QUERY must be a distinct
  // private budget, not the owner or source budget; all its scratch retires on
  // return. Query report/error/view outputs must not alias either graph owner
  // or its payload; QUERY itself must not contain either owner. Errors do not
  // poison or change the owner/view/source. No genome validation/projection is
  // performed: this query checks TREE topology and explicit identities only.
  bool capture_partition_view(merge_partition_view&, error&) const noexcept;
  bool count_novel_tree_partitions(const merge_partition_view&, const graph&,
                                    memory_budget& query, merge_partition_novelty_report&,
                                    error&) const noexcept;
  // Ready STRUCTURAL complete/anchored/selected preparations only. Count
  // unique INNER (exact projected genome, local child-clade partition) labels,
  // excluding UA/leaves. Presence in the captured owner prefix ignores genome.
  // Unknown names make only containing labels novel. All borrowed owner,
  // preparation and source bytes/ledgers stay immutable through return. QUERY
  // is distinct from all three budgets; every private scratch owner retires.
  // As with TREE queries, report/error/view/QUERY must not overlap the borrowed
  // owners or their payload. Errors never poison or change those owners.
  bool count_novel_prepared_partitions(const merge_partition_view&, const merge_preparation&,
                        memory_budget& query, merge_prepared_partition_novelty_report&,
                        error&) const noexcept;
  // Complete semantically valid reference-UA inputs only. References must
  // match byte for byte, and one sample identity must have one genome.
  // Genomes are projected from edge records; invalid cached handles are
  // ignored. A valid nonempty cached UA is rejected as a fixed boundary:
  // handles cannot distinguish a deliberately substituted valid UA cache.
  // An unsuccessful add poisons: destruction is safe, further additions/snapshots fail.
  // This deliberately simple failure contract avoids publishing partial work.
  bool add(const graph&, error&) noexcept;
  // Explicit prepared path: borrow a successful immutable preparation/source
  // through return, transfer genomes once, then publish in source order.
  // Structural preparations also supply exact lexical/clade labels: import
  // proves the identical binary-name universe and transfers their set roots,
  // without repeating name generation, rank sorting or source clade unions.
  // No mutation projection is repeated. Each import
  // contributes one input occurrence; accepted failures poison as ordinary add.
  bool add_prepared(const merge_preparation&, merge_prepared_add_report&, error&) noexcept;
  // Serial ingestion of the active complete topology. The usable working
  // owner and its frozen source/genome store must remain alive and unmodified
  // until return; this merge owner retains no borrowed pointers or handles.
  // Reference-UA only. Project exact endpoint changes in the same traversal,
  // sample and edge order as working.snapshot -> ordinary add, without an
  // intermediate graph, source-history import map or mutation array. Input
  // topology validation may allocate against its private working budget.
  // Any failure poisons this merge owner, including input/budget rejection.
  bool add(const working_tree&, error&) noexcept;
  // Bind one immutable complete source generation to an empty initialized
  // owner, ingesting it once and retaining runtime-to-canonical maps. Atlas,
  // source and their budgets outlive this owner and its handles. Mapping time
  // is a subset of bind time, which includes the initial ordinary add.
  bool bind_source(const anchored_source&, error&) noexcept;
  // Preparation is read-only and does not poison on failure. Handles bind the
  // source generation, exact complete clade, attachment and destination owner.
  bool prepare_anchor(uint64_t source_node, anchor_handle&, error&) const noexcept;
  // Adds the independent complete variant source[anchor := replacement].
  // Replacement node0 is synthetic UA fixed to the original source parent's
  // genome; its sole clade0 edge attaches the real root. Real inner nodes have
  // at least two children. Samples/leaf genomes and outside states stay fixed.
  // Repeated, nested and disjoint anchors refer to the same frozen generation.
  // Failed additions poison; unchanged outside occurrence counts are eager.
  bool add_anchored(const anchor_handle&, const graph& replacement, error&) noexcept;
  // Ingest a compact proper-subset TREE into every existing matching child-
  // clade context. An ordinary complete input must seed this owner first.
  // Node0's valid owned genome is the explicit synthetic-UA boundary (empty is
  // allowed), used only to reconstruct absolute fragment genomes, NOT to filter
  // matching parent genomes. Every real inner node branches; each leaf has one
  // existing nonempty sample identity and its unchanged absolute genome.
  // Reject multiple aliases, empty explicit compatibility names and disagreement
  // between compatibility/sole-sample names. Supplied graph caches must be
  // semantically consistent; destination states are rebuilt from actual edges.
  // Match every real inner node in the call-entry canonical prefix with an
  // exactly equal child-clade sample set. No-match, full-universe and matching-
  // unary inputs fail; there is no UA fallback or future orphan queue.
  // Real fragment nodes/internal edges occur once, attachment edges once per
  // context. UA/outside and complete-input occurrence counts stay unchanged.
  // No borrowed source state survives return. Any failure poisons this owner.
  bool add_fragment_contexts(const graph&, error&) noexcept;
  // Consume an explicit initialize_fragment artifact after all caller preparation
  // jobs join. Match the same call-entry child-clade contexts as the raw TREE
  // route; partial lexical ranks are rebuilt by memoized destination unions.
  // All borrowed source/artifact state stays immutable through return. Every
  // real node/internal edge is counted once; failures poison, including no-match
  // or zero accepted attachments. An empty anchored UA is not a complete input.
  bool add_fragment_prepared_contexts(const merge_preparation&,
                                      merge_prepared_fragment_report&, error&) noexcept;
  // Stage 1..3 borrowed fragments before matching ANY root, then reconcile each
  // root against ONE final canonical prefix. Eligibility/weights/local history
  // match add_fragment_contexts, but later inputs CAN provide earlier contexts.
  // Attachments add no partitions, so one pass needs no fixpoint or orphan queue.
  // The original ordered API and all legacy metrics.fragment_* stay unchanged.
  // Reports own disjoint active stage/attach work, never intervening wait time.
  // Staged is not attached; attached completes ONE root's scan, not the batch or
  // a later snapshot. All-staged/first-unmatched leaves later rows stage-only.
  // A global final-statistics failure can have attached==count but !complete.
  // Invalid arity/pointers reject without indexing; count is zero for invalid
  // spans. ANY failure poisons an initialized usable owner, even bad arity.
  // No borrowed state survives return; only destruction is supported on failure.
  bool add_fragments_final_contexts(const graph* const* fragments, size_t count,
                                    fragment_context_batch_report&, error&) noexcept;
  // ALL anchored preparations must have joined before entry. Stage EVERY
  // logical occurrence in request order, then attach against ONE post-stage
  // prefix, including contexts created by later rows. Same poison/local counts
  // as raw final mode; legacy fragment_* counters remain untouched. No borrowed
  // artifact/source/map survives return. Invalid requests also poison.
  bool add_fragments_prepared_final_contexts(const merge_preparation* const*, size_t,
                                             prepared_fragment_context_batch_report&, error&) noexcept;
  // Joined selected_dag artifacts only. Every logical occurrence stages once,
  // then ALL roots attach against ONE final prefix, including late contexts.
  // No selector/projection/label computation repeats here. Native failure poisons
  // its real partial prefix, even invalid requests/added0; only owned IDs survive.
  // Repeated borrowed D stores share one transfer over their first..last row
  // interval, releasing before suffix stages/final attachment. A,B,A can hold
  // A's map alongside B's local map, charged to the same MERGE limit.
  bool add_subdags_prepared_final_contexts(const merge_preparation* const*, size_t,
                                           prepared_subdag_context_batch_report&, error&) noexcept;
  // Fully validate ordinary DONOR before trusting the selected edge parent's
  // absolute genome. Select its child's closed descendant DAG, retain all local
  // alternatives/shared descendants once, and attach its root to every matching
  // context. SOURCE_EDGE is a current runtime edge with a real non-UA parent.
  // Selected leaves have unique existing identities/unchanged genomes; distinct
  // child clades branch/disjointly partition and alternatives have equal sets.
  // All-local-before-attach semantics, one batch row, legacy fragment_* untouched.
  // Any failure poisons a usable owner, including an invalid selected edge.
  bool add_subdag_contexts(const graph& donor, uint64_t source_edge,
                           subdag_context_report&, error&) noexcept;
  // ALL cheap request checks precede local work; stage every selected DAG before
  // attaching any root against one final canonical prefix. Full donor validation
  // is reused only for identical immutable pointers WITHIN this synchronous call,
  // never inferred from BASE ingestion/prior calls. Every row contributes local
  // science/history once, including repeated selectors. First donor row owns
  // validation time; later reuse rows have zero actual donor-validation time.
  // Source-sized scratch retires per stage; only owned root/weight IDs remain.
  // Invalid spans report count0 without indexing. ANY failure poisons; reports
  // retain staged/attached/actual-prefix distinctions, not publication success.
  bool add_subdags_final_contexts(const subdag_context_request*, size_t count,
                                  subdag_context_final_report&, error&) noexcept;
  // Stage one owned root intent without attaching it. Full DONOR validation is
  // repeated EVERY call; no source pointer/boundary handle escapes. Local history
  // occurs once per stage, even repeated selectors. A failed usable call poisons.
  // Source-sized scratch retires before return; intent storage uses this budget.
  bool stage_subdag_contexts(const graph& donor, uint64_t source_edge,
                             retained_subdag_stage_report&, error&) noexcept;
  // Stage a proper-subset compact TREE using its valid OWN fixed-UA boundary,
  // empty or nonempty, with strict source semantics (unlike ordinary add's
  // mutation-authoritative cache policy). The boundary reconstructs absolute
  // genomes, never filters matching parent contexts. No attachment occurs yet;
  // local history happens once and only owned root/weight IDs survive. Reuse
  // the existing all-root reconciliation for mixed TREE/DAG intents. Helper
  // scratch retires before append. Any failed usable call poisons; reports
  // distinguish helper completion, intent retention and final statistics.
  bool stage_fragment_contexts(const graph&, retained_fragment_stage_report&, error&) noexcept;
  // Preflight ALL roots before any attachment/cursor writes. Missing contexts
  // return true/WAITING with no graph-history change and a still-usable owner.
  // First successful match scans the whole prefix; later calls backfill only NEW
  // canonical parent IDs. No new science means idempotent zero attachment work.
  // Commit/malformed failures poison; no rollback is promised for failed commits.
  bool try_reconcile_subdag_contexts(retained_subdag_reconcile_report&, error&) noexcept;
  // Readiness follows CURRENT node/intent counts, including legacy ingestion's
  // canonical growth. Only explicit stage calls create retained root intents.
  retained_subdag_state retained_subdag_status() const noexcept;
  // Canonical structural ordering is independent of input IDs and add order.
  // Equal-weight ties retain the first stored float, including its zero sign,
  // matching larch2. Repeated snapshots of a fixed owner are deterministic.
  // The destination must be a fresh graph; snapshot failure does not poison
  // this owner. Destroy a partially initialized destination before retrying.
  // Dirty/unresolved retained intents reject WITHOUT poisoning; reconcile first.
  bool snapshot(graph&, const load_options&, error&) const noexcept;
  // Reuse only an owner-owned N/E-stamped canonical layout, charged NONscratch
  // to MERGE. Weights/history stay live. EVERY output has fresh storage/genome
  // transfer/finalization; no destination handles/maps escape. Topology growth
  // rebuilds; optional plan/output failure is nonpoison and safely retryable.
  bool snapshot_prepared(graph&, const load_options&, snapshot_plan_report&, error&) const noexcept;
  bool usable() const noexcept;
  uint64_t node_count() const noexcept;
  uint64_t edge_count() const noexcept;
  const merge_node& node_at(uint64_t) const noexcept;
  const merge_edge& edge_at(uint64_t) const noexcept;
};

}  // namespace ogi_phylo
