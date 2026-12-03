#pragma once

#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/radius_spr_optimizer.hpp>
#include <ogi_phylo/rs_tree.hpp>
#include <ogi_phylo/rs_fold.hpp>
#include <ogi_phylo/rs_spr.hpp>
#include <ogi_phylo/rs_spr_descent_session.hpp>
#include <ogi_phylo/rs_chart_session.hpp>
#include <ogi_phylo/rs_chart_builder.hpp>
#include <ogi_phylo/rs_conditional_chart.hpp>
#include <ogi_phylo/rs_context.hpp>
#include <ogi_phylo/rs_local_spr.hpp>
#include <ogi_phylo/rs_local_spr_search.hpp>
#include <ogi_phylo/rs_local_spr_session.hpp>
#include <ogi_phylo/rs_local_contributors.hpp>
#include <ogi_phylo/rs_local_construction.hpp>
#include <ogi_phylo/rs_local_rich_sweep.hpp>
#include <ogi_phylo/rs_local_part_round.hpp>
#include <ogi_phylo/rs_local_session.hpp>
#include <ogi_phylo/rs_local_scaffold_domain.hpp>
#include <ogi_phylo/rs_locus_trajectory.hpp>
#include <ogi_phylo/rs_part_types.hpp>
#include <ogi_phylo/rs_locus_round.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/save_newick.hpp>
#include <ogi_phylo/fasta_newick.hpp>
#include <ogi_phylo/vcf.hpp>
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/larch3_native_dag_chart.hpp>
#include <ogi_phylo/larch3_native_chart_session.hpp>
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/diverse_sampling.hpp>
#include <ogi_phylo/retained_spr.hpp>
#include <ogi_phylo/scored_spr.hpp>
#include <ogi_phylo/radius_spr.hpp>
#include <ogi_phylo/radius_spr_descent.hpp>
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/radius_spr_prefix.hpp>
#include <ogi_phylo/validation_batch.hpp>
#include <ogi_phylo/anchored.hpp>
#include <ogi/coro/stop_token.hpp>
#include <stdio.h>

namespace ogi_phylo::larch3 {
class grammar_union_trace;
namespace detail {struct conditional_preorder_spec;struct conditional_plan_access;struct conditional_bank_binding;class staged_graph_output;struct productive_checkpoint_sink;}

class workspace;
}
namespace ogi_phylo {
class anchored_retained_session;struct rs_local_induced_optimize_limits;
struct native_enrichment_round_policy;struct native_grammar_price_limits;
struct native_enrichment_admission_policy;
struct native_chart_part_selection_limits;struct native_chart_part_extraction_limits;struct native_chart_frontier_summary_limits;
}
namespace ogi_phylo::larch3 {
struct resident_native_enrichment_report;struct resident_native_grammar_price_report;
struct resident_merger_enrichment_report;
struct resident_native_chart_part_plan_report;struct resident_native_chart_part_extraction_report;struct resident_native_chart_part_summary_report;
struct resident_native_chart_context_report;
struct resident_native_chart_portfolio_report;
struct resident_native_chart_enrich_report;
struct resident_native_chart_join_report;

// Application owners are independent of the command source/refinement graph.
// A handle never extends borrowed graph-view lifetimes and is workspace-local.
struct object_handle { uint32_t slot{__UINT32_MAX__}; uint64_t generation{}; const workspace* owner{}; };
struct rs_fold_handle { uint32_t slot{__UINT32_MAX__}; uint64_t generation{}; const workspace* owner{}; };
struct rs_part_bank_handle { uint64_t generation{}; const workspace* owner{}; };
struct rs_spr_session_handle { uint64_t generation{}; const workspace* owner{}; };
struct rs_local_spr_session_handle { uint64_t generation{}; const workspace* owner{}; };
struct rs_descent_session_handle { uint64_t generation{}; const workspace* owner{}; };
struct rs_chart_session_handle { uint64_t generation{}; const workspace* owner{}; };
struct rs_chart_builder_handle { uint64_t generation{}; const workspace* owner{}; };
struct rs_conditional_chart_builder_handle { uint64_t generation{}; const workspace* owner{}; };
struct rs_conditional_chart_session_handle { uint64_t generation{}; const workspace* owner{}; };
struct rs_local_domain_handle { uint64_t generation{}; const workspace* owner{}; };
enum class object_kind : uint8_t { loaded_dag, sampled_tree, merged_result, fitch_tree, anchored_fragment, imported_tree, rs_fold };
struct object_stats {
  object_handle handle{};
  uint64_t nodes{}, edges{}, mutations{}, owned_bytes{}, load_number{};
  object_kind kind{};
  uint64_t native_clade_repair_work{}, native_clade_groups_repaired{}, native_clade_edges_reassigned{};
};
struct run_handle { uint64_t generation{}; const workspace* owner{}; };
struct merger_handle { uint64_t generation{}; const workspace* owner{}; };
enum class merger_phase : uint8_t { ready, staged, waiting, failed };
enum class run_phase : uint8_t { ready, active, exhausted, failed, finalized };
struct run_stats {
  run_handle handle{};
  object_handle source{};
  run_phase phase{run_phase::ready};
  uint64_t planned_waves{}, planned_trials{}, attempted_waves{}, completed_waves{};
  uint64_t completed_trials{}, query_count{}, accepted{}, ties{}, worse{}, exhausted{};
  uint64_t planned_publications{}, requested_publications{}, committed_publications{};
  uint64_t generation{}, owned_bytes{}, owned_peak_upper_bound_bytes{}, reserved_bytes{};
  uint64_t last_wave_committed{}, failed_jobs{}, cancelled_jobs{};
  errc problem{errc::none};
  uint64_t problem_offset{};
};
struct clade_query {
  uint64_t cursor{}, min_leaves{2}, max_leaves{2048}, scan_nodes{4096}, limit{16};
};
struct clade_row {
  uint64_t node{}, parent{}, edge{};
  int64_t source_id{};
  uint64_t preorder_begin{}, preorder_end{}, subtree_nodes{}, subtree_leaves{}, fragment_nodes{};
};
struct clade_page {
  object_handle source{};
  uint64_t source_nodes{}, source_edges{}, prepared_nodes{}, prepared_edges{};
  uint64_t examined{}, row_count{}, next_cursor{}, index_bytes{}, prepare_ns{}, scan_ns{};
  bool done{}, reused_atlas{};
};
struct resident_extraction_budget {
  uint64_t limit_bytes{}, current_bytes{}, peak_bytes{}, scratch_peak_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{};
};
struct resident_extraction_report {
  object_handle source{};
  uint64_t source_node{}, source_parent{}, source_edge{}, preorder_begin{}, preorder_end{};
  uint64_t subtree_nodes{}, subtree_leaves{}, boundary_entries{}, reserved_bytes{};
  // Actual sizes after successful extraction, even if verification/publication
  // later fails. Zero before a complete extracted graph exists.
  uint64_t output_nodes{}, output_edges{}, output_mutations{}, output_alleles{};
  // Exact native observations, including whatever a failed attempt reached.
  anchored_source_metrics atlas{};
  anchored_extraction_metrics extraction{};
  bool atlas_prepared{}, anchor_prepared{}, extracted{}, verified{}, published{}, cancelled{};
  // Whole current-attempt phases, not only successful native subphase timers.
  uint64_t atlas_prepare_ns{}, anchor_prepare_ns{}, extract_ns{}, verification_ns{}, total_ns{};
  // Controller is always retired. Output current is retained only on publish;
  // total peaks and scratch-tagged peaks describe different storage scopes.
  resident_extraction_budget controller{}, output{};
};
struct resident_extraction_job_report {
  // Valid only after the entire batch publishes. A verified-but-discarded
  // sibling retains its actual work/peaks, not a live workspace handle.
  object_handle handle{};
  uint64_t source_node{}, source_parent{}, source_edge{}, preorder_begin{}, preorder_end{};
  uint64_t subtree_nodes{}, subtree_leaves{}, boundary_entries{};
  uint64_t output_nodes{}, output_edges{}, output_mutations{}, output_alleles{};
  anchored_extraction_metrics extraction{};
  bool anchor_prepared{}, extracted{}, verified{}, published{}, cancelled{};
  errc problem{errc::none};
  uint64_t problem_offset{};
  uint64_t anchor_prepare_ns{}, extract_ns{}, verification_ns{};
  resident_extraction_budget output{};
};
struct resident_extraction_batch_report {
  object_handle source{};
  uint64_t count{}, published{}, reserved_bytes{};
  // ONE shared preparation, never duplicated into the per-output records.
  anchored_source_metrics atlas{};
  bool atlas_prepared{}, cancelled{};
  uint64_t atlas_prepare_ns{}, total_ns{};
  resident_extraction_budget controller{};
  resident_extraction_job_report jobs[4]{};
};
struct resident_parallel_extraction_report {
  resident_extraction_batch_report common{};
  sampling_batch_metrics runtime{}; // Actual prepared executor geometry, not SUM with controller.
  anchored_extraction_batch_metrics batch{};
  anchored_job_status status[4]{};
  bool attempted[4]{}; // Native entry, distinct from queued cancellation.
  // Actual pre-batch CURRENT after legitimate MAIN output-wrapper allocations.
  // Controller includes the ONE atlas and runtime; held LIMITs stay in common.
  uint64_t source_current_bytes{}, controller_current_bytes{};
};
struct workspace_graph_row {
  // Historical name: one tagged named-object row. Fold nodes/edges are local
  // stored form/alternative counts, not reachable displays or parent records;
  // its handle cannot borrow a native graph.
  char name[64]{};
  object_handle handle{};
  object_kind kind{};
  uint64_t nodes{}, edges{}, mutations{}, load_number{};
  bool private_budget{};
  // Fold rows observe a shared backing budget. Row values are not additive;
  // snapshot totals count each holder once, even without a named source slot.
  uint64_t private_owned_bytes{}, private_reserved_bytes{};
};
struct workspace_run_row {
  char name[64]{};
  run_handle handle{};
  run_phase phase{};
  object_handle source{};
};
struct resident_merge_budget {
  uint64_t limit_bytes{}, current_bytes{}, peak_bytes{}, scratch_peak_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{};
};
struct merger_stats {
  merger_handle handle{};
  merger_phase phase{merger_phase::ready};
  retained_subdag_state retained{};
  uint64_t nodes{}, edges{};
  resident_merge_budget merger{};
  uint64_t owned_bytes{}, reserved_bytes{}, owned_peak_upper_bound_bytes{};
  errc problem{errc::none};
  uint64_t problem_offset{};
};
struct workspace_merger_row {
  char name[64]{};
  merger_stats status{};
};
struct workspace_part_bank_row {
  char name[64]{};
  rs_part_bank_handle handle{};
  uint64_t version{},anchor_cut{},donor_count{},slot_options[2]{},derivations{};
  uint64_t owned_bytes{},reserved_bytes{};
};
struct workspace_local_domain_row {
  char name[64]{};rs_local_domain_handle handle{};rs_local_domain_metrics domain{};
};
struct workspace_snapshot {
  workspace_graph_row graphs[16]{};
  // Historical row count includes every occupied named slot. Subtract
  // fold_count for the actual native-graph count; inspect row.kind before use.
  uint64_t graph_count{},fold_count{};
  bool has_run{};
  workspace_run_row run{};
  bool has_merger{};
  workspace_merger_row merger{};
  bool has_part_bank{};
  workspace_part_bank_row part_bank{};
  bool has_local_domain{};workspace_local_domain_row local_domain{};
  bool has_native_chart{};workspace_native_chart_row native_chart{};
  uint64_t main_owned_bytes{}, main_reserved_bytes{}, private_owned_bytes{}, private_reserved_bytes{};
  uint64_t run_owned_bytes{}, run_reserved_bytes{}, owned_bytes{}, reserved_bytes{}, aggregate_limit_bytes{};
  uint64_t load_count{}, inspection_count{};
};
struct resident_sample_budget {
  uint64_t limit_bytes{}, current_bytes{}, peak_bytes{}, scratch_peak_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{};
};
struct resident_rs_score_report {
  rs_normalization normalization{rs_normalization::lexical_left_comb};
  object_handle source{};
  rs_fold_handle fold{};
  rs_score_metrics preparation{}, scoring{};
  resident_sample_budget score{};
  uint64_t requested_work{}, effective_work{};
  uint64_t reserved_bytes{}, total_ns{};
  bool attempted{}, completed{}, cancelled{};
};
struct resident_rs_fold_report {
  object_handle source{};
  rs_fold_handle result{};
  rs_fold_metrics preparation{};
  resident_sample_budget output{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
struct resident_rs_share_report {
  rs_fold_handle source{},result{};
  resident_sample_budget backing{};
  uint64_t backing_references{},reserved_bytes{},total_ns{};
  bool shared{},published{},cancelled{};
};
// Ordered roles: controller, value domain, observations, context, local owner,
// scratch, primary and alternate. Each workspace-owned provider is counted
// once in aggregate inventory, including empty roles reserved by the owner.
struct resident_rs_local_domain_report {
  rs_local_domain_handle handle{};rs_fold_handle source{},result{};
  // Original-graph provenance is diagnostic; its source handle may already
  // be retired. The retained construction owns its original display/bindings.
  object_handle experiment_original{};
  // Experiment begin reports the full new-W delta in domain.work, including
  // PLAN mapping. Fresh native inspection reports cumulative acquisition WORK
  // in domain.work, equal to domain.allowances.work_spent.
  // Source-builder provenance; this is not an alias for the current owned
  // language. Inspect that language through the local-domain handle below.
  rs_conditional_chart_builder_handle builder{};rs_local_domain_metrics domain{};
  resident_sample_budget budgets[8]{};
  uint64_t source_preparation_work{},reserved_bytes{},total_ns{};
  input_metrics experiment_input{};
  rs_fold_metrics experiment_preparation{};rs_score_metrics experiment_verification{};
  // Writer, reload graph, reload fold, held SCRATCH alias and IO. The alias
  // at index3 adds no reservation or second provider/copy charge.
  resident_sample_budget experiment_temporary[5]{};
  // P includes loader/finalizer phase boundaries and actual checkpoint/score
  // WORK. Native clade repair has its own separately bounded counter.
  uint64_t experiment_persistence_work{},experiment_plan_work{},experiment_copy_bytes{};
  // In-memory bootstrap inventories actual transitive backing providers and
  // retains their leases. No PB I/O or persistence WORK is performed.
  uint64_t experiment_source_backings{},experiment_source_providers{};
  uint64_t native_clade_repair_work{},native_clade_repair_limit{};
  bool experiment_input_opened{},experiment_loaded{},experiment_finalized{};
  bool experiment_from_fold{},experiment_replaced_owner{};
  // Restoration does not reconstruct the original unresolved display from
  // the saved normalized carrier; construction_available then remains false.
  bool experiment_from_original{},construction_available{};
  bool attempted{},published{},cancelled{};
};
struct resident_rs_local_persistence_report {
  resident_rs_local_domain_report common{};rs_local_domain_persistence_metrics persistence{};
  // Writer, native reload graph, native reload fold, native query and IO.
  // Native query borrows the owner's scratch role; this array is not additive.
  resident_sample_budget temporary[5]{};
  uint64_t extra_persistence_work{};
};
struct resident_rs_local_query_report {
  resident_rs_local_domain_report common{};rs_local_query_metrics query{};
  // QUERY.secondary is the actual synchronous provider funded by the empty
  // CONTEXT reservation. It is observed separately, not an added reservation.
};
struct resident_rs_local_rich_sweep_report {
  resident_rs_local_domain_report common{};rs_local_rich_sweep_metrics sweep{};
  uint64_t pool_per_port{},max_sweeps{},max_candidates{},max_work{},max_classes{},tile_classes{};
};
struct resident_rs_local_part_round_report {
  resident_rs_local_domain_report common{};rs_local_part_round_metrics round{};
  rs_local_trial_accounting before_trials{},after_trials{};
  uint64_t max_parts{},starts{},perturbation_depth{},max_quanta{},spr_cuts{},pool_per_port{};
  uint64_t max_neighborhoods{},max_spr_escapes{},retain{},closure_sweeps{},closure_candidates{};
  uint64_t max_work{},max_classes{},tile_classes{};
  bool before_trials_available{},after_trials_available{};
};
struct resident_rs_local_split_report {
  resident_rs_local_domain_report common{};rs_local_split_metrics split{};
  rs_local_trial_accounting before_trials{},after_trials{};
  uint64_t max_work{},max_classes{},tile_classes{};
  bool before_trials_available{},after_trials_available{};
};
struct resident_rs_local_session_report {
  resident_rs_local_domain_report common{};rs_local_session_metrics session{};
  rs_scaffold_outcome outcome{rs_scaffold_outcome::unavailable};
  uint64_t expected_revision{},max_steps{};
  bool begun{},advanced{},discarded{};
};
struct resident_rs_local_scaffold_report {
  resident_rs_local_domain_report common{};rs_local_scaffold_metrics scaffold{};
};
struct resident_rs_local_refinement_report;struct resident_rs_local_fork_report;
struct resident_rs_local_prepared_report;
struct resident_rs_local_continuation_report;
struct resident_rs_local_enrichment_report;
struct resident_rs_local_induced_report;
struct resident_rs_local_induced_optimize_report;
struct resident_rs_local_retirement_report {
  rs_local_domain_handle handle{};
  uint64_t current_root_topologies{},all_root_topologies{},extra_topologies{},root_handles{};
  uint64_t backing_records{},topology_record_capacity_bytes{},provider_current_bytes{},work{},reserved_bytes{},copy_bytes{};
  // Structural record-array capacity excludes clade/pool allocations. Provider
  // CURRENT counts each actual provider once and can include its other owners.
  // Scope is current local carrier plus named folds, paired BANK and live or
  // paused conditional roots. Unrelated SPR/descent/chart owners reject.
  bool completed{},cancelled{};
};
struct resident_rs_bank_carrier_report {
  rs_part_bank_handle bank{};rs_fold_handle result{};
  resident_sample_budget backing{};
  uint64_t bank_version{},backing_references{},reserved_bytes{},total_ns{};
  bool shared{},published{},cancelled{};
};
struct resident_rs_compat_report {
  rs_fold_handle left{},right{};
  rs_compat_metrics comparison{};
  resident_sample_budget score{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},completed{},cancelled{};
};
struct resident_rs_union_report {
  rs_fold_handle left{},right{},result{};
  rs_union_metrics preparation{};
  resident_sample_budget output{},query{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
struct resident_rs_optimize_report {
  rs_fold_handle source{},result{};
  rs_joint_metrics optimization{};
  resident_sample_budget output{},query{};
  uint64_t max_work{},max_classes{},tile_classes{},max_derivations{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
struct resident_rs_spr_report {
  rs_fold_handle source{},result{};
  rs_spr_metrics sweep{};
  resident_sample_budget output{},query{};
  uint64_t max_work{},max_classes{},tile_classes{},max_cuts{},max_moves{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
struct resident_rs_spr_descent_report {
  rs_fold_handle source{},result{};
  rs_spr_descent_metrics descent{};
  resident_sample_budget output{},alternate{},query{};
  uint64_t max_work{},max_sweeps{},max_classes{},tile_classes{},max_cuts{},max_moves{};
  uint64_t cut_batch{};bool reuse_inside{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
struct resident_rs_spr_session_report {
  rs_spr_session_handle session{};
  rs_fold_handle source{},result{};
  rs_spr_session_metrics progress{};
  resident_sample_budget query{},output{};
  uint64_t reserved_bytes{},total_ns{};
  bool source_current{},attempted{},published{};
};
struct resident_rs_spr_persistence_report {
  rs_spr_session_handle session{};
  rs_fold_handle source{};
  rs_spr_persistence_metrics persistence{};
  resident_sample_budget query{},io{};
  uint64_t reserved_bytes{},total_ns{};
  bool source_current{},attempted{},published{};
};
struct resident_rs_descent_session_report {
  rs_descent_session_handle session{};
  rs_fold_handle source{},result{};
  rs_spr_descent_session_metrics progress{};
  resident_sample_budget query{},output{},alternate{}; // output is PRIMARY.
  uint64_t reserved_bytes{},total_ns{};
  bool source_current{},attempted{},published{};
};
struct resident_rs_descent_persistence_report {
  rs_descent_session_handle session{};
  rs_fold_handle source{};
  rs_spr_descent_persistence_metrics persistence{};
  resident_sample_budget query{},output{},alternate{},io{};
  uint64_t reserved_bytes{},total_ns{};
  bool source_current{},attempted{},published{};
};
struct resident_rs_chart_session_report {
  rs_chart_session_handle session{};
  rs_part_bank_handle bank{};
  rs_fold_handle result{};
  rs_chart_session_metrics progress{};
  rs_chart_session_limits limits{};
  rs_chart_band band{};
  resident_sample_budget domain{},query{},output{},alternate{};
  uint64_t reserved_bytes{},total_ns{};
  bool bank_current{},attempted{},published{};
};
struct resident_rs_chart_persistence_report {
  rs_chart_session_handle session{};
  rs_part_bank_handle bank{};
  rs_chart_persistence_metrics persistence{};
  resident_sample_budget domain{},query{},output{},alternate{},io{};
  uint64_t reserved_bytes{},total_ns{};
  bool bank_current{},attempted{},published{};
};
struct resident_rs_chart_parallel_report {
  resident_rs_chart_session_report session{};
  rs_chart_execution_metrics execution{};
};
struct resident_rs_chart_builder_report {
  rs_chart_builder_handle builder{};rs_part_bank_handle bank{};rs_fold_handle source{};
  rs_chart_builder_update_metrics update{};
  resident_sample_budget domain{},query{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},published{};
};
struct resident_rs_chart_builder_search_report {
  rs_chart_builder_handle builder{};
  resident_rs_chart_session_report session{};
  uint64_t version{},projection_work{},projection_copy_bytes{},shared_domain_bytes{};
};
struct resident_rs_chart_builder_persistence_report {
  rs_chart_builder_handle builder{};rs_part_bank_handle bank{};
  rs_chart_builder_persistence_metrics persistence{};
  resident_sample_budget domain{},query{},io{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},published{};
};
struct resident_rs_conditional_builder_report {
  rs_conditional_chart_builder_handle builder{};
  rs_part_bank_handle bank{};rs_fold_handle source{};
  rs_conditional_chart_update_metrics update{};
  resident_sample_budget domain{},query{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},published{};
};
struct resident_rs_conditional_session_report {
  rs_conditional_chart_session_handle session{};
  rs_part_bank_handle bank{};rs_fold_handle result{};
  rs_conditional_chart_session_metrics progress{};
  resident_sample_budget primary{},alternate{},domain{},query{};
  uint64_t version{},projection_work{},projection_copy_bytes{},shared_domain_bytes{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},published{};
};
struct resident_rs_conditional_parallel_report {
  resident_rs_conditional_session_report session{};
  rs_chart_execution_metrics execution{};
};
struct resident_rs_conditional_persistence_report {
  rs_conditional_chart_builder_handle builder{};
  rs_conditional_chart_session_handle session{};
  rs_part_bank_handle bank{};
  rs_conditional_chart_persistence_metrics persistence{};
  resident_sample_budget primary{},alternate{},domain{},query{},io{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},published{};
};
enum class rs_conditional_accumulation_stop : uint8_t {
  none, initialized, locus_limit, no_eligible, observed, resource_limit, cancelled, invalid
};
// Copied scalar history. No pointers, tokens, numerical rows or score authority.
struct rs_conditional_accumulation_state {
  uint64_t initial_rng_state{}, next_rng_state{}, draws_per_locus{}, min_leaves{}, max_leaves{};
  uint64_t initial_bank_version{}, initial_builder_version{}, basis_bank_version{}, basis_builder_version{};
  uint64_t max_work{}, work{}, max_classes{}, tile_classes{}, max_sources{}, max_options{}, max_derivations{};
  uint64_t bank_controller_limit_bytes{}, domain_limit_bytes{}, query_limit_bytes{}, proposal_output_limit_bytes{};
  uint64_t batches_committed{}, loci_committed{}, proposals_committed{}, sources_committed{};
  uint64_t control_work{}, plan_work{}, selection_work{}, protection_work{}, proposal_work{}, bank_work{}, builder_work{}, trace_work{};
  bool configured{};
};
struct rs_conditional_accumulation_info {
  rs_conditional_chart_builder_handle builder{}; rs_part_bank_handle bank{};
  rs_conditional_accumulation_state stream{};
  uint64_t current_bank_version{}, current_builder_version{};
  bool current{};
};
struct rs_conditional_accumulation_locus_row {
  uint64_t ordinal{}, first_proposal{}, proposals_attempted{}, proposals_completed{};
  rs_locus_selection_metrics selection{};
  bool completed{}, cancelled{};
};
struct rs_conditional_accumulation_proposal_row {
  uint64_t locus{}, draw{}, bank_before_version{}, bank_candidate_version{};
  uint64_t builder_before_version{}, builder_candidate_version{};
  rs_locus_preserving_metrics generation{};
  rs_chart_builder_update_metrics update{};
  bool whole_duplicate{}, staged{}, completed{}, cancelled{};
};
// Caller-owned bounded value rows; no source/graph/budget pointer except its
// explicit allocator. reset occurs only after an admitted positive operation.
struct rs_conditional_accumulation_trace {
  memory_budget* memory{};
  buffer<rs_conditional_accumulation_locus_row> loci;
  buffer<rs_conditional_accumulation_proposal_row> proposals;
  uint64_t copy_bytes{}, capacity_bytes{}, charge_bytes{};
  bool completed{};
  explicit rs_conditional_accumulation_trace(memory_budget&) noexcept;
  void reset() noexcept;
};
struct resident_rs_conditional_accumulation_report {
  rs_conditional_chart_builder_handle builder{}; rs_part_bank_handle bank{};
  rs_conditional_accumulation_info before{}, after{};
  rs_status status{rs_status::unavailable};
  rs_conditional_accumulation_stop stop{rs_conditional_accumulation_stop::none};
  error stop_error{};
  rs_conditional_chart_update_metrics update{};
  rs_locus_selection_index_metrics selection_index{};
  rs_locus_protection_metrics protection{};
  rs_locus_selection_metrics last_locus{};
  rs_locus_preserving_metrics last_proposal{};
  resident_sample_budget controller{}, domain{}, query{};
  uint64_t requested_work{}, effective_work{}, requested_loci{}, requested_proposals{};
  uint64_t loci_attempted{}, loci_completed{}, proposals_attempted{}, proposals_completed{};
  uint64_t materialized{}, whole_duplicates{}, no_preserving_pairs{}, sources_staged{}, sources_published{};
  uint64_t initial_rng_state{}, attempted_rng_state{}, next_rng_state{}, rng_draws{};
  uint64_t work{}, control_work{}, plan_work{}, selection_work{}, protection_work{}, proposal_work{}, bank_work{}, builder_work{}, trace_work{};
  uint64_t copied_bytes{}, growth_copy_bytes{}, trace_copy_bytes{}, proposal_peak_bytes{}, reserved_bytes{}, total_ns{};
  bool requested_proposals_available{}, attempted{}, completed{}, published{}, stream_committed{}, cancelled{};
};
struct resident_rs_conditional_accumulation_persistence_report {
  resident_rs_conditional_persistence_report persistence{};
  rs_conditional_accumulation_info stream{};
};
struct resident_rs_spr_parallel_report {
  resident_rs_spr_session_report session{};
  rs_spr_execution_metrics execution{};
};
struct resident_rs_descent_parallel_report {
  resident_rs_descent_session_report session{};
  rs_spr_execution_metrics execution{};
};
struct resident_rs_context_optimize_report {
  rs_fold_handle carrier{},grammar{},result{};
  uint64_t cut{},root_partition{},root_slot{};
  rs_context_metrics preparation{};
  rs_context_joint_metrics optimization{};
  resident_sample_budget context_output{},output{},query{};
  uint64_t max_work{},max_classes{},tile_classes{},max_derivations{};
  uint64_t work{},reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
struct resident_rs_part_display_report {
  rs_fold_handle carrier{},sources[2]{},result{};
  rs_part_family_metrics family_preparation{};rs_part_display_metrics display{};
  resident_sample_budget family{},output{},query{};
  uint64_t part_leaves{},anchor_cut{__UINT64_MAX__},work{},selector_work{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
// A locator within the CURRENT fixed carrier: full logical descendant name
// plus exact clade cardinality. Clades containing that unique leaf form one
// strictly growing ancestor chain. This pair is not a persistent clade key
// across topology changes. The family retains the selected exact canonical
// members and current carrier; donor admission compares every member.
struct rs_part_anchor_selector {
  byte_view descendant{};
  uint64_t leaves{};
};
struct resident_rs_locus_spr_report {
  rs_fold_handle source{},result{};
  rs_context_metrics context{};
  rs_local_spr_preparation_metrics preparation{};
  rs_local_spr_metrics optimization{};
  resident_sample_budget context_owner{},owner{},scratch{},output{};
  uint64_t anchor_cut{__UINT64_MAX__},part_cut{__UINT64_MAX__},slot{},anchor_leaves{},part_leaves{};
  uint64_t work{},selector_work{},context_work{},preparation_work{},sweep_work{};
  uint64_t max_trials{},max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
struct resident_rs_part_joint_report {
  rs_fold_handle carrier{},sources[3]{},result{};
  rs_part_family_metrics family_preparation{};rs_part_joint_metrics optimization{};
  // Call-local source admission remains exactly two or three donors. Copy its
  // at-most-four rows before the temporary family retires.
  rs_part_partition_metrics partition[4]{};
  resident_sample_budget family{},output{},query{};
  uint64_t source_count{},part_leaves{},anchor_cut{__UINT64_MAX__},work{},selector_work{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
enum class rs_part_bank_mode : uint8_t {strict,partitioned};
struct rs_part_bank_stats {
  rs_part_bank_handle handle{};
  rs_part_bank_mode mode{rs_part_bank_mode::strict};
  uint64_t version{},anchor_cut{},donor_count{};
  rs_part_family_metrics family{};
  resident_sample_budget controller{};
  // Controller only; the workspace counts unique pinned native backing
  // holders separately, including shared observations after source retirement.
  uint64_t owned_bytes{},reserved_bytes{};
  // Scheduling metadata only, independent of family version and score authority.
  uint64_t next_rng_state{},lineage_rounds{};
  bool cursor_available{};
};
struct resident_rs_locus_search_report {
  rs_fold_handle source{},result{};rs_conditional_chart_builder_handle builder{};rs_part_bank_handle bank{};
  rs_local_spr_search_limits limits{};
  rs_context_metrics context{};rs_local_spr_preparation_metrics preparation{};
  rs_local_spr_search_metrics optimization{};
  rs_part_bank_stats before{},after{};rs_conditional_chart_update_metrics update{};
  resident_sample_budget context_owner{},owner{},scratch{},control{},output{},bank_controller{},domain{},query{};
  uint64_t anchor_cut{},part_cut{},slot{},anchor_leaves{},part_leaves{};
  uint64_t work{},selector_work{},context_work{},preparation_work{},search_work{},bank_work{},builder_work{};
  uint64_t initial_rng_state{},attempted_rng_state{},next_rng_state{};
  uint64_t donors_staged{},donors_published{},whole_duplicates{},reserved_bytes{},total_ns{};
  bool attempted{},published{},domains_committed{},cancelled{};
};
struct resident_rs_locus_round_report {
  resident_rs_locus_search_report search{};
  rs_part_family_metrics rebase_preparation{};
  rs_conditional_chart_update_metrics builder_refresh{};
  rs_score_metrics final_verification{};
  uint64_t work{},mapping_work{},rebase_work{},builder_refresh_work{},final_work{};
  uint64_t rebased_cut{__UINT64_MAX__},marked_ports{},logical_sources_added{};
  uint64_t marked_ports_before{},marked_ports_after{},optional_ports_retired{};
  bool adopted{},context_rebuilt{},plan_remapped{},old_carrier_retained{};
};
struct resident_rs_local_spr_session_report {
  rs_local_spr_session_handle session{};rs_fold_handle source{},result{};
  rs_conditional_chart_builder_handle builder{};
  rs_local_spr_session_metrics progress{};
  rs_context_metrics initial_context{};rs_local_spr_preparation_metrics initial_preparation{};
  resident_sample_budget observations{},context_owner{},owner{},scratch{},control{},output{};
  uint64_t initialization_work{},reserved_bytes{},total_ns{};
  bool source_current{},attempted{},published{};
};
struct resident_rs_local_spr_persistence_report {
  rs_local_spr_session_handle session{};rs_fold_handle source{};
  rs_local_spr_persistence_metrics persistence{};resident_sample_budget io{};
  uint64_t reserved_bytes{},total_ns{};bool attempted{},published{};
};
// Attempted/private work is distinct from the aggregate's published prefix.
struct rs_locus_trajectory_locus_metrics {
  rs_local_spr_pattern_metrics patterns{};
  rs_spr_execution_metrics execution{};
  rs_locus_selection_metrics selection{};
  rs_local_spr_outcome outcome{rs_local_spr_outcome::unavailable};
  rs_local_spr_search_stop local_stop{rs_local_spr_search_stop::none};
  uint64_t ordinal{},slot{__UINT64_MAX__},anchor_min_leaf{__UINT64_MAX__};
  uint64_t bank_before{},bank_after{},builder_before{},builder_after{};
  uint64_t work{},index_work{},round_work{},context_work{},preparation_work{},search_work{};
  uint64_t bank_work{},builder_work{},mapping_work{},rebase_work{},refresh_work{},verification_work{};
  uint64_t initial_rng_state{},attempted_rng_state{},next_rng_state{};
  uint64_t moves_scored{},starts_finished{},donors_staged{},logical_sources_added{},score{},ua_score{};
  // Whole-locus retention is separate from the temporary multistart language.
  uint64_t starts_attempted{},start_duplicates{},endpoint_duplicates{},strict_steps{};
  uint64_t local_endpoints{},retained_endpoints{},discarded_endpoints{};
  uint64_t marked_ports_before{},marked_ports_after{},optional_ports_retired{};
  bool attempted{},committed{},completed{},adopted{},seed_reused{},context_reused{},no_eligible{};
};
// Invocation-local read-only observation of a completed PRIVATE locus boundary.
// The report borrows only for this synchronous callback and cannot be retained.
// No reentry or workspace mutation is allowed. Observation cannot change search
// acceptance, WORK, cancellation or publication; callback IO costs belong to its
// caller. No pointer is retained/serialized and no callback grants publication.
struct rs_locus_trajectory_observer {
  void* context{};
  // The immutable pre-search carrier binds search.anchor_cut/part_cut and all
  // original selection IDs. It remains pinned until this callback returns,
  // including when the private round adopted a different carrier. Rebased IDs
  // in the report belong to the new private carrier, not this borrowed view.
  void (*observe)(void*,uint64_t,const rs_fold&,const resident_rs_locus_round_report&) noexcept{};
  // Exact old port/member domain of an attempted PRIVATE optional retirement.
  // Borrow the old carrier only during this callback. A later failed round or
  // aggregate rolls back this attempt; inspect final publication separately.
  void (*retire_optional)(void*,uint64_t,uint64_t,const rs_fold&,uint64_t) noexcept{};
};
struct resident_rs_locus_trajectory_report {
  rs_fold_handle result{};rs_conditional_chart_builder_handle builder{};rs_part_bank_handle bank{};
  rs_locus_trajectory_limits limits{};
  rs_local_spr_outcome outcome{rs_local_spr_outcome::unavailable};
  rs_locus_trajectory_stop stop{rs_locus_trajectory_stop::none};error stop_error{};
  rs_part_bank_stats before{},after{};
  rs_score_metrics seed_verification{},final_verification{};
  rs_locus_trajectory_locus_metrics locus[16]{};
  resident_sample_budget index{},context_owner{},owner{},scratch{},control{},query{},output{},bank_controller{},domain{};
  uint64_t work{},seed_work{},index_work{},selector_work{},locus_work{},final_work{},publication_work{};
  uint64_t loci_attempted{},loci_committed{},loci_completed{},loci_published{};
  uint64_t moves_scored{},donors_staged{},donors_published{},adoptions_staged{},adoptions_published{};
  uint64_t seed_reuses{},context_reuses{},index_rebuilds{},final_reserve{},score{},ua_score{};
  uint64_t initial_rng_state{},attempted_rng_state{},private_rng_state{},next_rng_state{},reserved_bytes{},total_ns{};
  bool attempted{},published{},domains_committed{},requested_prefix_completed{},no_eligible{},cancelled{};
};
struct resident_rs_part_bank_report {
  rs_part_bank_handle bank{};
  rs_fold_handle source{};
  rs_part_bank_stats before{},after{};
  rs_part_family_metrics preparation{};
  rs_part_family_append_metrics append{};
  resident_sample_budget controller{},query{};
  uint64_t work{},selector_work{},max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},completed{},published{},changed{},cancelled{};
};
struct resident_rs_part_bank_pair_add_report {
  resident_rs_part_bank_report primary{};
  rs_part_family_metrics secondary_before{},secondary_after{};
  uint64_t secondary_cut{__UINT64_MAX__},secondary_selector_work{};
};
struct resident_rs_part_bank_chart_add_report {
  rs_part_bank_handle bank{};rs_fold_handle source{};rs_part_bank_stats before{},after{};
  rs_normalization normalization{rs_normalization::lexical_left_comb},incoming_normalization{rs_normalization::lexical_left_comb};
  rs_chart_source_metrics inspection{};rs_part_family_metrics preparation{};
  rs_part_family_append_metrics append{};
  error stop_error{};
  resident_sample_budget controller{},query{};
  uint64_t min_leaves{},max_leaves{},work{},control_work{},inspection_work{},stage_work{},report_copy_bytes{},input_copy_bytes{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},completed{},published{},source_added{},whole_duplicate{},primary_changed{},cancelled{};
};
static_assert(sizeof(resident_rs_part_bank_chart_add_report)<=16*1024);
// Call-local value rows, never source pins or whole-score authority. IDs refer
// to the original carrier, which does not change during an accumulation batch.
struct rs_part_bank_accumulate_locus {
  uint64_t ordinal{},eligible_loci{},selected_ordinal{__UINT64_MAX__},cut{__UINT64_MAX__};
  uint64_t part_leaves{},child_leaves[2]{},initial_rng_state{},final_rng_state{},rng_draws{},selection_work{};
  uint64_t first_proposal{},proposals_attempted{},proposals_completed{};
  bool attempted{},completed{},selected{},no_eligible{},cancelled{};
};
struct rs_part_bank_accumulate_proposal {
  uint64_t locus{},draw{},slot{__UINT64_MAX__},ordinal{__UINT64_MAX__},cut{__UINT64_MAX__},target{__UINT64_MAX__};
  uint64_t initial_rng_state{},final_rng_state{},rng_draws{},generation_work{},inspection_work{},stage_work{};
  uint64_t common_ports{},preserved_ports{},missing_cut{__UINT64_MAX__};
  rs_part_family_append_metrics append{};
  bool attempted{},materialized{},inspection_completed{},observations_compatible{},admissible{},rejected{};
  bool whole_duplicate{},staged{},primary_changed{},no_eligible{},completed{},cancelled{};
};
// An external native trace budget is additional caller-owned memory. The CLI
// uses its already reserved main budget. Growth is fallible and may roll back
// the entire batch; rows retain actual attempted prefixes after such a stop.
struct rs_part_bank_accumulate_trace {
  memory_budget* memory{};
  buffer<rs_part_bank_accumulate_locus> loci;
  buffer<rs_part_bank_accumulate_proposal> proposals;
  uint64_t copy_bytes{},capacity_bytes{},charge_bytes{};
  bool completed{};
  explicit rs_part_bank_accumulate_trace(memory_budget& owner) noexcept
    :memory{&owner},loci{owner},proposals{owner}{}
  void reset() noexcept {
    if(memory){loci=buffer<rs_part_bank_accumulate_locus>{*memory};proposals=buffer<rs_part_bank_accumulate_proposal>{*memory};}
    copy_bytes=capacity_bytes=charge_bytes=0;completed=false;
  }
};
enum class rs_part_bank_accumulate_stop : uint8_t {none,locus_limit,no_eligible,resource_limit,cancelled,invalid};
struct resident_rs_part_bank_accumulate_report {
  rs_part_bank_handle bank{};rs_part_bank_stats before{},after{};
  rs_locus_selection_metrics selection{};rs_locus_proposal_metrics proposal{};
  rs_chart_source_metrics inspection{};rs_part_family_metrics preparation{};
  rs_part_family_append_metrics append{};
  rs_status status{rs_status::unavailable};rs_part_bank_accumulate_stop stop{rs_part_bank_accumulate_stop::none};
  error stop_error{};resident_sample_budget controller{},query{};
  uint64_t min_leaves{},max_leaves{},max_loci{},draws_per_locus{},requested_proposals{};
  uint64_t loci_attempted{},loci_completed{},draws_attempted{},proposals_completed{},materialized{};
  uint64_t admissible{},rejected{},duplicates{},sources_staged{},sources_published{},primary_changes{};
  uint64_t initial_rng_state{},attempted_rng_state{},next_rng_state{},rng_draws{};
  uint64_t work{},control_work{},selection_work{},proposal_work{},inspection_work{},stage_work{};
  uint64_t append_work{},append_copy_bytes{},family_reuses{},context_reuses{},seed_reuses{},context_rows_reused{};
  uint64_t new_primary_options{},new_primary_partitions{};
  uint64_t input_copy_bytes{},report_copy_bytes{},trace_copy_bytes{},trace_capacity_bytes{},trace_charge_bytes{};
  uint64_t proposal_output_peak_sum{},proposal_output_copy_bytes{},proposal_output_allocations{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool requested_proposals_available{},attempted{},completed{},published{},source_added{},primary_changed{};
  bool no_eligible_loci{},next_rng_available{},cancelled{};
};
static_assert(sizeof(resident_rs_part_bank_accumulate_report)<=16*1024);
// Separate additive wrappers preserve the unrestricted report/row layouts.
// Raw ordinals refer to the old legal domain; preserving ordinals address the
// complete protected subset of the preferred/fallback ordered child only.
struct rs_part_bank_preserving_proposal {
  uint64_t proposal_index{},raw_moves[2]{},preserving_moves[2]{};
  uint64_t selected_raw_ordinal{__UINT64_MAX__},selected_preserving_ordinal{__UINT64_MAX__};
  uint64_t count_work{},select_work{},filter_work{},source_copy_bytes{},tested_pairs{},accepted_pairs{};
  // completed/cancelled describe native generation; the linked accumulation
  // row separately records the subsequent inspection/staging completion.
  bool attempted{},raw_counts_completed{},counts_completed{},raw_empty{},no_preserving_pair{},completed{},cancelled{};
};
struct rs_part_bank_preserving_trace {
  rs_part_bank_accumulate_trace accumulation;
  buffer<rs_part_bank_preserving_proposal> preserving;
  uint64_t preserving_copy_bytes{},preserving_charge_bytes{},copy_bytes{},capacity_bytes{},charge_bytes{};
  bool completed{};
  explicit rs_part_bank_preserving_trace(memory_budget& owner) noexcept:accumulation{owner},preserving{owner}{}
  void reset() noexcept {
    accumulation.reset();if(accumulation.memory)preserving=buffer<rs_part_bank_preserving_proposal>{*accumulation.memory};
    preserving_copy_bytes=preserving_charge_bytes=copy_bytes=capacity_bytes=charge_bytes=0;completed=false;
  }
};
struct resident_rs_part_bank_preserving_report {
  resident_rs_part_bank_accumulate_report accumulation{};
  rs_chart_common_metrics common{};
  rs_locus_protection_metrics protection{};
  rs_locus_preserving_metrics proposal{};
  // work=collection_work+protection_work+accumulation.work. Proposal filtering
  // is already inside accumulation.proposal_work, never an extra phase.
  uint64_t work{},collection_work{},protection_work{},extra_copy_bytes{},no_preserving_proposals{};
  uint64_t trace_copy_bytes{},trace_capacity_bytes{},trace_charge_bytes{},preserving_trace_copy_bytes{};
};
static_assert(sizeof(resident_rs_part_bank_preserving_report)<=16*1024);
// Resident scheduling metadata for preserving accumulation, independent of the
// primary-anchor round cursor. No score, source pin or prepared index is held.
// configured does not imply current: another basis publication makes its
// basis_version stale. Fresh/family-only restored banks start unconfigured;
// the opt-in format4 checkpoint can restore a configured boundary.
struct rs_part_bank_accumulation_stream {
  uint64_t next_rng_state{},draws{},min_leaves{},max_leaves{},basis_version{};
  bool configured{};
};
// Copied metadata at inspection time. It neither pins the bank nor grants
// score/bound authority; later mutation/retirement requires fresh inspection.
struct rs_part_bank_accumulation_info {
  rs_part_bank_handle bank{};
  uint64_t bank_version{};
  rs_part_bank_accumulation_stream stream{};
  bool current{};
};
enum class rs_part_bank_stream_stop : uint8_t {
  none,initialized,locus_limit,no_eligible,unconfigured,stale,resource_limit,cancelled,invalid
};
struct resident_rs_part_bank_accumulation_stream_report {
  rs_part_bank_handle bank{};
  rs_part_bank_accumulation_stream before{},after{};
  resident_rs_part_bank_preserving_report accumulation{};
  rs_status status{rs_status::unavailable};
  rs_part_bank_stream_stop stop{rs_part_bank_stream_stop::none};
  error stop_error{};
  // work=control_work+accumulation.work. Every next receives a fresh allowance;
  // nested phase diagnostics retain their existing subset meanings.
  uint64_t work{},control_work{},cursor_copy_bytes{},max_work{},reserved_bytes{},total_ns{};
  // stream_committed also covers complete no-source/zero-request boundaries.
  // Source publication remains accumulation.accumulation.published. On false,
  // stored stream and active basis are unchanged; attempted RNG stays nested.
  bool attempted{},completed{},continued{},before_current{},after_current{},stream_committed{},cancelled{};
};
static_assert(sizeof(resident_rs_part_bank_accumulation_stream_report)<=16*1024);
struct resident_rs_part_bank_query_report {
  rs_part_bank_handle bank{};
  rs_fold_handle result{};
  rs_part_bank_stats family{};
  rs_part_joint_metrics optimization{};
  resident_sample_budget output{},query{};
  uint64_t work{},max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
// Value-only trace of one generated whole donor. Native form IDs refer to the
// frozen before carrier; rebase may renumber them. A duplicate is still an
// actually generated proposal, with a fresh or exactly reused whole objective.
// retained records useful private staging; only the enclosing published flag
// authorizes bank changes.
struct rs_part_round_proposal {
  uint64_t slot{__UINT64_MAX__},ordinal{__UINT64_MAX__},cut{__UINT64_MAX__},target{__UINT64_MAX__};
  uint64_t initial_rng_state{},final_rng_state{},rng_draws{},score{},ua_score{},work{};
  // Source ordinal belongs to BEFORE:0 fresh seed carrier,1..N donor pins.
  // Reuse is an exact whole-objective proof, never a fresh score computation.
  uint64_t objective_source{__UINT64_MAX__},objective_match_work{},fresh_score_work{};
  // Actual enrichment work is separate from work above. Exact whole hits
  // already in the admitted base need no temporary family preparation.
  uint64_t family_stage_work{};
  bool retained{},objective_reused{},family_stage_skipped{};
};
enum class rs_round_seed_authority : uint8_t { fresh,search_initial,search_previous_final };
struct resident_rs_part_bank_round_report {
  rs_part_bank_handle bank{};rs_fold_handle result{};
  rs_part_bank_stats before{},after{};
  rs_status status{rs_status::unavailable};
  // Logical whole authority is separate from this call's executed score.
  // Private search reuse leaves seed_verification entirely unexecuted.
  rs_score_metrics seed_verification{},final_verification{};
  // Validation is a subset of control_work, never an extra phase.
  uint64_t seed_total{},seed_ua{},seed_validation_work{};
  rs_round_seed_authority seed_authority{rs_round_seed_authority::fresh};
  bool seed_verified{};
  rs_part_joint_metrics optimization{};
  rs_part_family_metrics rebase_preparation{};
  rs_part_round_proposal proposals[64]{};
  resident_sample_budget output{},query{},controller{};
  uint64_t seed{},initial_rng_state{},final_rng_state{},rng_draws{};
  uint64_t draws_requested{},draws_attempted{},proposals_completed{},proposals_retained{},duplicates{};
  uint64_t better{},ties{},worse{},eligible_moves[2]{};
  uint64_t proposals_objective_reused{},proposals_fresh_scored{};
  uint64_t family_stages_skipped{};
  // Subsets of proposal_work, including failed prefixes; not extra phases.
  uint64_t proposal_objective_match_work{},proposal_fresh_score_work{};
  uint64_t work{},seed_work{},proposal_work{},enrichment_work{},probe_work{},rebase_work{},final_work{},control_work{};
  uint64_t proposal_output_reserved_bytes{},proposal_output_peak_sum{},proposal_output_copy_bytes{},proposal_output_allocations{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  // Completed refers to this bounded explicit-anchor round, never a complete
  // SPR neighborhood. optimization owns the separate exact-family outcome.
  // no_eligible refers only to proposal generation and may coexist with a
  // successful probe of already accumulated alternatives.
  bool attempted{},completed{},published{},enriched{},adopted{},context_rebuilt{},no_eligible{},cancelled{},continued{};
};
struct resident_rs_sampled_round_report {
  rs_fold_handle source{},result{};rs_part_bank_handle bank{};
  rs_status status{rs_status::unavailable};
  rs_locus_selection_metrics selection{};
  // Private preparation is complete before publication; its published flag
  // stays false. The outer published flag authorizes both returned handles.
  resident_rs_part_bank_report preparation{};
  resident_rs_part_bank_round_report round{};
  uint64_t seed{},draws_requested{},initial_rng_state{},final_rng_state{},rng_draws{};
  uint64_t work{},selection_work{},binding_work{},preparation_work{},round_work{},control_work{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},completed{},published{},no_eligible{},cancelled{};
};
struct resident_rs_scaffold_report {
  rs_part_bank_stats before{},after{};rs_fold_handle result{};
  rs_normalization normalization{rs_normalization::lexical_left_comb},output_normalization{rs_normalization::lexical_left_comb};
  rs_status status{rs_status::unavailable};rs_scaffold_metrics bounds{};error stop_error{};
  resident_sample_budget controller{},query{},output{};
  uint64_t min_leaves{},max_leaves{},parts{},carve_visited_forms{},carve_copy_bytes{};
  uint64_t work{},carve_work{},kernel_work{},control_work{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},carve_completed{},published{},retained{},no_ports{},cancelled{};
};
static_assert(sizeof(resident_rs_scaffold_report)<=16*1024);
struct resident_rs_scaffold_optimize_report {
  rs_part_bank_stats before{},after{};rs_fold_handle result{};
  rs_normalization normalization{rs_normalization::lexical_left_comb},output_normalization{rs_normalization::lexical_left_comb};
  rs_status status{rs_status::unavailable};rs_scaffold_optimize_metrics optimization{};error stop_error{};
  resident_sample_budget controller{},query{},output{};
  uint64_t min_leaves{},max_leaves{},max_extra_witnesses{},parts{},carve_visited_forms{},carve_copy_bytes{},report_copy_bytes{};
  uint64_t work{},carve_work{},kernel_work{},control_work{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},carve_completed{},published{},retained{},no_ports{},cancelled{};
};
static_assert(sizeof(resident_rs_scaffold_optimize_report)<=16*1024);
struct resident_rs_chart_report {
  rs_part_bank_stats before{},after{};rs_fold_handle result{};
  rs_normalization normalization{rs_normalization::lexical_left_comb},output_normalization{rs_normalization::lexical_left_comb};
  rs_status status{rs_status::unavailable};rs_chart_metrics chart{};error stop_error{};
  resident_sample_budget controller{},query{},output{};
  uint64_t min_leaves{},max_leaves{},work{},kernel_work{},control_work{},report_copy_bytes{},input_copy_bytes{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},retained{},cancelled{};
};
static_assert(sizeof(resident_rs_chart_report)<=16*1024);
struct resident_rs_chart_prefix_report {
  rs_part_bank_stats before{},after{};rs_fold_handle result{};
  rs_normalization normalization{rs_normalization::lexical_left_comb},output_normalization{rs_normalization::lexical_left_comb};
  rs_status status{rs_status::unavailable};rs_chart_prefix_metrics prefix{};error stop_error{};
  resident_sample_budget controller{},query{},output{};
  uint64_t min_leaves{},max_leaves{},prefix_count{},prefix_ordinal{},work{},kernel_work{},control_work{},report_copy_bytes{},input_copy_bytes{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},retained{},cancelled{};
};
static_assert(sizeof(resident_rs_chart_prefix_report)<=16*1024);
struct resident_rs_chart_fanout_report {
  rs_part_bank_stats before{},after{};rs_fold_handle result{};
  rs_normalization normalization{rs_normalization::lexical_left_comb},output_normalization{rs_normalization::lexical_left_comb};
  rs_status status{rs_status::unavailable};rs_chart_fanout_metrics fanout{};error stop_error{};
  resident_sample_budget controller{},query{},output{};
  uint64_t min_leaves{},max_leaves{},parent_count{},parent_ordinal{},max_children{};
  uint64_t work{},kernel_work{},control_work{},report_copy_bytes{},input_copy_bytes{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},retained{},cancelled{};
};
static_assert(sizeof(resident_rs_chart_fanout_report)<=16*1024);
struct resident_rs_chart_optimize_report {
  rs_part_bank_stats before{},after{};rs_fold_handle result{};
  rs_normalization normalization{rs_normalization::lexical_left_comb},output_normalization{rs_normalization::lexical_left_comb};
  rs_status status{rs_status::unavailable};rs_chart_optimize_metrics optimization{};error stop_error{};
  resident_sample_budget controller{},query{},output{};
  uint64_t min_leaves{},max_leaves{},max_prefixes{},max_extra_witnesses{},work{},kernel_work{},control_work{},report_copy_bytes{},input_copy_bytes{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},retained{},cancelled{};
};
static_assert(sizeof(resident_rs_chart_optimize_report)<=16*1024);
enum class rs_sampled_search_outcome : uint8_t { unavailable,retained_incomplete,no_eligible };
enum class rs_sampled_search_stop : uint8_t { none,round_limit,resource_limit,cancelled,no_eligible,invalid };
// Completed-boundary policy/cursor only. No local family or verification
// packet survives a search invocation. Restored lineage is declared history,
// never authority for a new score or a remaining-work allowance.
struct rs_sampled_search_cursor {
  uint64_t next_rng_state{},lineage_rounds{},lineage_calls{},lineage_work{};
  uint64_t draws{},min_leaves{},max_leaves{},max_work{},max_classes{},tile_classes{};
  rs_sampled_search_outcome last_outcome{rs_sampled_search_outcome::unavailable};
  rs_sampled_search_stop last_stop{rs_sampled_search_stop::none};
  bool available{},bnb{},cache_right{},bound_early_cut{},declared_history{};
};
// Compact value trace of one private locus attempt; no bank or intermediate
// workspace object is published. Failed prefixes remain observable.
struct rs_sampled_search_step {
  rs_locus_selection_metrics selection{};
  rs_part_round_proposal proposals[64]{};
  // Phase snapshots precede private-bank retirement, never live-public owners.
  resident_sample_budget preparation_controller{},preparation_query{},controller{},query{},output{};
  uint64_t proposals_completed{},proposals_retained{},duplicates{};
  uint64_t initial_rng_state{},final_rng_state{},rng_draws{};
  uint64_t before_score{},before_ua_score{},score{},ua_score{};
  uint64_t round_seed_total{},round_seed_ua{},round_seed_work{},round_seed_validation_work{};
  rs_round_seed_authority round_seed_authority{rs_round_seed_authority::fresh};
  bool round_seed_verified{},round_seed_fresh_verified{};
  uint64_t work{},selection_work{},binding_work{},preparation_work{},round_work{},control_work{};
  uint64_t bank_version{},donor_count{},derivations{},selected_partition{},selected_derivation{__UINT64_MAX__};
  uint64_t candidates_scored{},covered_derivations{};
  bool adopted{},context_rebuilt{},completed{},no_eligible{},no_eligible_proposals{},cancelled{};
};
struct resident_rs_sampled_search_report {
  rs_fold_handle source{},result{};
  rs_status status{rs_status::unavailable};
  rs_sampled_search_outcome outcome{rs_sampled_search_outcome::unavailable};
  rs_sampled_search_stop stop{rs_sampled_search_stop::none};
  error stop_error{};
  // checkpoint_verification is the last complete fresh whole. It does not
  // claim another score after a later budget/cancellation stop.
  rs_score_metrics seed_verification{},checkpoint_verification{};
  rs_sampled_search_cursor before_cursor{},after_cursor{};
  rs_sampled_search_step steps[8]{};
  resident_sample_budget output{};
  uint64_t max_rounds{},draws_requested{},min_leaves{},max_leaves{};
  // Retirements count fully prepared local banks, including a failed search
  // after their preparation; partial constructors own their normal cleanup.
  uint64_t rounds_attempted{},rounds_completed{},improvements{},local_banks_retired{},trace_row_copy_bytes{};
  // Reuses include validated seed authority in later failed attempts. Copy
  // bytes count fixed private value-packet handoffs, without retained storage.
  uint64_t seed_reuses{},seed_witness_copy_bytes{};
  uint64_t cursor_copy_bytes{};
  uint64_t seed{},initial_rng_state{},committed_rng_state{},attempted_rng_state{};
  uint64_t rng_draws_completed{},rng_draws_attempted{};
  uint64_t work{},seed_work{},selection_work{},binding_work{},preparation_work{},round_work{},control_work{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},retained{},published{},checkpoint_is_initial{},cancelled{},continued{};
};
static_assert(sizeof(resident_rs_sampled_search_report)<=256*1024);
struct rs_part_pair_conditioned_metrics {
  uint64_t prefixes_started{},prefixes_completed{},a_materializations{},b_rebuilds{},working_restorations{};
  // Verification/seed work fields are subsets of their enclosing phase work.
  uint64_t a_work{},a_verification_work{},b_selector_work{},b_preparation_work{},b_preparation_seed_work{};
  uint64_t b_search_work{},b_search_identity_work{},correspondence_work{};
  // Fresh current-D construction; reuse diagnostics are subsets/progress,
  // never extra work or a current verified-score authority.
  uint64_t b_context_work{},b_context_binding_work{},b_context_inside_reuses{};
  uint64_t b_context_reused_forms{},b_context_evaluated_forms{},b_context_reused_classes{};
  uint64_t b_preparation_seed_verifications{},b_search_identity_verifications{},b_incumbents_verified{},b_final_verifications{};
  uint64_t bounds{},pruned_prefixes{},covered_derivations{},left_branches{},right_branches{};
  // Cache rows/payload/charge are peaks across sequential local B solvers;
  // operation counters sum actual work, including failed extraction prefixes.
  uint64_t right_cache_rows{},right_cache_payload_bytes{},right_cache_charge_bytes{},right_cache_work{};
  uint64_t right_cache_tiles{},right_cache_node_class_cells{},right_topologies_prepared{},right_cache_options_completed{};
  uint64_t right_cache_response_updates{},right_cache_lookups{},right_cache_partitions_prepared{},right_cache_solvers_prepared{};
  // Numeric selections have a verified seed/incumbent witness, not a fresh
  // local final display. The final ORIGINAL two-cut output is separate.
  uint64_t b_selections_completed{},b_selections_verified{};
  // One query-owned LEFT cache across current B contexts. Rows/payload count
  // allocated response storage (including partial fills); charge includes
  // binding metadata/pins/headers. Binding work is a subset of cache work.
  uint64_t left_cache_entries{},left_cache_rows{},left_cache_payload_bytes{},left_cache_charge_bytes{};
  uint64_t left_cache_work{},left_cache_binding_work{},left_cache_tiles{},left_cache_node_class_cells{};
  uint64_t left_cache_topologies_prepared{},left_cache_entries_prepared{},left_cache_hits{},left_cache_lookups{};
  // One eager ordered-DAG batch; compilation is a cache-work subset.
  uint64_t left_cache_dag_source_nodes{},left_cache_dag_unique_nodes{},left_cache_dag_unique_edges{};
  uint64_t left_cache_dag_intern_probes{},left_cache_dag_compile_work{},left_cache_dag_batches_prepared{};
  // Early policy diagnostics count current-D joins, separately from full
  // eager LEFT preparation. Partial counts are retained on failed queries.
  uint64_t bound_class_cells{},bound_tiles{},bound_checks{},bound_early_cuts{};
  uint64_t bound_skipped_classes{},bound_skipped_tiles{},bound_tail_lower_bound{};
  bool bound_early_cut_requested{};
};
struct resident_rs_part_bank_pair_report {
  rs_part_bank_handle bank{};rs_fold_handle result{};rs_part_bank_stats family{};
  rs_part_family_metrics second_preparation{};rs_part_pair_metrics optimization{};
  resident_sample_budget controller{},output{},query{},working{};
  rs_part_pair_conditioned_metrics conditioned{};
  uint64_t second_cut{__UINT64_MAX__},selector_work{},preparation_work{},work{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
// Value-only result of one synchronous three-clade exhaustive query.
struct resident_rs_part_bank_triple_report {
  rs_part_bank_handle bank{};rs_fold_handle result{};rs_part_bank_stats family{};
  rs_part_family_metrics second_preparation{},third_preparation{};rs_part_triple_metrics optimization{};
  resident_sample_budget controller{},output{},query{};
  uint64_t second_cut{__UINT64_MAX__},third_cut{__UINT64_MAX__},selector_work{},preparation_work{},work{};
  uint64_t max_work{},max_classes{},tile_classes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
// Full C searches on successive fixed A/B prefixes. Verification work fields
// are subsets of their phase; setup whole witnesses are not extra domain tuples.
struct rs_part_triple_conditioned_metrics {
  uint64_t prefixes_started{},prefixes_completed{},ab_materializations{},original_ab_reuses{},working_restorations{};
  uint64_t prefix_control_work{},ab_work{},ab_verification_work{},c_selector_work{};
  uint64_t c_preparation_work{},c_preparation_seed_work{},c_correspondence_work{},c_search_work{},c_search_identity_work{};
  uint64_t c_rebuilds{},c_preparation_seed_verifications{},c_search_identity_verifications{},c_incumbents_verified{};
  uint64_t c_incumbent_work{},c_incumbent_score_work{},c_incumbent_node_class_cells{};
  uint64_t c_selections_completed{},c_selections_verified{};
  uint64_t c_context_work{},c_context_binding_work{},c_context_inside_reuses{};
  uint64_t c_context_reused_forms{},c_context_evaluated_forms{},c_context_reused_classes{};
  uint64_t bounds{},pruned_prefixes{},covered_derivations{},left_branches{},right_branches{};
};
// A distinct entry/report keeps the exhaustive triple API and its layout held.
struct resident_rs_part_bank_triple_bnb_report {
  resident_rs_part_bank_triple_report base{};
  resident_sample_budget working{};
  rs_part_triple_conditioned_metrics conditioned{};
};
// Distinct global search: setup contexts carry no local whole-seed authority.
struct resident_rs_part_bank_triple_global_report {
  resident_rs_part_bank_triple_report base{};
  resident_sample_budget working{};
  rs_part_triple_global_metrics global{};
};
enum class rs_part_bank_checkpoint_policy : uint8_t { family,continuation,accumulation };
struct resident_rs_part_bank_checkpoint_report {
  rs_part_bank_stats before{},after{};
  resident_sample_budget writer{},reload_graph{},reload_fold{},query{};
  uint64_t work{},max_work{},max_output_bytes{},mapped_bytes{},wire_bytes{},reserved_bytes{},total_ns{};
  uint64_t wire_version{};
  bool attempted{},completed{},published{},cancelled{},temp_created{},temp_cleaned{},continuation_saved{};
  // Only the opt-in accumulation policy snapshots this scheduling value.
  // Current binds the actual basis; saved requires complete file publication.
  rs_part_bank_accumulation_stream accumulation_stream{};
  uint64_t accumulation_copy_bytes{};
  bool accumulation_current{},accumulation_saved{};
  // Completed source payloads only; source receipt work is already a subset
  // of WORK, not an additional charge or a freshly executed DP pass.
  uint64_t source_scores_reused{},source_scores_fresh{},reload_scores_fresh{},source_receipt_work{};
};
struct resident_rs_part_bank_restore_report {
  rs_part_bank_stats before{},after{};
  resident_sample_budget controller{},backing{},reload_graph{},query{};
  uint64_t work{},max_work{},max_output_bytes{},mapped_bytes{},wire_bytes{},reserved_bytes{},total_ns{};
  uint64_t wire_version{};
  bool attempted{},completed{},published{},cancelled{},continuation_restored{};
  // Decoded is declared input metadata, not an installed stream or authority.
  // It survives later framing/source/cap failures; current/restored require
  // the fully checked owner publication. Old formats leave these fields zero.
  rs_part_bank_accumulation_stream accumulation_stream{};
  uint64_t accumulation_copy_bytes{};
  bool accumulation_decoded{},accumulation_current{},accumulation_restored{};
};
struct resident_rs_checkpoint_report {
  rs_fold_handle source{};
  rs_checkpoint_metrics checkpoint{};
  resident_sample_budget writer{},reload_graph{},reload_fold{},query{};
  uint64_t max_work{},max_output_bytes{},max_record_bytes{},max_nodes{},max_edges{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},completed{},cancelled{};
};
struct resident_rs_search_checkpoint_report {
  rs_fold_handle source{};rs_sampled_search_cursor cursor{};
  rs_checkpoint_metrics checkpoint{};
  resident_sample_budget writer{},reload_graph{},reload_fold{},query{};
  uint64_t work{},native_work{},frame_work{},max_work{},max_output_bytes{},mapped_bytes{},wire_bytes{},reserved_bytes{},cursor_copy_bytes{},total_ns{};
  uint64_t wire_version{};
  bool attempted{},completed{},published{},cancelled{},temp_created{},temp_cleaned{},continuation_saved{};
};
struct resident_rs_search_restore_report {
  rs_fold_handle result{};rs_sampled_search_cursor cursor{};
  rs_fold_metrics preparation{};rs_score_metrics verification{};
  resident_sample_budget backing{},reload_graph{},query{};
  uint64_t work{},decode_work{},preparation_work{},verification_work{},max_work{},max_output_bytes{},mapped_bytes{},wire_bytes{},reserved_bytes{},cursor_copy_bytes{},total_ns{};
  uint64_t wire_version{};
  bool attempted{},completed{},published{},cancelled{},continuation_restored{};
};
struct resident_rs_envelopes_report {
  rs_fold_handle source{};
  rs_envelope_metrics analysis{};
  resident_sample_budget query{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},completed{},cancelled{};
};
struct resident_rs_context_report {
  rs_fold_handle source{};
  uint64_t cut{};
  rs_context_metrics preparation{};
  resident_sample_budget output{},query{};
  uint64_t reserved_bytes{},total_ns{};
  bool attempted{},completed{},cancelled{};
};
struct resident_rs_context_envelopes_report {
  rs_fold_handle carrier{},grammar{};
  uint64_t cut{},root_partition{},root_slot{};
  rs_context_metrics preparation{};
  rs_context_envelope_metrics analysis{};
  resident_sample_budget output{},query{};
  uint64_t work{},reserved_bytes{},total_ns{};
  bool attempted{},completed{},cancelled{};
};
struct resident_sample_job_report {
  uint64_t id{};
  sampling_job_status status{sampling_job_status::pending};
  errc problem{errc::none};
  uint64_t problem_offset{};
  sampling_metrics sampling{};
  sampling_validation_metrics validation{};
  // After publication/discard: current is zero for discarded outputs, even
  // native successful siblings. Peaks/cumulative work retain the attempt.
  resident_sample_budget output{};
};
struct resident_sample_report {
  object_handle source{};
  uint64_t seed{}, start{}, count{}, published{}, reserved_bytes{}, source_prepare_ns{}, total_ns{};
  bool source_prepared{}, cancelled{};
  // Native observations precede wrapper discard and include borrowed input
  // budget history. Requested/prepared workers do NOT prove CPU overlap.
  sampling_batch_metrics batch{};
  // One transient LIMIT reused for source validation then joined batch runtime.
  resident_sample_budget controller{};
  resident_sample_job_report jobs[4]{};
};
struct resident_minimum_sample_report {
  resident_sample_report common{};
  minimum_mutation_report preparation{};
  // Exact CURRENT charges immediately before native sample_batch, after output
  // wrapper acquisition. The prepared table is already included ONCE in the
  // controller charge; these are not peaks or whole workspace LIMITs.
  uint64_t native_source_current_bytes{}, native_controller_current_bytes{};
};
using resident_maximum_sample_report = resident_minimum_sample_report;
struct resident_rf_sample_report {
  resident_sample_report common{};
  rf_sampling_report preparation{};
  object_handle reference{};
  uint64_t native_source_current_bytes{}, native_controller_current_bytes{};
};
struct resident_diverse_job_report {
  uint64_t logical_id{},pool_index{},fitch_score{},total_rf{},minimum_rf_to_selected{},sum_rf_to_selected{};
  bool complete{};
  sampling_metrics sampling{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  resident_sample_budget output{};
};
struct resident_diverse_sample_report {
  object_handle source{};
  uint64_t seed{},start{},pool_size{},count{},keep_target{},published{},reserved_bytes{},total_ns{};
  bool attempted{},completed{},cancelled{};
  diverse_sampling_report extraction{};
  resident_diverse_job_report jobs[4]{};
};
struct resident_edge_penalty_row {uint64_t edge_id{};int64_t source_id{};record_edge_score score{};};
struct edge_penalty_consumer {
  bool (*row)(void*,const resident_edge_penalty_row&,error&) noexcept{};
  void* user{};
};
struct resident_edge_penalty_report {
  object_handle source{},result{};
  bool attempted{},analyzed{},completed{},published{},cancelled{};
  uint64_t rows_emitted{},reserved_bytes{},total_ns{};
  mutation_record_report preparation{};
  global_edge_penalty_report analysis{};
  penalty_graph_report projection{};
  resident_sample_budget controller{},score{},output{};
};
struct record_histogram_consumer {
  bool (*row)(void*,const record_score_count&,error&) noexcept{};
  void* user{};
};
struct resident_record_histogram_report {
  object_handle source{};
  bool attempted{},analyzed{},completed{},cancelled{};
  uint64_t rows_emitted{},reserved_bytes{},total_ns{};
  mutation_record_report preparation{};
  record_histogram_report analysis{};
  resident_sample_budget controller{},score{};
};
struct spr_whole_publication {
  const graph* whole{};
  object_handle source{},result{};
  uint64_t score{},ua_score{};
};
// Optional synchronous observation AFTER owned checkpoint publication and
// private scan/assignment retirement. The callback borrows a const whole and
// uses independent caller resources. It supplies no score/stop/acceptance
// feedback; a HOST capture refusal must stop that HOST before another call.
// USER and its resources outlive every call using the workspace options.
struct spr_whole_consumer {
  void (*published)(void*,const spr_whole_publication&) noexcept{};
  void* user{};
};
struct spr_checkpoint_options {
  uint64_t radius{},pair_cap{},packet_pairs{},max_completed_packets{};
  uint64_t support_cache_rows{}; // 0..16; positive requires affected_ancestors.
  uint64_t max_scan_ns{}; // Soft native scan budget; zero disables it.
  // All accepted topology edits share this ceiling. The legacy retained
  // prefix is strict; productive pulses count both strict and neutral edits.
  // Requires indexed scoring above 1; one soft budget covers the whole call.
  uint64_t max_commits{1};
  // Process-local indexed query policy, captured in the returned operation.
  // Authored commands use sparse; dense_control is a native qualification lane.
  fitch_trial_scoring trial_scoring{fitch_trial_scoring::sparse};
  bool source_removal_reuse{true},direct_sparse_build{true};
  bool numeric_source_removal{};
  uint64_t numeric_source_records{1000000},numeric_source_bytes{uint64_t{64}<<20},numeric_source_work{1000000000};
  bool productive{};
  radius_spr_optimizer_options optimizer{};
};
struct resident_spr_checkpoint_report {
  object_handle source{},result{};
  spr_checkpoint_options operation{};
  bool attempted{},scanned{},verified{},published{},improved{},cancelled{};
  uint64_t reserved_bytes{},total_ns{},baseline_score{},baseline_ua_score{},score{},ua_score{};
  // Completed support memcpy work, including failed scans; diagnostic bytes
  // saturate like memory_budget::tracked_copy_bytes, without replacing errors.
  uint64_t support_cache_copy_bytes{};
  radius_spr_parallel_report scan{};
  radius_spr_ranked_packet_report packets{};
  radius_spr_ranked_checkpoint checkpoint{};
  radius_spr_retained_prefix_report retained{};
  radius_spr_optimizer_report optimizer{};
  spr_result move{};
  compact_snapshot_metrics projection{};
  fitch_metrics assignment{};
  fitch_validation_metrics verification{};
  resident_sample_budget controller{},main_working{},output{},lane_working[4]{},lane_scoring[4]{};
  sampling_fitch_generation_metrics parallel_generation{};
  sampling_fitch_verification_metrics parallel_verification{};
  uint64_t extra_score_lanes{};
  resident_sample_budget extra_scoring{}; // Sum over additional final SCORE owners.
};
struct resident_record_trim_report {
  object_handle source{};
  bool attempted{}, completed{}, published{}, cancelled{};
  uint64_t reserved_bytes{}, total_ns{};
  mutation_record_report preparation{};
  mutation_record_trim_report trim{};
  mutation_record_trim_validation_report verification{};
  resident_sample_budget controller{}, score{}, output{};
};
struct resident_rf_trim_report {
  object_handle source{}, reference{};
  bool attempted{}, completed{}, published{}, cancelled{};
  uint64_t reserved_bytes{}, total_ns{};
  rf_sampling_report preparation{};
  rf_trim_report trim{};
  rf_trim_validation_report verification{};
  resident_sample_budget controller{}, score{}, output{};
};
struct resident_validation_budget {
  uint64_t limit_bytes{}, current_bytes{}, peak_bytes{}, scratch_peak_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{};
};
struct resident_validation_job_report {
  object_handle source{};
  validation_job_status status{validation_job_status::pending};
  errc problem{errc::none};
  uint64_t problem_offset{};
  // Exact native counters as returned, including a failed attempt's prefix.
  validation_metrics validation{};
  uint64_t validation_ns{};
  // Transient private budget: current is zero after the joined call. Peak is
  // total budget high-water; scratch_peak counts only scratch-tagged storage.
  resident_validation_budget scratch{};
};
struct resident_validation_report {
  uint64_t count{}, reserved_bytes{}, total_ns{};
  // Native admission uses unique source CURRENT charges and planned runtime;
  // reserved_bytes above instead includes ALL workspace LIMIT reservations.
  // Overlapping job-body lifetimes do not prove CPU overlap or within-graph
  // parallelism: each exact semantic validator remains serial.
  validation_batch_metrics batch{};
  resident_validation_budget controller{};
  resident_validation_job_report jobs[4]{};
};
struct resident_fitch_request {
  object_handle source{};
  const char* destination{};
};
struct resident_fitch_budget {
  uint64_t limit_bytes{}, current_bytes{}, peak_bytes{}, scratch_peak_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{};
};
struct resident_fitch_job_report {
  object_handle source{};
  fitch_job_status status{fitch_job_status::pending};
  errc problem{errc::none};
  uint64_t problem_offset{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  // Observed after publication/discard: current is zero for discarded jobs.
  resident_fitch_budget output{};
};
struct resident_fitch_report {
  uint64_t count{}, initialized_sources{}, published{}, initialization_ns{}, reserved_bytes{};
  // Native observations precede wrapper discard and include borrowed input
  // budgets. These are NOT the workspace's final owned/reserved totals.
  fitch_batch_metrics batch{};
  // One LIMIT reused for serial initialization scratch, then joined runtime.
  // Its peak is the observed reused-budget peak, not the sum of phase peaks.
  resident_fitch_budget controller{};
  resident_fitch_job_report jobs[4]{};
};
struct resident_merge_input_report {
  object_handle source{};
  bool attempted{}, added{};
  errc problem{errc::none};
  uint64_t problem_offset{}, add_ns{};
};
struct resident_merge_report {
  uint64_t count{}, added{}, published{}, reserved_bytes{};
  // A completed staged snapshot's actual sizes, even if later validation or
  // cancellation prevents publication. Zero before a successful snapshot.
  uint64_t output_nodes{}, output_edges{}, output_mutations{}, output_alleles{};
  uint64_t initialize_ns{}, validation_ns{}, total_ns{};
  uint32_t workers_requested{}, workers_used{};
  bool snapshot_attempted{}, snapshot_complete{}, validated{}, cancelled{};
  // Native work/prefix observations survive destruction of the temporary owner.
  // They do not make occurrence counts part of the published snapshot graph.
  merge_metrics merge{};
  validation_metrics validation{};
  // After cleanup: merger current is zero; output current is retained only on
  // success. Peaks/cumulative work are not rolled back when output is discarded.
  resident_merge_budget merger{}, output{};
  resident_merge_input_report inputs[4]{};
};
struct resident_prepared_merge_job_report {
  object_handle source{};
  uint64_t input_index{};
  merge_preparation_status status{merge_preparation_status::pending};
  merge_preparation_report preparation{};
  resident_merge_budget memory{};
};
struct resident_prepared_merge_report {
  // Common inputs are logical ordered IMPORT occurrences; common.workers_used
  // describes serial canonical import, never the independent preparation pool.
  resident_merge_report common{};
  uint64_t unique_sources{}, input_to_preparation[4]{};
  merge_preparation_batch_metrics batch{};
  resident_prepared_merge_job_report preparations[4]{};
  merge_prepared_add_report imports[4]{};
  resident_merge_budget controller{};
  // Actual unique-source-budget/controller CURRENT immediately before batch;
  // native admission adds these plus each unique preparation LIMIT.
  uint64_t source_current_bytes{}, controller_current_bytes{};
};
struct resident_merger_prepared_add_report {
  merger_stats before{}, after{};
  uint64_t count{}, added{}, unique_sources{}, reserved_bytes{}, total_ns{};
  bool cancelled{};
  uint64_t input_to_preparation[4]{};
  resident_merge_input_report inputs[4]{};
  merge_preparation_batch_metrics batch{};
  resident_prepared_merge_job_report preparations[4]{};
  merge_prepared_add_report imports[4]{};
  resident_merge_budget controller{};
  uint64_t source_current_bytes{}, controller_current_bytes{};
  // ONE whole-lifetime retained MERGE observation, NOT a per-call delta.
  merge_metrics cumulative{};
};
struct resident_fragment_final_report {
  resident_merge_report common{};
  fragment_context_batch_report fragments{};
};
struct resident_fragment_prepared_final_report {
  resident_merge_report common{};
  prepared_fragment_context_batch_report fragments{};
  // Mapping indexes logical FRAGMENTS only (BASE is never a preparation job).
  // preparation.input_index is the corresponding common.inputs index (1..3).
  uint64_t unique_sources{}, input_to_preparation[3]{};
  merge_preparation_batch_metrics batch{};
  resident_prepared_merge_job_report preparations[3]{};
  resident_merge_budget controller{};
  // Actual unique donor-budget/controller CURRENT immediately before batch,
  // distinct from common.reserved_bytes' held LIMIT reservation.
  uint64_t source_current_bytes{}, controller_current_bytes{};
};
struct resident_subdag_merge_report {
  resident_merge_report common{};
  subdag_context_report subdag{};
};
struct resident_subdag_request {
  object_handle donor{};
  uint64_t source_edge{};
};
struct resident_subdag_final_report {
  resident_merge_report common{};
  subdag_context_final_report subdags{};
};
struct resident_prepared_subdag_job_report {
  resident_subdag_request request{};
  uint64_t input_index{}; // First corresponding common.inputs index, 1..3.
  merge_preparation_status status{merge_preparation_status::pending};
  merge_preparation_report preparation{};
  resident_merge_budget memory{};
};
struct subdag_novelty_options {
  bool enabled{};
  uint64_t query_bytes{uint64_t{128} << 20}; // Ignored entirely when disabled.
};
struct resident_subdag_novelty_report {
  subdag_novelty_options operation{};
  // Diagnostic phase only; complete remains true after a later native
  // staging/attachment failure. Preparation failures never enter this phase.
  bool attempted{}, captured{}, complete{}, cancelled{};
  uint64_t partition_prefix{}, attempted_queries{}, completed_queries{};
  // Each U preparation is queried once. The logical total repeats its count
  // for every N occurrence using input_to_preparation, without another query.
  uint64_t unique_novel_labels{}, logical_novel_labels{}, total_ns{};
  merge_prepared_partition_novelty_report queries[3]{};
  resident_merge_budget query{}; // ONE reused serial budget, retired before snapshot.
  errc problem{errc::none}; uint64_t problem_offset{};
};
struct resident_subdag_prepared_final_report {
  resident_merge_report common{}; // workers_used describes SERIAL canonical integration.
  prepared_subdag_context_batch_report subdags{};
  // Exact validated (donor handle,source_edge) jobs, not distinct donor count.
  // Every ordered logical request still stages/attaches once.
  uint64_t unique_preparations{}, input_to_preparation[3]{};
  merge_preparation_batch_metrics batch{};
  resident_prepared_subdag_job_report preparations[3]{};
  resident_merge_budget controller{};
  // Distinct DONOR-budget CURRENT and controller CURRENT before the batch.
  // Native admission adds U PREP LIMITs; common.reserved_bytes instead includes
  // the whole inventory plus private MERGE/future OUTPUT/controller/U PREP
  // and opt-in D DONOR LIMITs, plus ONE reusable QUERY LIMIT when enabled.
  uint64_t source_current_bytes{}, controller_current_bytes{};
  resident_subdag_novelty_report novelty{};
  uint64_t caller_report_bytes{}; // Caller-owned record, not an allocated private owner.
  // Enabled only by positive workspace_options::merge_donor_bytes. D groups
  // exact donor handles; U remains exact (handle,edge), and N stays ordered.
  uint64_t unique_donors{}, preparation_to_donor[3]{};
  merge_preparation_batch_metrics donor_batch{};
  resident_prepared_merge_job_report donors[3]{};
  // Actual ready D-budget CURRENT immediately before the U batch. Its native
  // admission adds distinct SOURCE/D CURRENT, controller CURRENT and U LIMITs.
  uint64_t donor_current_bytes{};
};
struct resident_merger_begin_report {
  object_handle source{};
  merger_stats status{};
  bool initialized{}, base_attempted{}, base_added{}, cancelled{};
  uint64_t initialize_ns{}, add_ns{}, total_ns{};
};
struct resident_merger_stage_report {
  object_handle source{};
  merger_stats status{};
  retained_subdag_stage_report stage{};
  bool cancelled{};
  uint64_t total_ns{};
};
struct resident_merger_fragment_report {
  object_handle source{};
  merger_stats status{};
  retained_fragment_stage_report stage{};
  bool cancelled{};
  uint64_t total_ns{};
};
struct resident_merger_add_report {
  resident_merge_input_report input{};
  merger_stats status{};
  uint64_t source_nodes{}, source_edges{}, total_ns{};
  bool cancelled{};
};
struct resident_merger_publish_report {
  object_handle result{};
  merger_stats status{};
  retained_subdag_reconcile_report reconciliation{};
  bool snapshot_attempted{}, snapshot_complete{}, validated{}, published{}, cancelled{};
  uint64_t output_nodes{}, output_edges{}, output_mutations{}, output_alleles{};
  uint64_t snapshot_ns{}, validation_ns{}, total_ns{};
  merge_metrics merge{};
  validation_metrics validation{};
  resident_merge_budget output{};
};
struct resident_merger_prepared_publish_report {
  resident_merger_publish_report common{};
  snapshot_plan_report plan{};
};
struct resident_merger_retire_report {
  // Status is the final copied pre-retirement observation. Released budget is
  // observed AFTER native destruction, retaining peaks/work with current zero.
  merger_stats status{};
  resident_merge_budget released{};
  uint64_t total_ns{};
};
struct resident_clade_merge_report {
  object_handle parent{}, fragment{};
  uint64_t source_node{}, source_parent{}, source_edge{}, preorder_begin{}, preorder_end{};
  uint64_t subtree_nodes{}, subtree_leaves{}, boundary_entries{}, reserved_bytes{};
  // Actual complete snapshot sizes, even when later validation/publication
  // fails. No attempted partial snapshot is described as a complete graph.
  uint64_t output_nodes{}, output_edges{}, output_mutations{}, output_alleles{};
  uint32_t workers_requested{}, workers_used{};
  // added means successful native ingestion, NOT novelty or score improvement.
  bool atlas_prepared{}, merger_initialized{}, source_bound{}, anchor_prepared{}, added{};
  bool snapshot_attempted{}, snapshot_complete{}, validated{}, published{}, cancelled{};
  anchored_source_metrics atlas{};
  merge_metrics merge{};
  validation_metrics validation{};
  // Current-attempt outer timings; native snapshot_ns is inside merge.
  uint64_t atlas_prepare_ns{}, initialize_ns{}, bind_ns{}, anchor_prepare_ns{}, add_ns{};
  uint64_t validation_ns{}, total_ns{};
  // Copied after temporary owners retire: controller/merger current0, output
  // current0 on discard or independently retained on publication.
  resident_merge_budget controller{}, merger{}, output{};
};
struct resident_clade_merge_request {
  uint64_t node{};
  object_handle fragment{};
};
struct resident_clade_merge_request_report {
  object_handle fragment{};
  uint64_t source_node{}, source_parent{}, source_edge{}, preorder_begin{}, preorder_end{};
  uint64_t subtree_nodes{}, subtree_leaves{}, boundary_entries{};
  // attempted means native addition was entered, not anchor preparation.
  bool anchor_prepared{}, attempted{}, added{};
  errc problem{errc::none};
  uint64_t problem_offset{}, anchor_prepare_ns{}, add_ns{};
};
struct resident_clade_merge_batch_report {
  object_handle parent{};
  // added counts successful native ingestions, NOT novelty or publication.
  uint64_t count{}, added{}, reserved_bytes{};
  // Actual sizes after one complete snapshot, even if later work fails.
  uint64_t output_nodes{}, output_edges{}, output_mutations{}, output_alleles{};
  uint32_t workers_requested{}, workers_used{};
  bool atlas_prepared{}, merger_initialized{}, source_bound{};
  bool snapshot_attempted{}, snapshot_complete{}, validated{}, published{}, cancelled{};
  anchored_source_metrics atlas{};
  merge_metrics merge{};
  validation_metrics validation{};
  // Anchor/add intervals belong to each request; native merge.snapshot_ns owns
  // snapshot timing. Native mapping and ordinary-add intervals may overlap.
  uint64_t atlas_prepare_ns{}, initialize_ns{}, bind_ns{}, validation_ns{}, total_ns{};
  // Copied after temporary owners retire; discarded output current is zero.
  resident_merge_budget controller{}, merger{}, output{};
  resident_clade_merge_request_report requests[3]{};
};
// One common native/budget record, not a second merge transaction. Only the
// first clades.count (1..2) requests are meaningful; base.source is a copied
// checked handle and never extends the source owner's lifetime.
struct resident_clade_merge_into_report {
  resident_clade_merge_batch_report clades{};
  resident_merge_input_report base{};
};
struct resident_spr_budget {
  uint64_t limit_bytes{}, current_bytes{}, peak_bytes{}, scratch_peak_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{};
};
struct resident_spr_job_report {
  object_handle source{};
  uint64_t id{};
  bool initialized{};
  sampling_job_status status{sampling_job_status::pending};
  sampling_job_status search_status{sampling_job_status::pending};
  sampling_job_status publication_status{sampling_job_status::pending};
  errc problem{errc::none};
  uint64_t problem_offset{};
  retained_spr_query initial{};
  uint64_t initial_rng_state{}, final_rng_state{}, initial_node_slots{}, initial_edge_slots{};
  uint64_t final_score{}, final_ua_score{}, completed_trials{}, accepted{}, ties{}, worse{}, query_count{}, exhausted{};
  // Owned value journal, not retained_spr_job's owner/budget/record pointers.
  // completed_trials identifies complete resolutions; a following slot may
  // contain the native partial failed/exhausted attempt's diagnostic prefix.
  retained_spr_trial trials[8]{};
  spr_metrics working{};
  compact_snapshot_metrics compact{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  // After cleanup: working current is zero; output current is retained only
  // for an all-published result. Peaks/cumulative attempt work do not roll back.
  resident_spr_budget working_budget{}, output_budget{};
  uint64_t prepare_ns{}, search_ns{}, publication_ns{};
};
struct resident_spr_report {
  uint64_t seed{}, start{}, trials{}, count{}, published{}, reserved_bytes{}, prepare_ns{}, total_ns{};
  bool cancelled{};
  // Runtime is acquired pool geometry; each native phase uses min(count,
  // requested workers). These pre-wrapper-discard observations prove neither
  // CPU overlap nor final workspace ownership. One executor serves both phases.
  sampling_batch_metrics runtime{};
  sampling_spr_batch_metrics search{}, publication{};
  resident_spr_budget controller{};
  resident_spr_job_report jobs[4]{};
};
struct resident_minimum_spr_view_report {
  sampling_job_status status{sampling_job_status::pending};
  errc problem{errc::none};
  uint64_t problem_offset{};
  sampling_metrics selection{};
  sampling_validation_metrics validation{};
  // Actual private working-budget CURRENT after joined selection, when that
  // budget owns ONLY the temporary view. Not logical table payload or a peak.
  uint64_t retained_bytes{};
};
struct resident_minimum_spr_report {
  resident_spr_report common{};
  minimum_mutation_report preparation{};
  sampling_batch_metrics sampling{};
  uint64_t sample_seed{}, source_prepare_ns{}, sampling_ns{};
  // Exact CURRENT components immediately before each native phase. The one
  // source budget is borrowed once; workspace-held unrelated quotas are not
  // native admission. Selection owns the DP; search/publication do not.
  uint64_t native_source_current_bytes{}, native_controller_current_bytes{};
  uint64_t search_source_current_bytes{}, search_controller_current_bytes{};
  uint64_t publication_source_current_bytes{}, publication_controller_current_bytes{};
  resident_minimum_spr_view_report views[4]{};
};
struct resident_best_spr_job_report {
  object_handle source{};
  uint64_t id{};
  bool initialized{};
  sampling_job_status status{sampling_job_status::pending};
  sampling_job_status search_status{sampling_job_status::pending};
  sampling_job_status publication_status{sampling_job_status::pending};
  errc problem{errc::none};
  uint64_t problem_offset{};
  // Copied aggregate/winner observations, never the caller-owned candidate
  // journal or working pointers. Prefix best is not a committed winner.
  radius_spr_report search{};
  spr_metrics working{};
  compact_snapshot_metrics compact{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  resident_spr_budget working_budget{}, output_budget{};
  uint64_t prepare_ns{}, search_ns{}, publication_ns{};
  // Retired private SCORE history for cached serial radius scoring only.
  resident_spr_budget scoring_budget{};
};
struct resident_minimum_best_spr_report {
  uint64_t sample_seed{}, start{}, count{}, radius{}, pair_cap{}, published{};
  uint64_t reserved_bytes{}, prepare_ns{}, total_ns{}, source_prepare_ns{}, sampling_ns{};
  bool cancelled{};
  minimum_mutation_report preparation{};
  sampling_batch_metrics runtime{}, sampling{};
  sampling_spr_batch_metrics search{}, publication{};
  resident_spr_budget controller{};
  // Same actual phase CURRENT scopes as minimum random SPR. The source may
  // share MAIN with newly allocated wrappers, so these need not be equal.
  uint64_t native_source_current_bytes{}, native_controller_current_bytes{};
  uint64_t search_source_current_bytes{}, search_controller_current_bytes{};
  uint64_t publication_source_current_bytes{}, publication_controller_current_bytes{};
  resident_minimum_spr_view_report views[4]{};
  resident_best_spr_job_report jobs[4]{};
};
struct resident_descent_spr_job_report {
  object_handle source{};
  uint64_t id{};
  bool initialized{};
  sampling_job_status status{sampling_job_status::pending};
  sampling_job_status search_status{sampling_job_status::pending};
  sampling_job_status publication_status{sampling_job_status::pending};
  errc problem{errc::none};
  uint64_t problem_offset{};
  // Native aggregates and actual last epoch, never dynamic epoch/candidate
  // spans. Earlier private commits may survive a later failed epoch.
  radius_spr_descent_report search{};
  spr_metrics working{};
  compact_snapshot_metrics compact{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  resident_spr_budget working_budget{}, output_budget{};
  uint64_t prepare_ns{}, search_ns{}, publication_ns{};
};
struct resident_minimum_descent_spr_report {
  uint64_t sample_seed{}, start{}, count{}, radius{}, pair_cap{}, max_epochs{}, published{};
  uint64_t reserved_bytes{}, prepare_ns{}, total_ns{}, source_prepare_ns{}, sampling_ns{};
  bool cancelled{};
  minimum_mutation_report preparation{};
  sampling_batch_metrics runtime{}, sampling{};
  sampling_spr_batch_metrics search{}, publication{};
  resident_spr_budget controller{};
  uint64_t native_source_current_bytes{}, native_controller_current_bytes{};
  uint64_t search_source_current_bytes{}, search_controller_current_bytes{};
  uint64_t publication_source_current_bytes{}, publication_controller_current_bytes{};
  resident_minimum_spr_view_report views[4]{};
  resident_descent_spr_job_report jobs[4]{};
};
// Private feedback has no numbered public candidate handles. phase.start is
// round*count and phase.jobs[].source remains the invalid/default handle;
// generation identifies the actual frozen canonical source instead.
struct resident_feedback_assignment {
  sampling_job_status status{sampling_job_status::pending};
  bool attempted{}, verified{}, add_attempted{}, added{};
  errc problem{errc::none};
  uint64_t problem_offset{}, score{}, ua_score{}, compact_mutations{};
  uint64_t nodes{}, edges{}, mutations{}, alleles{}, assignment_ns{}, add_ns{};
};
struct resident_feedback_snapshot {
  bool attempted{}, complete{}, validated{};
  uint64_t nodes{}, edges{}, mutations{}, alleles{}, snapshot_ns{}, validation_ns{};
  snapshot_plan_report plan{};
  validation_metrics validation{};
};
struct resident_merger_trimmed_publish_report {
  object_handle result{};
  merger_stats status{};
  retained_subdag_reconcile_report reconciliation{};
  bool published{}, cancelled{};
  errc problem{errc::none};
  uint64_t problem_offset{}, reserved_bytes{}, total_ns{};
  uint64_t output_nodes{}, output_edges{}, output_mutations{}, output_alleles{};
  // One immutable canonical CURRENT snapshot and a local/cost-only plan.
  // The minimum is per represented tree's stored mutation-record cost, not
  // the retained DAG's union records or a fresh Fitch assignment.
  resident_feedback_snapshot snapshot{};
  minimum_mutation_report preparation{};
  minimum_trim_report trim{};
  minimum_trim_validation_report verification{};
  merge_metrics merge{}; // CUMULATIVE retained MERGE history.
  // Distinct owners, observed after SOURCE/plan/verification scratch retire.
  // OUTPUT alone remains live after publication. Admission includes held MERGE
  // once through inventory; caller-owned report storage is not an owner.
  resident_merge_budget source{}, controller{}, score{}, output{};
};
struct resident_feedback_round_report {
  uint64_t round{}, generation{}, baseline_added{}, endpoint_eligible{}, endpoint_added{};
  bool attempted{}, completed{};
  // ONE actual phase report per round, not a second transaction. published is
  // always zero: only the outer final result can enter the public registry.
  resident_minimum_descent_spr_report phase{};
  sampling_spr_batch_metrics baseline_batch{};
  uint64_t baseline_source_current_bytes{}, baseline_controller_current_bytes{};
  resident_feedback_assignment baseline[4]{}, endpoint[4]{};
  resident_feedback_snapshot snapshot{};
  uint64_t total_ns{};
};
struct resident_minimum_feedback_report {
  object_handle source{}, result{};
  uint64_t sample_seed{}, count{}, radius{}, pair_cap{}, max_epochs{}, rounds{};
  uint64_t attempted_rounds{}, completed_rounds{}, reserved_bytes{};
  bool initialized{}, base_attempted{}, base_added{}, published{}, cancelled{};
  errc problem{errc::none};
  uint64_t problem_offset{}, initialize_ns{}, base_add_ns{}, total_ns{};
  resident_feedback_snapshot initial{};
  resident_feedback_round_report round[2]{};
  merge_metrics merge{};
  // Whole lifetime observations, counted ONCE. Per-round phase budget fields
  // are cumulative prefix observations and must not be summed across rounds.
  resident_spr_budget controller{}, working[4]{}, assigned[4]{}, merger{}, output{};
};
struct resident_collect_job_report {
  object_handle source{}; // Invalid: generation is private, not a registry slot.
  uint64_t id{};
  bool initialized{};
  sampling_job_status status{sampling_job_status::pending}, search_status{sampling_job_status::pending};
  sampling_job_status publication_status{sampling_job_status::pending};
  errc problem{errc::none}; uint64_t problem_offset{};
  radius_spr_collect_report search{};
  spr_metrics working{};
  // LAST actual rank assignment, not a fictitious descent endpoint or a sum.
  compact_snapshot_metrics compact{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  resident_spr_budget working_budget{}, output_budget{};
  uint64_t prepare_ns{}, search_ns{}, publication_ns{};
  resident_spr_budget scoring_budget{};
};
struct resident_collect_phase_report {
  uint64_t sample_seed{}, start{}, count{}, radius{}, pair_cap{}, max_moves{}, published{};
  uint64_t reserved_bytes{}, prepare_ns{}, total_ns{}, source_prepare_ns{}, sampling_ns{};
  bool cancelled{};
  minimum_mutation_report preparation{};
  sampling_batch_metrics runtime{}, sampling{};
  // publication is the LAST actual rank batch, never the sum across ranks.
  sampling_spr_batch_metrics search{}, publication{};
  resident_spr_budget controller{};
  uint64_t native_source_current_bytes{}, native_controller_current_bytes{};
  uint64_t search_source_current_bytes{}, search_controller_current_bytes{};
  uint64_t publication_source_current_bytes{}, publication_controller_current_bytes{};
  resident_minimum_spr_view_report views[4]{};
  resident_collect_job_report jobs[4]{};
};
struct resident_collect_rank_job_report {
  radius_spr_rank selected{};
  bool eligible{}, begun{}, rolled_back{};
  errc problem{errc::none};
  uint64_t problem_offset{}, begin_ns{}, rollback_ns{};
  resident_feedback_assignment assignment{};
};
struct resident_collect_rank_report {
  uint64_t rank{}, eligible{}, added{};
  sampling_spr_batch_metrics batch{};
  uint64_t source_current_bytes{}, controller_current_bytes{};
  resident_collect_rank_job_report jobs[4]{};
};
struct resident_collect_round_report {
  uint64_t round{}, generation{}, baseline_added{}, alternatives_added{};
  bool attempted{}, completed{};
  resident_collect_phase_report phase{};
  sampling_spr_batch_metrics baseline_batch{};
  uint64_t baseline_source_current_bytes{}, baseline_controller_current_bytes{};
  resident_feedback_assignment baseline[4]{};
  resident_collect_rank_report rank[4]{};
  resident_feedback_snapshot snapshot{};
  uint64_t total_ns{};
};
struct resident_minimum_collect_report {
  object_handle source{}, result{};
  uint64_t sample_seed{}, count{}, radius{}, pair_cap{}, max_moves{}, rounds{};
  uint64_t attempted_rounds{}, completed_rounds{}, reserved_bytes{};
  bool initialized{}, base_attempted{}, base_added{}, published{}, cancelled{};
  errc problem{errc::none};
  uint64_t problem_offset{}, initialize_ns{}, base_add_ns{}, total_ns{};
  resident_feedback_snapshot initial{};
  resident_collect_round_report round[2]{};
  merge_metrics merge{};
  resident_spr_budget controller{}, working[4]{}, assigned[4]{}, merger{}, output{};
};
// One collection into an EXISTING retained merger. Before/status and merge are
// cumulative owner observations; all other work/budgets belong to THIS call.
// No BASE is re-added and no public graph is published. Failure may retain an
// accepted baseline/rank prefix in the owner, including actual native poison.
struct resident_merger_collect_report {
  merger_stats before{}, status{};
  uint64_t sample_seed{}, start{}, count{}, radius{}, pair_cap{}, max_moves{};
  uint64_t reserved_bytes{}, total_ns{};
  bool attempted{}, completed{}, cancelled{};
  errc problem{errc::none}; uint64_t problem_offset{};
  resident_feedback_snapshot initial{};
  resident_collect_phase_report phase{};
  sampling_spr_batch_metrics baseline_batch{};
  uint64_t baseline_source_current_bytes{}, baseline_controller_current_bytes{};
  uint64_t baseline_added{}, alternatives_added{};
  resident_feedback_assignment baseline[4]{};
  resident_collect_rank_report rank[4]{};
  merge_metrics merge{};
  // ONE temporary source and one reusable assigned budget per trajectory. The
  // retained MERGE budget is already present in before/status, never duplicated.
  resident_spr_budget source_budget{}, controller{}, working[4]{}, assigned[4]{};
};
// ALL collection has no K-sized copied history. LAST is reset before each
// attempted replay ordinal; its rank is that ordinal, NOT score rank. Native
// phase.jobs[].search.ranked_moves counts ALL selected records; phase.max_moves
// is zero (not applicable). Every baseline/replay borrows the same frozen source.
struct resident_merger_collect_all_report {
  merger_stats before{}, status{};
  uint64_t sample_seed{}, start{}, count{}, radius{}, pair_cap{};
  uint64_t reserved_bytes{}, total_ns{}, caller_report_bytes{};
  bool attempted{}, completed{}, cancelled{};
  errc problem{errc::none}; uint64_t problem_offset{};
  resident_feedback_snapshot initial{};
  resident_collect_phase_report phase{};
  sampling_spr_batch_metrics baseline_batch{};
  uint64_t baseline_source_current_bytes{}, baseline_controller_current_bytes{};
  uint64_t baseline_added{}, alternatives_added{}, alternatives_added_per_row[4]{};
  // Attempted before begins; verified after the ALL-row total+UA assignment
  // barrier; completed only after all rollbacks and ordered imports succeed.
  uint64_t replay_batches_attempted{}, replay_batches_verified{}, replay_batches_completed{};
  resident_feedback_assignment baseline[4]{};
  resident_collect_rank_report last{};
  merge_metrics merge{}; // CUMULATIVE retained-owner history, not this call only.
  // Post-cleanup temporary histories, each counted once. MERGE is already held.
  resident_spr_budget source_budget{}, controller{}, working[4]{}, assigned[4]{};
};
struct resident_merger_collect_round_trace {
  uint64_t round{}, start{};
  bool attempted{}, completed{}, cancelled{}, objective_observed{};
  errc problem{errc::none}; uint64_t problem_offset{};
  // Observed only after THIS round succeeds, from its frozen PRE-round source.
  uint64_t observed_pre_round_objective{}, best_observed_objective{}, idle_rounds{};
  uint64_t public_add_attempts{}, baseline_added{}, alternatives_added{};
  uint64_t pairs{}, scored_pairs{}, query_count{}, ranked_moves{};
  uint64_t reserved_bytes{}, total_ns{}, temporary_allocations{}, temporary_tracked_copy_bytes{};
};
// Bounded serial rounds around the internally parallel ALL collector. Patience
// checks successful PRE-round objectives after collection, not the final DAG.
// A last import can improve CURRENT after the observation: no convergence claim.
struct resident_merger_collect_rounds_report {
  merger_stats before{}, status{};
  uint64_t sample_seed{}, start{}, count{}, radius{}, pair_cap{}, max_rounds{}, patience{};
  bool attempted{}, completed{}, cancelled{}, objective_observed{};
  bool patience_triggered{}, round_limit_reached{};
  errc problem{errc::none}; uint64_t problem_offset{};
  uint64_t attempted_rounds{}, completed_rounds{};
  // LAST successful observation only, never a final/current minimum after work.
  uint64_t observed_pre_round_objective{}, best_observed_objective{}, idle_rounds{};
  // Aggregate actual native import attempts, including an added0 poison attempt.
  // This retains earlier effects even when LAST rejects before any later add.
  uint64_t public_add_attempts{}, baseline_added{}, alternatives_added{};
  uint64_t replay_batches_attempted{}, replay_batches_verified{}, replay_batches_completed{};
  // Reserved LIMITs are the maximum round, NOT the sum. Temporary allocations /
  // copies sum the retired SOURCE/controller/WORK/ASSIGNED budgets once per call;
  // they exclude caller reports, MAIN wrappers and the cumulative retained MERGE.
  uint64_t reserved_bytes{}, rounds_ns{}, total_ns{}, caller_report_bytes{};
  uint64_t temporary_allocations{}, temporary_tracked_copy_bytes{};
  resident_merger_collect_round_trace rounds[4]{};
  resident_merger_collect_all_report last{}; // Real LAST call, including failure.
  merge_metrics merge{}; // CUMULATIVE retained-owner history; never summed.
};
struct all_novelty_options {
  uint64_t novelty_penalty{};
  uint64_t query_bytes{uint64_t{128} << 20}; // Private per-row LIMIT; unused at penalty0.
};
struct resident_all_novelty_term {
  bool attempted{}, admitted{};
  uint64_t parsimony_gain{}, penalty_cost{};
  merge_partition_novelty_report query{};
};
struct resident_all_novelty_report {
  all_novelty_options operation{};
  bool captured{};
  // Queries count actual attempts; novel_partitions sums completed query
  // results. admitted/filtered count completed cost decisions, not imports or
  // all-row barrier success. total_ns sums entered query/cost phase time.
  uint64_t partition_prefix{}, queries{}, novel_partitions{}, admitted{}, filtered{}, total_ns{};
  resident_all_novelty_term last[4]{}; // Actual LAST replay ordinal, original logical rows.
  resident_spr_budget query[4]{}; // Retired QUERY histories, counted once per row.
};
// Direct fixed-boundary TREE inputs, not minimum-selected complete sources.
// Imported counts below are fragment-context calls, NOT complete graphs_added.
struct resident_merger_fragments_all_report {
  merger_stats before{}, status{};
  object_handle sources[4]{};
  uint64_t start{}, count{}, radius{}, pair_cap{}, reserved_bytes{}, total_ns{}, caller_report_bytes{};
  bool attempted{}, completed{}, cancelled{};
  errc problem{errc::none}; uint64_t problem_offset{};
  // Neutral collection observations: preparation/sampling/views and sample_seed
  // stay unattempted/default. Jobs name their actual donor handles.
  resident_collect_phase_report phase{};
  sampling_spr_batch_metrics baseline_score_batch{};
  working_fitch_metrics baseline_score[4]{};
  sampling_job_status baseline_score_status[4]{};
  sampling_spr_batch_metrics baseline_batch{};
  // Phase/baseline/LAST source CURRENT sums ALL distinct held donor budgets,
  // not owner LIMITs. Native packed rank-batch admission uses ACTIVE rows;
  // these domains must not be equated for mixed-eligible ranks.
  uint64_t baseline_source_current_bytes{}, baseline_controller_current_bytes{};
  uint64_t baseline_added{}, alternatives_added{}, alternatives_added_per_row[4]{};
  uint64_t replay_batches_attempted{}, replay_batches_verified{}, replay_batches_completed{};
  resident_feedback_assignment baseline[4]{};
  resident_collect_rank_report last{}; // Actual LAST traversal ordinal only.
  uint64_t fragment_calls{}, fragment_successes{}, fragment_failures{}, fragment_attempt_ns{};
  fragment_context_work context_work{}; // THIS call's native deltas, including failure.
  merge_metrics merge{}; // CUMULATIVE retained owner; never sum with context_work.
  resident_spr_budget controller{}, working[4]{}, assigned[4]{}; // Post-drain, once.
  resident_all_novelty_report novelty{};
};
struct automatic_clade_options {
  uint64_t iteration{}, switch_after{}, min_leaves{2}, max_leaves{__UINT64_MAX__};
  uint64_t selection_seed{}, radius{}, pair_cap{};
  all_novelty_options novelty{};
};
struct resident_auto_clade_row {
  object_handle tree{};
  bool before_switch{}, whole{}, proper{}, no_eligible{}, atlas_prepared{}, extracted{}, validated{};
  anchored_source_metrics atlas{};
  anchored_clade_selection_report selection{};
  anchored_extraction_metrics extraction{};
  // Additional proper-fragment validation only. Whole sources were already
  // semantically validated by atlas initialization (atlas.validation_ns).
  validation_metrics validation{};
  uint64_t boundary_entries{}, atlas_ns{}, extraction_ns{}, validation_ns{};
};
struct resident_merger_auto_all_report {
  merger_stats before{}, status{};
  object_handle sources[4]{};
  automatic_clade_options operation{};
  uint64_t start{}, count{}, reserved_bytes{}, total_ns{}, caller_report_bytes{};
  bool attempted{}, completed{}, cancelled{};
  errc problem{errc::none}; uint64_t problem_offset{};
  resident_auto_clade_row rows[4]{};
  // Direct sources: no DP/sampling/views. Whole job.source is the original
  // TREE handle; proper job.source is invalid for its private extracted graph.
  // rows[].tree/sources[] always retain the actual public origin handles.
  resident_collect_phase_report phase{};
  sampling_spr_batch_metrics baseline_score_batch{};
  working_fitch_metrics baseline_score[4]{};
  sampling_job_status baseline_score_status[4]{};
  sampling_spr_batch_metrics baseline_batch{};
  // CURRENT of distinct ACTUAL selected source budgets (private proper graphs
  // or borrowed whole trees), not all held TREE LIMITs; packed native rank
  // admission may use only eligible rows. MAIN-backed whole sources can include
  // other live descriptor charges in that same budget at each observation.
  uint64_t baseline_source_current_bytes{}, baseline_controller_current_bytes{};
  uint64_t baseline_added{}, alternatives_added{}, alternatives_added_per_row[4]{};
  uint64_t whole_baselines_added{}, fragment_baselines_added{}, whole_alternatives_added{}, fragment_alternatives_added{};
  uint64_t replay_batches_attempted{}, replay_batches_verified{}, replay_batches_completed{};
  resident_feedback_assignment baseline[4]{};
  resident_collect_rank_report last{};
  merge_metrics merge{}; // ONE cumulative retained-owner history.
  // Post-retirement histories, once per owner. Extraction LIMITs are reserved
  // conservatively for all rows, but whole rows acquire no extraction payload.
  resident_spr_budget controller{}, extracted[4]{}, working[4]{}, assigned[4]{};
  resident_all_novelty_report novelty{};
};
inline constexpr uint64_t weighted_move_capacity=50;
enum class weighted_cost_policy : uint8_t { explicit_coefficients = 0, reference_nodes = 1 };
struct weighted_collect_options {
  int32_t parsimony_coefficient{1}, novelty_coefficient{};
  int64_t delta_ceiling{}; // Inclusive; ignored only when all_scored is true.
  bool all_scored{};
  uint64_t max_moves{1}, query_bytes{uint64_t{128} << 20}; // Weighted K1..50; default1.
  // 1 preserves the serial scan. 2..64 use ONE auxiliary lane group, with
  // workspace working_bytes/score_bytes LIMITs per lane, reused across rows
  // and radii. Coordinator queries and ordered imports remain serial.
  uint64_t scan_lanes{1};
  // 1 keeps serial selected replay and ignores the two extra LIMITs.
  // At every B, NC0 costs use native scored recipes without evaluation Fitch.
  // 2..4 supports weighted evaluation/selected imports or strict automatic ALL
  // materialization at COUNT1..4. One bank packs weighted row-major candidates;
  // ALL retains profitable-ordinal/row order. B1 keeps its existing order.
  // All rows finish weighted cost evaluation before selected adds.
  // Fresh private WORK/OUTPUT lanes use the existing pool. Within each row,
  // queries/costs retain recipe order; selected packets retain ordinal/row
  // order after every row's cost decisions finish, without retaining K outputs.
  // ALL imports a wave in ordinal/row order only after generation/verification
  // of the whole wave; a later add failure retains its real prefix. Both caps must be
  // positive. The aggregate plan reserves lanes*(WORK+OUTPUT), without sharing
  // either owner with MAIN, QUERY, a sibling lane or a source generation.
  uint64_t evaluation_lanes{1}, evaluation_work_bytes{}, evaluation_output_bytes{};
  // Explicit coefficients retain signed PC*delta+NC*novel_partitions and cost<0.
  // Reference nodes requires PC/NC>=0, all_scored=false and raw delta ceiling
  // NC?0:-1. It uses PC*delta-NC*novel_nodes and admits cost<=0. On the checked
  // uniquely named branching TREE family, novel_partitions equals reference
  // novel_nodes: membership is the child-clade partition, not genome identity
  // or merely the union of descendants. Negative counters still mean cost<0.
  weighted_cost_policy cost_policy{weighted_cost_policy::explicit_coefficients};
};
struct resident_weighted_recipe {
  radius_spr_rank move{};
  int64_t parsimony_delta{}, cost{};
  uint64_t novel_partitions{};
};
struct resident_weighted_term {
  bool attempted{}, complete{}, negative{};
  int64_t parsimony_delta{}, cost{};
  merge_partition_novelty_report query{};
};
struct resident_native_cost_last {
  // One actual NC0 cost call on an already scored immutable-source recipe.
  // Captured bounds/baseline survive later empty stages; no Fitch/query work.
  uint64_t row{}, source_id{}, stage{}, generation{}, rank{}, native_pairs{};
  uint64_t baseline_score{}, baseline_ua_score{};
  radius_spr_rank recipe{};
  resident_weighted_term term{};
  errc problem{errc::none}; uint64_t problem_offset{};
};
struct resident_parallel_budget_totals {
  uint64_t owners{}, limit_bytes{}, current_bytes{};
  // SUM distinct owner peaks is a conservative envelope, not observed RSS.
  uint64_t peak_upper_bound_bytes{}, scratch_peak_upper_bound_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{};
};
struct resident_parallel_scan_report {
  uint64_t lanes{}, lane_reserved_bytes{}, attempted_scans{}, completed_scans{};
  uint64_t initialized_lanes{}, submitted{}, succeeded{}, failed{}, cancelled{};
  uint64_t pairs{}, scored_pairs{}, query_count{};
  uint64_t initialize_ns{}, enumeration_ns{}, score_ns{}, total_ns{};
  uint64_t last_row{}, last_stage{}, last_generation{};
  // ONE actual LAST native call, not another SUM. No source/WORK pointers.
  radius_spr_parallel_report last{};
  sampling_spr_batch_metrics last_batch{};
  // Persistent request-local budget group, counted once after all auxiliary
  // WORK borrowers retire. Source/MERGE/CTRL/MAIN/ASSIGNED are excluded here.
  resident_parallel_budget_totals working{}, scoring{};
};
struct resident_parallel_verification_report {
  uint64_t lanes{}, lane_reserved_bytes{}, attempted{}, completed{}, total_ns{};
  uint64_t last_row{}, last_generation{};
  sampling_fitch_verification_metrics last{};
  // At G1, the reusable private scratch group. At G>1 these are overlapping
  // V-prefix LIMITs; sole physical history lives in generation.scoring.
  resident_parallel_budget_totals scoring{};
};
struct resident_parallel_generation_report {
  uint64_t lanes{}, shared_lanes{}, lane_reserved_bytes{}, attempted{}, completed{}, total_ns{};
  uint64_t last_row{}, last_generation{};
  sampling_fitch_generation_metrics last{};
  // Sole shared G/V scratch history when G>1; V's history stays zero.
  resident_parallel_budget_totals scoring{};
};
struct resident_evaluation_lane_report {
  bool initialized{};
  // Actual source and logical rank within the physical wave, never pool IDs.
  // Captured journal bound stays valid after later-stage scans reset. The
  // provenance stays pointer-free, with no new runtime owners.
  uint64_t row{}, source_id{}, generation{}, rank{}, native_pairs{};
  // Selected packets only: actual row bound captured before later stages can
  // reset selection. Zero for evaluation and strict-ALL materialization.
  uint64_t selected_count{};
  // Native candidate_index is the scan journal index, never the worker slot.
  resident_collect_rank_job_report replay{};
  spr_metrics working{};
  resident_weighted_term term{};
  // Import packets only. Preparation reuses this lane's retired WORK budget;
  // these pointer-free native facts stay separate from Fitch and ADD status.
  merge_preparation_status preparation_status{merge_preparation_status::pending};
  merge_preparation_report preparation{};
  merge_prepared_add_report prepared_add{};
  merge_prepared_fragment_report prepared_fragment{};
};
struct resident_parallel_evaluation_report {
  // completed follows ordered query/cost for weighted evaluation, or ordered
  // imports for automatic ALL. verified is the full generation/rollback barrier.
  uint64_t lanes{}, lane_reserved_bytes{}, attempted{}, verified{}, completed{};
  uint64_t initialized_lanes{}, submitted{}, succeeded{}, failed{}, cancelled{};
  // Automatic ALL reuses these materialization/owner facts with queries and
  // evaluated zero and every lane term unattempted; no weighted recipes arise.
  uint64_t generated{}, queries{}, evaluated{}, total_ns{};
  // Original logical source-row id, unchanged by refresh; generation is
  // separate, and the refreshed sample id remains in last_refresh.rows[].
  // Scalars follow the LAST observed lane; each lane carries its own source.
  uint64_t last_source_id{}, last_stage{}, last_generation{}, last_count{}, last_row{};
  // One actual LAST joined batch and its lane observations. These are not
  // source rows. Successful siblings of a failed wave remain destroy-only.
  sampling_spr_batch_metrics last_batch{};
  // Actual import-packet structural preparations after generation/rollback.
  // WORK/OUTPUT histories below still count each physical budget only once.
  uint64_t preparation_attempted{}, preparation_completed{}, preparation_submitted{}, preparation_succeeded{};
  uint64_t preparation_failed{}, preparation_cancelled{}, preparation_ns{};
  merge_preparation_batch_metrics last_preparation_batch{};
  resident_evaluation_lane_report last[4]{};
  // One history per persistent private budget, after all wave owners retire.
  resident_parallel_budget_totals working{}, assigned{};
};
struct resident_merger_auto_best_report {
  // Same selection/baseline/strict native scan/lifecycle/cumulative MERGE facts.
  // In weighted mode common.last/replay_batches_* describe SELECTED imports; native
  // strict ranked_moves are not weighted eligibility counts. phase.publication
  // is LAST actual assignment (possibly evaluation when nothing is selected).
  // MAIN histories include B1 evaluation/replay and serial scans. Auxiliary
  // parallel scans have separate retired histories below.
  resident_merger_auto_all_report common{};
  weighted_collect_options operation{};
  bool evaluation_complete{}, captured{};
  // For weighted evaluation at lanes>1 these count actual wave calls. evaluation_last keeps
  // the original source row/LAST recipe; its batch stays zero and the physical
  // batch/lanes are reported only in evaluation_waves below.
  uint64_t partition_prefix{}, evaluation_batches_attempted{}, evaluation_batches_verified{}, evaluation_batches_completed{};
  // evaluated/negative count completed cost decisions, including prefixes on
  // failure. verified counts fresh ALL-row TOTAL+UA before later query/cost.
  uint64_t evaluated[4]{}, negative[4]{}, selected_count[4]{}, queries{}, evaluation_ns{}, import_ns{};
  // Weighted NC0: SUM actual cost calls/completions over the factory, plus
  // their separate LAST. Evaluation Fitch/batch/query facts remain unentered.
  uint64_t native_cost_attempted{}, native_cost_completed{};
  resident_native_cost_last native_cost_last{};
  // Automatic weighted_best CURRENT rounds only: before generation/query, retain raw-score
  // top K (node coefficient0) or3K (nonzero). Native ties use src/dst/pair index.
  // The existing private pair-cap rank journal holds these recipes. Direct
  // assigned-TREE best/radii APIs remain exhaustive and leave these facts zero.
  bool shortlist_applied{};
  uint64_t shortlist_limit{}, eligible_candidates[4]{}, shortlisted_candidates[4]{};
  // Prefix selection is not consumable until evaluation_complete. Stable order
  // is (cost,src,dst,candidate_index), retaining duplicate directed occurrences.
  // Bounded caller metadata: 14,400B total, 13,248B above the former K4 table
  // per containing report copy. K does not multiply runtime owners or LIMITs.
  resident_weighted_recipe selected[4][weighted_move_capacity]{};
  resident_collect_rank_report evaluation_last{};
  resident_weighted_term cost_last[4]{}; // LAST terms per row in the entered batch/wave.
  resident_spr_budget query[4]{}; // Retired QUERY histories; zero at node coefficient0.
  resident_parallel_scan_report parallel{}; // All zero when scan_lanes1.
  resident_parallel_verification_report verification{}; // All zero at default1.
  resident_parallel_generation_report generation{}; // All zero at G1.
  // ALL uses this side report for materialization only. Its weighted counters
  // above stay zero; common replay_batches count waves, and common.last.rank
  // remains the logical replay ordinal with batch zero (physical batch here).
  resident_parallel_evaluation_report evaluation_waves{}; // All zero at B1.
  // Weighted SELECTED packets, after complete evaluation. Separate bounded
  // observations share the same physical bank: lane_reserved_bytes and both
  // budget histories here stay zero. evaluation_waves owns that history once
  // across both phases. No source/artifact pointers or K-sized output storage.
  resident_parallel_evaluation_report selected_waves{};
};
namespace weighted_collect_detail {
// Actual compiled cost leaf used by the producer. No allocation. Unsigned
// subtraction precedes checked int64 delta/products/sum; output refs stay
// unchanged on overflow. Each delta/product/sum must fit int64 (terms that
// overflow are rejected even if their mathematical sum could cancel).
// Synthetic costs are not graph-scoring evidence.
bool cost(uint64_t baseline, uint64_t candidate, uint64_t novel,
          int32_t parsimony_coefficient, int32_t novelty_coefficient,
          int64_t& delta, int64_t& combined, error&) noexcept;
}
struct weighted_radius_options {
  weighted_collect_options scoring{};
  uint64_t max_stages{1}; // Caller-advertised cumulative history bound, 1..64.
  bool refresh_whole{};
  // After a completed stage with a qualifying native candidate before cost /
  // novelty filtering and another OLD-bound radius/stage; refresh ALL next-active
  // whole rows from ONE shared snapshot. Proper rows stay fixed.
  // Sampling id=start+refresh_generation*COUNT+original_row; first generation1.
  uint64_t refresh_seed{}, refresh_source_bytes{uint64_t{128} << 20};
};
struct resident_retired_work_totals {
  // SUM retired MAIN working generations, not simultaneously live geometry.
  uint64_t generations{}, attempted{}, accepted{}, rejected{}, trial_started{}, trial_committed{}, trial_rolled_back{};
  uint64_t node_slots{}, edge_slots{};
};
struct resident_radius_refresh_row {
  bool active{}, temporary_initialized{}, assigned{}, initialized{}, controlled{};
  sampling_job_status sample_status{sampling_job_status::pending};
  errc problem{errc::none}; uint64_t problem_offset{}, id{}, generation{};
  uint64_t old_depth{}, new_depth{}, old_bound{}, new_bound{}, nodes{}, edges{}, mutations{}, score{}, ua_score{};
  uint64_t temporary_initialize_ns{}, initialize_ns{};
  sampling_metrics sampling{}; sampling_validation_metrics sample_validation{};
  compact_snapshot_metrics compact{}; fitch_metrics reassignment{}; fitch_validation_metrics validation{};
  spr_metrics retired_working{}, temporary_working{}; // LAST refresh only, never SUM.
};
struct resident_radius_refresh_report {
  bool attempted{}, complete{}, cancelled{};
  errc problem{errc::none}; uint64_t problem_offset{}, trigger_stage{}, next_radius{}, generation{}, count{}, total_ns{};
  resident_feedback_snapshot snapshot{};
  minimum_mutation_report preparation{};
  sampling_batch_metrics sampling{};
  sampling_spr_batch_metrics assignment{}, control{};
  uint64_t sampling_source_current_bytes{}, sampling_controller_current_bytes{};
  uint64_t assignment_source_current_bytes{}, assignment_controller_current_bytes{};
  uint64_t control_source_current_bytes{}, control_controller_current_bytes{};
  resident_radius_refresh_row rows[4]{};
  // Weight mode only; the integer preparation above remains unattempted.
  minimum_edge_weight_report weight_preparation{};
  rf_sampling_report rf_preparation{}; // Exact objective, RF modes only.
};
struct resident_weighted_radius_trace {
  uint64_t index{}, radius{}, active_count{};
  bool active[4]{}, attempted{}, completed{}, cancelled{};
  errc problem{errc::none}; uint64_t problem_offset{};
  uint64_t partition_prefix{}, baseline_added{}, alternatives_added{}, public_add_attempts{};
  uint64_t pairs{}, scored_pairs{}, scan_queries{}, novelty_queries{}, evaluated{}, negative{}, selected{};
  uint64_t evaluation_batches{}, import_batches{}, total_ns{}; // Actual attempted batches.
  uint64_t initial_node_slots[4]{}, final_node_slots[4]{};
  uint64_t source_generation[4]{};
};
struct resident_merger_auto_radii_report {
  // Selection/extraction execute ONCE. Direct baseline controls rerun only for
  // refreshed rows (the copied batch is LAST actual control, not a SUM). Search,
  // baseline/import/evaluation records are LAST entered radius only. LAST's
  // owner budgets and cumulative MERGE describe the WHOLE
  // ladder once; total/factory timers include all radii, not LAST alone.
  // last.common.operation.radius stays the initial2; phase.radius is LAST
  // entered radius. Depth0 rows have no radius work or baseline occurrences.
  // Native automatic ALL uses last.common for actual ordinal/import records;
  // weighted recipe/evaluation fields remain zero. Parallel/G/V metrics still
  // describe the same existing owners.
  resident_merger_auto_best_report last{};
  weighted_radius_options operation{};
  uint64_t depth[4]{}, radius_bound[4]{}, completed_per_row[4]{};
  bool row_complete[4]{}, completed{}, cancelled{}, stage_limit_reached{}, radius_bound_reached{};
  uint64_t attempted_stages{}, completed_stages{}, baseline_added{}, alternatives_added{}, public_add_attempts{}, total_ns{};
  resident_weighted_radius_trace stages[64]{};
  uint64_t refresh_attempts{}, refresh_completed{}, source_generation[4]{};
  uint64_t working_initializations[4]{}, temporary_initializations[4]{};
  bool private_whole_source[4]{}, working_ready[4]{};
  // Refreshed last working metrics describe LAST MAIN generation (retained if
  // refresh fails after retirement); working_ready observes binding readiness
  // before final cleanup, not a surviving owner. retired_work sums prior MAIN
  // generations. Persistent budgets retain WHOLE history. Existing
  // last.common.extracted is the same selected-SOURCE budget: proper extraction
  // or refreshed whole Fitch TREE (private_whole_source), counted ONCE.
  resident_retired_work_totals retired_work[4]{};
  resident_radius_refresh_report last_refresh{};
  resident_spr_budget refresh_source{}; // ONE shared snapshot owner, retired; zero if disabled.
};
// Real CURRENT snapshot/minimum/sample/fresh-Fitch preparation. Generation0
// builds initial TREEs; positive generations are radius refreshes. Original
// logical row indices are retained. No registry objects publish.
struct resident_current_tree_report {
  bool attempted{}, complete{}, cancelled{};
  errc problem{errc::none}; uint64_t problem_offset{}, count{}, total_ns{};
  resident_feedback_snapshot snapshot{};
  minimum_mutation_report preparation{};
  sampling_batch_metrics sampling{};
  sampling_spr_batch_metrics assignment{};
  uint64_t sampling_source_current_bytes{}, sampling_controller_current_bytes{};
  uint64_t assignment_source_current_bytes{}, assignment_controller_current_bytes{};
  resident_radius_refresh_row rows[4]{};
  minimum_edge_weight_report weight_preparation{}; // Strict DP, weight mode only.
  rf_sampling_report rf_preparation{}; // Exact self-reference RF, RF modes only.
};
enum class automatic_move_policy : uint8_t {
  weighted_best = 0, all_profitable = 1, exhaustive_weighted = 2, reference_weighted_best = 3,
  automatic_default = 4, productive_endpoint = 5
};
struct automatic_round_options {
  automatic_clade_options selection{};
  weighted_radius_options radii{};
  uint64_t sample_seed{}, max_iterations{1}, patience{1};
  // Additional real LIMITs: ONE original snapshot and COUNT initial TREEs,
  // separate from selected extraction and optional inner refresh SOURCE.
  uint64_t source_bytes{uint64_t{128} << 20}, initial_tree_bytes{uint64_t{128} << 20};
  // Applies to original CURRENT TREEs, conditional whole refresh and fresh
  // drift retries in this call. Objective-only DP probes remain count-free.
  minimum_sampling_policy sampling_policy{minimum_sampling_policy::local_edges};
  // Source selection in original CURRENT and conditional whole refresh.
  // all_local/all_uniform permit worse stored-record trees and observe the
  // minimum ORIGINAL freshly assigned whole-tree score across COUNT, including
  // UA, after iteration success. Neither rawDP nor proper/refresh scores replace
  // it. Both require local_edges and no drift; all_uniform prepares one optional
  // exact64 ALL-completion table. minimum_records retains its original rawDP
  // objective, including the configured UA policy.
  // minimum_edge_weight selects local/counted weight tolerance ties with one
  // dedicated plan and disabled drift. For COUNT1..4, observe the minimum
  // actual ORIGINAL whole-sample edge sum across rows; exact ties use the first
  // logical sample ID. This larch3 batch extension applies reference relative
  // patience to that minimum, not the strict preparation minimum or a proper
  // extraction/inner refresh/fresh Fitch score.
  // minimum_rf_sum/maximum_rf_sum use one exact signed RF plan and disabled
  // drift. COUNT1..4 observe the matching min/max ORIGINAL natural RF sum,
  // with first logical ID on exact ties. Only patience converts to double;
  // exact preparation, raw records and fresh Fitch stay distinct.
  tree_sampling_domain sampling_domain{tree_sampling_domain::minimum_records};
  // Applies to record-domain original/refresh/drift SAMPLING. Drift escape
  // entry/post probes retain their full-UA parsimony objective.
  mutation_record_root_policy root_policy{mutation_record_root_policy::include_ua};
  // Native strict ALL replays every profitable directed record in traversal
  // order, with no K truncation. It requires parsimony_coefficient1,
  // novelty_coefficient0, delta_ceiling-1, all_scored=false and max_moves0,
  // disabled positive novelty. Drift uses its independent policy within the
  // supported minimum-record sampling domains.
  // Source sampling objectives, clade selection, radius refresh and resume are
  // independent. Weighted recipe/evaluation observations remain zero in ALL.
  // exhaustive_weighted is the node-penalty all-moves callback: evaluate the
  // complete configured delta domain, then retain cost-negative best K1..50,
  // with no raw K/3K shortlist. It requires nonzero novelty_coefficient and
  // disabled positive ALL novelty. Existing native signed coefficients, stable
  // cost ties, frozen query prefix and ordered replay remain the same.
  // reference_weighted_best uses reference_nodes scoring: inclusive combined
  // cost<=0 with a raw K/3K shortlist and the checked named TREE novelty metric.
  // It preserves larch3's stable ties; full reference trajectory parity is not
  // claimed. Existing weighted_best/exhaustive/ALL policy meanings are unchanged.
  automatic_move_policy move_policy{automatic_move_policy::automatic_default};
  // Owned begin otherwise chooses scan_lanes=workers. Opt-in preserves the
  // caller's configured scan lanes; continuation binds this choice and policy.
  bool explicit_scan_lanes{};
  // Authored scoring provenance for copied policy responses. Existing script
  // policies use nonnegative coefficients and strict delta-1; reference nodes
  // additionally admits raw-neutral moves when NC>0. Native explicit
  // coefficients retain their broader signed domain.
  bool explicit_scoring{};
  // Automatic ordinary whole/K1/NC0 requests use productive endpoints. Actual
  // specialized values retain their legacy meaning regardless of provenance.
  // False inherits workspace.spr_optimizer independently of checkpoint mode.
  // Caps belong to each fresh verified TREE and span all its core phases.
  radius_spr_optimizer_options productive{};
  bool explicit_productive{};
};
// Exact outer observations only: fresh TREEs are new bounded owners. This
// aggregate grants no allowance and is never an optimizer carry registry.
struct sampled_productive_usage {
  uint64_t commits{},strict_improvements{},neutral_commits{},source_visits{},pairs{},publication_work{};
  uint64_t neutral_pulses{},neutral_pairs{},numeric_work{},optimizer_ns{};
  uint64_t grammar_trials{},grammar_commits{},grammar_neutral_commits{};
};
struct resident_productive_loop_report {
  radius_spr_optimizer_options operation{}; // Effective LAST TREE policy.
  radius_spr_optimizer_report rows[4]{}; // LAST entered generation, logical order.
  resident_spr_budget score[64]{}; // One shared sequential-row group, observed once.
  uint64_t score_count{},stages_started{},stages_completed{};
  uint64_t sample_ids[4]{},neutral_seeds[4]{}; // Actual LAST-generation inputs.
  sampled_productive_usage spent{};
  bool attempted{},completed{},cancelled{};
  radius_spr_optimizer_stop stop{radius_spr_optimizer_stop::none}; // LAST row.
};
struct resident_auto_round_trace {
  uint64_t iteration{}, start{}, selection_iteration{};
  bool attempted{}, prepared{}, collector_entered{}, completed{}, cancelled{}, objective_observed{};
  errc problem{errc::none}; uint64_t problem_offset{};
  // Successful ORIGINAL observation: minimum_records uses its rawDP objective;
  // ALL-source domains use the minimum fresh whole-row Fitch score, including
  // UA. Neither uses post-import/proper/refresh values. Zero in weight/RF modes.
  uint64_t observed_pre_iteration_objective{}, best_observed_objective{}, idle_iterations{};
  uint64_t initial_score[4]{}, initial_ua_score[4]{};
  uint64_t initial_sampled_mutations[4]{}; // Actual selected records, before fresh Fitch.
  uint64_t initial_minimum_trees{}, initial_count_payload_bytes{}, initial_count_nodes{}, initial_count_edges{};
  tree_count_scope initial_count_scope{tree_count_scope::none};
  uint64_t initial_all_trees{};
  uint64_t public_add_attempts{}, baseline_added{}, alternatives_added{}, completed_stages{}, refresh_completed{};
  uint64_t reserved_bytes{}, total_ns{}, temporary_allocations{}, temporary_tracked_copy_bytes{};
  // Weight mode only; objective_observed guards the original whole-sample
  // batch minimum and its winning ID. Strict DP lives in weight_preparation.
  double observed_sampled_edge_weight{}, best_sampled_edge_weight{};
  uint64_t observed_weight_sample_id{}; // Winning ORIGINAL row; guarded by objective_observed.
  int64_t observed_sampled_rf_sum{}, best_sampled_rf_sum{};
  uint64_t observed_rf_sample_id{}; // Winning ORIGINAL row, guarded by objective_observed.
};
struct resident_merger_auto_rounds_report {
  automatic_round_options operation{};
  merger_stats before{}, status{};
  uint64_t start{}, count{}, caller_report_bytes{};
  bool attempted{}, completed{}, cancelled{}, objective_observed{}, patience_triggered{}, iteration_limit_reached{};
  errc problem{errc::none}; uint64_t problem_offset{};
  uint64_t attempted_iterations{}, completed_iterations{};
  uint64_t observed_pre_iteration_objective{}, best_observed_objective{}, idle_iterations{};
  uint64_t public_add_attempts{}, baseline_added{}, alternatives_added{}, completed_stages{}, refresh_completed{};
  // MAX simultaneous LIMIT reservation, not iteration SUM. Work sums retired
  // private budgets once; excludes MAIN, retained MERGE and caller records.
  uint64_t reserved_bytes{}, iterations_ns{}, total_ns{}, temporary_allocations{}, temporary_tracked_copy_bytes{};
  resident_auto_round_trace iterations[4]{};
  resident_current_tree_report initial{}; // Actual LAST original preparation, even on failure.
  resident_spr_budget initial_source{}, initial_trees[4]{}; // Retired LAST histories.
  // LAST iteration: collection observations remain unattempted when its
  // initial preparation fails. Shared runtime/budget admission may be observed.
  resident_merger_auto_radii_report last{};
  merge_metrics merge{}; // ONE cumulative retained-owner observation, never SUM.
  // LAST successful original whole-sample observation and best so far in the
  // weight domain. Record-domain integer objectives above remain separate.
  double observed_sampled_edge_weight{}, best_sampled_edge_weight{};
  // Natural signed RF values. Only patience uses the reference double conversion.
  int64_t observed_sampled_rf_sum{}, best_sampled_rf_sum{};
  resident_productive_loop_report productive{};
};
// One total pair budget; independent native-valid regrafts (including binary
// siblings) from one frozen CURRENT tree include ties/worse/duplicates, before
// baseline LAST.
struct random_materialization_options {
  uint64_t lanes{1}, work_bytes{}, output_bytes{}; // B1 ignores these caps.
};
struct random_round_options {
  uint64_t sample_seed{1979}, move_seed{2718}, max_iterations{1}, patience{1};
  uint64_t max_alternatives{10}, total_attempts{100};
  uint64_t source_bytes{uint64_t{128} << 20}, tree_bytes{uint64_t{128} << 20};
  minimum_sampling_policy sampling_policy{minimum_sampling_policy::local_edges};
  tree_sampling_domain sampling_domain{tree_sampling_domain::minimum_records};
  mutation_record_root_policy root_policy{mutation_record_root_policy::include_ua};
  random_materialization_options materialization{};
};
struct resident_random_proposal {
  uint64_t attempt{}, src{}, dst{}, initial_rng_state{}, final_rng_state{}, rng_draws{};
  scored_spr_status status{scored_spr_status::pending};
  errc problem{errc::none}; uint64_t problem_offset{};
};
struct resident_random_alternative_report {
  uint64_t id{}, ordinal{}, attempt{}, src{}, dst{}, score{}, ua_score{}, add_ns{};
  bool generated{}, add_attempted{}, added{};
  scored_spr_status status{scored_spr_status::pending};
  errc problem{errc::none}; uint64_t problem_offset{};
  scored_spr_metrics metrics{};
};
struct resident_random_materialization_lane {
  resident_random_proposal proposal{}; // Native ID is this physical attempt.
  bool observed{}, generated{}, add_attempted{}, added{};
  uint64_t id{spr_no_id}, ordinal{spr_no_id}; // Public IDs only after observation.
  uint64_t score{}, ua_score{}, source_score{}, nodes{}, edges{}, mutations{};
  merge_preparation_status preparation_status{merge_preparation_status::pending};
  merge_preparation_report preparation{};
  merge_prepared_add_report prepared_add{};
};
struct resident_random_materialization_report {
  uint64_t lanes{}, lane_reserved_bytes{}, attempted{}, completed{};
  uint64_t physical_pairs{}, physical_rng_draws{}, initial_rng_state{}, final_rng_state{};
  uint64_t generated{}, exhausted{}, failed{}, cancelled{};
  uint64_t preparation_attempted{}, preparation_submitted{}, preparation_succeeded{}, preparation_failed{}, preparation_cancelled{};
  uint64_t last_count{}, total_ns{};
  scored_spr_batch_metrics last_generation_batch{};
  merge_preparation_batch_metrics last_preparation_batch{};
  // A cancelled/failed coordinator draw after the last complete raw pair.
  // It has no native task/public ALT ID; logical observation may stop earlier.
  resident_random_proposal pending_proposal{};
  resident_random_materialization_lane last[4]{};
  resident_parallel_budget_totals working{}, assigned{}; // One retired B bank.
};
struct resident_random_iteration_report {
  bool attempted{}, prepared{}, completed{}, cancelled{}, source_too_small{};
  bool alternative_limit_reached{}, attempt_limit_reached{};
  errc problem{errc::none}; uint64_t problem_offset{};
  uint64_t sample_id{}, attempted_pairs{}, rejected_pairs{}, generated{}, alternatives_added{}, baseline_added{};
  uint64_t public_add_attempts{}, better{}, ties{}, worse{}, initial_rng_state{}, final_rng_state{}, rng_draws{};
  uint64_t reserved_bytes{}, total_ns{};
  resident_current_tree_report initial{};
  resident_random_proposal last_proposal{};
  resident_random_alternative_report alternatives[10]{};
  resident_feedback_assignment baseline{};
  resident_spr_budget source{}, tree{}, working{}, assigned{}, controller{};
  resident_parallel_verification_report verification{};
  resident_parallel_generation_report generation{};
  resident_random_materialization_report materialization_waves{};
};
struct resident_random_round_trace {
  uint64_t iteration{}, sample_id{}, attempted_pairs{}, rejected_pairs{}, generated{}, alternatives_added{}, baseline_added{};
  uint64_t public_add_attempts{}, better{}, ties{}, worse{}, initial_rng_state{}, final_rng_state{}, rng_draws{};
  bool attempted{}, prepared{}, completed{}, cancelled{}, objective_observed{};
  errc problem{errc::none}; uint64_t problem_offset{};
  uint64_t initial_sampled_mutations{}, initial_score{}, initial_ua_score{};
  uint64_t observed_pre_iteration_objective{}, best_observed_objective{}, idle_iterations{}, total_ns{};
  double observed_sampled_edge_weight{}, best_sampled_edge_weight{};
  int64_t observed_sampled_rf_sum{}, best_sampled_rf_sum{};
};
struct resident_merger_random_rounds_report {
  random_round_options operation{};
  merger_stats before{}, status{};
  uint64_t start{}, count{1}, caller_report_bytes{}, reserved_bytes{}, total_ns{};
  bool admitted{}, attempted{}, completed{}, cancelled{}, objective_observed{};
  bool patience_triggered{}, iteration_limit_reached{};
  errc problem{errc::none}; uint64_t problem_offset{};
  uint64_t attempted_iterations{}, completed_iterations{}, attempted_pairs{}, rejected_pairs{}, generated{};
  uint64_t alternatives_added{}, baseline_added{}, public_add_attempts{}, initial_rng_state{}, final_rng_state{}, rng_draws{};
  uint64_t observed_pre_iteration_objective{}, best_observed_objective{}, idle_iterations{};
  double observed_sampled_edge_weight{}, best_sampled_edge_weight{};
  int64_t observed_sampled_rf_sum{}, best_sampled_rf_sum{};
  resident_random_round_trace iterations[4]{};
  resident_random_iteration_report last{}; // LAST factory, no borrowed pointers.
  merge_metrics merge{}; // ONE cumulative retained-owner observation.
};
struct random_run_options {
  // This call's actual cap1..4, including owned begin(default1). Only cursor
  // calls allow patience0(disabled) or a positive limit greater than4.
  random_round_options rounds{.patience=0};
  uint64_t total_iterations{10};
};
struct random_run_progress {
  bool initialized{}, terminal{}, failed{}, objective_observed{};
  bool patience_triggered{}, iteration_limit_reached{};
  uint64_t next_iteration{}, attempted_iterations{}, completed_iterations{}, mutation_revision{};
  uint64_t attempted_pairs{}, rejected_pairs{}, generated{}, alternatives_added{}, baseline_added{}, public_add_attempts{};
  // On terminal cumulative-draw overflow, MAX marks the unrepresentable SUM;
  // the failed chunk retains its exact local draws and final RNG state.
  uint64_t initial_rng_state{}, final_rng_state{}, rng_draws{};
  uint64_t observed_pre_iteration_objective{}, best_observed_objective{}, idle_iterations{};
  double observed_sampled_edge_weight{}, best_sampled_edge_weight{};
  int64_t observed_sampled_rf_sum{}, best_sampled_rf_sum{};
};
struct random_run_state {
  merger_handle merger{}; // Identity only; no owner lifetime extension.
  random_run_options operation{};
  uint64_t start{};
  random_run_progress progress{};
};
struct resident_merger_random_chunk_report {
  random_run_options operation{};
  uint64_t start{}, first_iteration{}, caller_report_bytes{};
  random_run_progress before{}, after{};
  bool admitted{}, completed{}, cancelled{}, chunk_limit_reached{}, run_completed{}, resumed_previous{};
  errc problem{errc::none}; uint64_t problem_offset{};
  // Counts are this chunk's work. Trace indices are local; iteration/sample
  // IDs are GLOBAL. LAST owners have all retired. The one-shot response writer
  // retains its separate bounded profile and does not consume this report.
  resident_merger_random_rounds_report work{};
};
struct resident_merger_random_status_report {
  merger_handle handle{};
  merger_stats status{};
  random_run_state state{};
  bool initialized{}, stale{}, ready{}, usable{};
  uint64_t current_revision{}, caller_report_bytes{};
};
enum class fanout_radius_policy : uint8_t { fixed, endpoint_depth };
enum class automatic_drift_mode : uint8_t { walk_fanout = 0, walk_only = 1 };
// Final-only producers retain aggregate/LAST observations and a dynamic step
// journal. Checkpoint producers retain their separate four-level report bound.
inline constexpr uint64_t final_walk_step_capacity = 64;
// B1 retains serial scanning/replay. COUNT1..4/B2..4 uses one explicit bank
// for coordinator WALK, endpoint SCAN, then selected assignment/preparation.
// OUTPUT serves as SCORE during WALK/SCAN and is empty before assignment reuse.
// B2..4 WALK uses commits-only MAIN history: original IDs/addresses stay fixed,
// but new graft coordinates are actual replay IDs, not B1 trial tombstones.
// WALK/endpoint scoring reclaims successful private trial tails and reuses
// temporary graft IDs. Failed begins can retain their real unpublished tail.
// Selected assignment/preparation and B1/native defaults retain their history.
struct fanout_materialization_options {
  uint64_t lanes{1}, work_bytes{}, output_bytes{};
  // Zero retains the complete diagnostic journal. Positive P reuses this
  // many candidate entries for uniform WALK and strict ranked endpoint SCAN.
  // Both opt-ins below require B2..4; weighted WALK accepts only P0.
  // Affected-ancestor WALK reserves (initial live nodes + max_steps) * active
  // sites mask bytes in bank OUTPUT/SCORE before its first cache fill. This
  // incremental policy can need more initial capacity; failure has no fallback.
  uint64_t packet_pairs{};
  radius_spr_source_policy source_policy{radius_spr_source_policy::all_nodes};
};
struct automatic_drift_options {
  bool enabled{}, every_step{};
  uint64_t sample_seed{}, objective_source_bytes{uint64_t{128} << 20};
  radius_spr_walk_options walk{}; // Final steps1..64; every_step checkpoints1..4.
  radius_spr_collect_options fanout{}; // Strict ranked only, K1..50; inactive in walk_only.
  fanout_materialization_options materialization{}; // B2..4: COUNT1..4, final or checkpoints.
  uint64_t max_attempts{1}; // Fresh CURRENT batches per patience trigger, 1..4; ignored disabled.
  fanout_radius_policy fanout_radius{fanout_radius_policy::fixed}; // Ignored disabled.
  // Walk-only verifies and discards its private baseline, then imports only
  // accepted endpoints/checkpoints. Fanout settings are inactive in that mode.
  automatic_drift_mode mode{automatic_drift_mode::walk_fanout};
};
struct resident_current_objective_report {
  bool attempted{}, completed{}, cancelled{};
  errc problem{errc::none}; uint64_t problem_offset{}, reserved_bytes{}, total_ns{};
  resident_feedback_snapshot snapshot{};
  minimum_mutation_report preparation{}; // Raw CURRENT DP, no sampling/Fitch.
  resident_spr_budget source{}, controller{}; // Retired owners, once each.
};
// One endpoint SCAN phase and its actual physical LAST. Native geometry describes original MAIN;
// these four range observations describe fresh dense SOURCE owners. The bank
// WORK/OUTPUT histories live only in materialization_waves across all phases.
struct resident_fanout_scan_lane_report {
  uint64_t begin{}, end{}, initialize_ns{}, allocation_delta{}, copy_delta{};
  bool initialized{};
  sampling_job_status status{sampling_job_status::pending};
  errc problem{errc::none}; uint64_t problem_offset{};
  radius_spr_report scan{};
};
struct resident_fanout_scan_report {
  bool attempted{}; uint64_t source_id{};
  radius_spr_parallel_report native{};
  sampling_spr_batch_metrics batch{};
  resident_fanout_scan_lane_report lanes[4]{};
  // One bank scans rows sequentially. batch/native/lanes are the actual LAST;
  // total_batch is the phase SUM with peak workers/reservation, never an owner.
  uint64_t count{}, attempted_scans{}, completed_scans{}, last_row{};
  sampling_spr_batch_metrics total_batch{};
  radius_spr_ranked_packet_report packets{}; // Actual LAST scan's packet.
  // Positive-P only: late compact endpoint bridges, once per row. Costs are
  // ASSIGNED allocation/copy SUMs; remap is the largest one-row scratch bound.
  struct source_metrics {
    uint64_t attempted{},completed{},total_ns{},allocations{},copy_bytes{},remap_bytes{};
  } source_preparation{};
};
// Logical FIRST-pass queries and additional physical lookup work. These are
// scalar SUMs, not another lane bank or a retained candidate journal.
struct resident_walk_packet_metrics {
  uint64_t logical_queries{}, scan_packets{}, lookup_attempted{}, lookup_completed{}, lookup_packets{};
  uint64_t lookup_pairs{}, lookup_scored_pairs{}, lookup_queries{}, lookup_ns{}, physical_queries{};
};
// Scalar SUMs across actual retained native calls. Checkpoint segments fork
// independently; these fields never imply a cohort survives a call/join.
struct resident_walk_cache_metrics {
  uint64_t calls{};
  working_fitch_scoring scoring{working_fitch_scoring::full_tree};
  radius_spr_walk_cache_policy policy{radius_spr_walk_cache_policy::rebuild};
  uint64_t build_attempts{},builds{},reuses{},promotion_attempts{},promotions{};
  // Initial preparation geometry/storage are MAX; actual DP work/timers and
  // dirty maintenance below are SUM. No candidate-query work is counted here.
  uint64_t prepared_nodes{},active_sites{},mask_cells{},mask_bytes{},workspace_bytes{};
  uint64_t baseline_node_site_cells{},baseline_edge_site_cells{},prepare_ns{};
  uint64_t dirty_nodes{},node_site_cells{},edge_site_cells{},mask_write_bytes{};
  uint64_t parent_writes{},appended_rows{},reused_rows{},maintenance_ns{};
};
struct resident_walk_cohort_metrics {
  uint64_t forks_attempted{},forks_completed{},fork_ns{};
  uint64_t promotions_attempted{},promotions_completed{},promoted_lanes{},promotion_ns{};
  resident_walk_cache_metrics cache{};
};
struct resident_parallel_walk_row_report {
  bool attempted{}, completed{};
  radius_spr_walk_trajectory_metrics execution{};
  resident_walk_packet_metrics packets{};
  resident_walk_cohort_metrics cohort{};
};
// One coordinator row phase and its actual LAST physical scan. Task SUMs
// belong to execution; no outer COUNT-job task or LAST batch is fabricated.
// Bank WORK/OUTPUT histories remain only in materialization_waves and include
// WALK/SCAN/GEN/PREP once. Logical MAIN history stays in the normal WALK row.
struct resident_parallel_walk_report {
  bool attempted{}, completed{};
  radius_spr_walk_main_history main_history{radius_spr_walk_main_history::all_trials};
  uint64_t source_id{};
  radius_spr_walk_trajectory_metrics execution{};
  radius_spr_parallel_report last_scan{};
  resident_fanout_scan_lane_report lanes[4]{};
  uint64_t count{}, attempted_rows{}, completed_rows{}, last_row{};
  // Lean per-row SUMs only. Physical geometry is copied once above, and stays
  // with its real row if a later row never starts a physical scan.
  resident_parallel_walk_row_report rows[4]{};
  resident_walk_packet_metrics packets{};
  radius_spr_ranked_packet_report last_packets{};
  bool last_lookup{};
  resident_walk_cohort_metrics cohort{};
};
struct resident_parallel_checkpoint_level_report {
  // Native search only: completion does not claim checkpoint ADD succeeded.
  bool attempted{}, completed{};
  uint64_t active_rows{}, attempted_rows{}, completed_rows{};
  radius_spr_walk_trajectory_metrics execution{};
  resident_parallel_walk_row_report rows[4]{};
  resident_walk_packet_metrics packets{};
  resident_walk_cohort_metrics cohort{};
};
struct resident_parallel_checkpoint_report {
  bool attempted{}, completed{};
  radius_spr_walk_main_history main_history{radius_spr_walk_main_history::all_trials};
  uint64_t count{}, attempted_levels{}, completed_levels{};
  radius_spr_walk_trajectory_metrics execution{};
  resident_parallel_checkpoint_level_report level[4]{};
  // ONE real physical LAST. Levels/rows above contain scalar execution SUMs;
  // bank owner histories remain solely in materialization_waves.
  uint64_t last_level{}, last_row{}, source_id{};
  radius_spr_parallel_report last_scan{};
  resident_fanout_scan_lane_report lanes[4]{};
  resident_walk_packet_metrics packets{};
  radius_spr_ranked_packet_report last_packets{};
  bool last_lookup{};
  resident_walk_cohort_metrics cohort{};
};
struct resident_auto_drift_row {
  uint64_t id{};
  sampling_job_status status{sampling_job_status::pending};
  errc problem{errc::none}; uint64_t problem_offset{};
  bool score_known{}, no_eligible{}, budget_blocked{};
  uint64_t initial_score{}, initial_ua_score{}, score{}, ua_score{};
  uint64_t initial_rng_state{}, final_rng_state{}, rng_draws{}, accepted_steps{};
  uint64_t profitable_commits{}, neutral_commits{}, worsening_commits{}, worsening_spent{};
  uint64_t endpoint_added{}, checkpoint_added{}, fanout_ranked{}, fanout_added{};
  sampling_job_status fanout_status{sampling_job_status::pending};
  errc fanout_problem{errc::none}; uint64_t fanout_problem_offset{};
  bool fanout_depth_known{};
  uint64_t fanout_endpoint_depth{}, fanout_effective_radius{};
  uint64_t sample_rng_draws{}, sample_selection_signature{}; // TREE sampling, not move RNG.
  radius_spr_walk_step last{}; // Actual LAST attempted segment step, not scan-best.
};
struct resident_auto_drift_trace {
  uint64_t iteration{}, start{}, count{}, attempt{};
  // walk_completed covers the selected walk/checkpoint call and optional fanout;
  // completed additionally requires its post-CURRENT objective probe.
  bool attempted{}, walk_completed{}, completed{}, entry_observed{}, post_observed{}, escaped{}, resumed{}, cancelled{};
  errc problem{errc::none}; uint64_t problem_offset{};
  uint64_t entry_objective{}, post_objective{}, best_observed_objective{}, idle_before{}, idle_after{};
  // walk_only never imports its verified private baseline; only accepted
  // endpoints/checkpoints contribute public additions and occurrence weights.
  uint64_t public_add_attempts{}, baseline_added{}, endpoint_added{}, checkpoint_added{}, alternatives_added{};
  uint64_t reserved_bytes{}, total_ns{}, temporary_allocations{}, temporary_tracked_copy_bytes{};
  // Actual entry/post snapshot geometry, separate from raw-DP observations.
  uint64_t source_nodes{}, source_edges{}, source_mutations{}, post_nodes{}, post_edges{}, post_mutations{};
  minimum_sampling_policy sampling_policy{minimum_sampling_policy::local_edges}; // Copied outer setting.
  uint64_t minimum_trees{}, count_payload_bytes{}, count_nodes{}, count_edges{}; // Actual preparation work.
  mutation_record_root_policy root_policy{mutation_record_root_policy::include_ua};
  uint64_t sampling_minimum_mutations{}; // Selected-policy DP, separate from full entry/post gates.
};
struct resident_merger_auto_drift_report {
  automatic_drift_options operation{};
  // ONE normal LAST. Scientific counters/work stay normal-only; lifecycle,
  // total_ns/status and cumulative MERGE include the whole orchestrated call.
  resident_merger_auto_rounds_report rounds{};
  uint64_t attempted_drifts{}, completed_drifts{}, escapes{}, resumed_iterations{};
  // Whole-call totals include normal iterations, drift and the objective probe.
  // MAX phase LIMITs; SUM distinct retired owners, never cumulative MERGE.
  uint64_t public_add_attempts{}, reserved_bytes{}, total_ns{}, caller_report_bytes{}, temporary_allocations{}, temporary_tracked_copy_bytes{};
  // LAST attempt at each trigger (not SUM). attempts is the unique scalar work
  // history; whole-call totals sum it once and never sum these copied summaries.
  resident_auto_drift_trace drift[4]{};
  resident_auto_drift_trace attempts[4][4]{};
  uint64_t attempted_per_trigger[4]{}, completed_per_trigger[4]{};
  bool attempt_limit_reached[4]{}; // All configured attempts completed without escape.
  resident_auto_drift_row last[4]{}; // LAST actual drift batch, original logical rows.
  resident_current_objective_report objective{}; // LAST real post-drift probe.
  // ONE actual LAST selected fanout phase; no per-attempt bank/report copies.
  resident_parallel_evaluation_report fanout_materialization_waves{};
  resident_fanout_scan_report fanout_parallel_scan{};
  resident_parallel_walk_report walk_parallel{}; // ONE actual LAST, not per-attempt copies.
  resident_parallel_checkpoint_report checkpoint_parallel{};
};
struct automatic_run_options {
  automatic_round_options rounds{}; // max_iterations is this call's chunk cap1..4.
  // Saved controllers allow patience0 to disable outer stopping/legacy drift
  // triggers while still observing best/idle through TOTAL. One-shot limits/defaults stay put.
  automatic_drift_options drift{};
  // Fixed global window. No TOTAL-sized storage/reservation; checked uint64
  // IDs reserve TOTAL*COUNT*(STAGES+enabled ATTEMPTS) before first work.
  uint64_t total_iterations{4};
};
struct automatic_run_progress {
  bool initialized{}, terminal{}, failed{}, objective_observed{}, pending_resume{};
  bool patience_triggered{}, iteration_limit_reached{};
  uint64_t next_iteration{}, best_observed_objective{}, idle_iterations{}, mutation_revision{};
  uint64_t attempted_iterations{}, completed_iterations{}, public_add_attempts{};
  // Weight-domain LAST actual and best successful original whole samples,
  // guarded by objective_observed. Finite state persists across joined chunks;
  // record-only best_observed_objective remains0 for this domain.
  double observed_sampled_edge_weight{}, best_sampled_edge_weight{};
  int64_t observed_sampled_rf_sum{}, best_sampled_rf_sum{};
  sampled_productive_usage productive{}; // Cumulative observation, no allowance.
};
struct automatic_run_state {
  merger_handle merger{}; // Identity only, never extends any owner lifetime.
  automatic_run_options operation{};
  uint64_t start{}, count{};
  automatic_run_progress progress{};
};
struct resident_merger_auto_chunk_report {
  automatic_run_options operation{};
  uint64_t start{}, count{}, first_iteration{}, caller_report_bytes{};
  automatic_run_progress before{}, after{};
  bool admitted{}, completed{}, cancelled{}, chunk_limit_reached{}, run_completed{}, resumed_previous{};
  errc problem{errc::none}; uint64_t problem_offset{};
  // ONE actual chunk: up to4 locally indexed traces whose iteration fields
  // are GLOBAL. work.rounds.iteration_limit_reached is this call's local cap;
  // after.iteration_limit_reached is the global TOTAL fence. Resumes from a
  // prior call set resumed_previous, not work.resumed_iterations. LAST
  // sources/WORK/runtimes retire before this call returns.
  resident_merger_auto_drift_report work{};
};
struct resident_merger_optimize_status_report {
  merger_handle handle{};
  merger_stats status{};
  automatic_run_state state{}; // Scalar copy; retains no source/runtime owner.
  bool initialized{}, stale{}, ready{}, usable{}; // ready/usable describe MERGE.
  uint64_t current_revision{}, caller_report_bytes{};
};
struct resident_walk_job_report {
  object_handle source{}; // Private frozen generation, never a public handle.
  uint64_t id{}; bool initialized{};
  sampling_job_status status{sampling_job_status::pending}, search_status{sampling_job_status::pending};
  sampling_job_status publication_status{sampling_job_status::pending};
  errc problem{errc::none}; uint64_t problem_offset{};
  radius_spr_walk_report search{};
  spr_metrics working{};
  compact_snapshot_metrics compact{};
  fitch_metrics reassignment{};
  fitch_validation_metrics validation{};
  resident_spr_budget working_budget{}, output_budget{};
  uint64_t prepare_ns{}, search_ns{}, publication_ns{};
  resident_spr_budget scoring_budget{};
};
struct resident_walk_phase_report {
  uint64_t sample_seed{}, move_seed{}, start{}, count{}, radius{}, pair_cap{}, max_steps{}, published{};
  uint64_t reserved_bytes{}, prepare_ns{}, total_ns{}, source_prepare_ns{}, sampling_ns{};
  bool cancelled{};
  minimum_mutation_report preparation{};
  sampling_batch_metrics runtime{}, sampling{};
  sampling_spr_batch_metrics search{}, publication{};
  resident_spr_budget controller{};
  uint64_t native_source_current_bytes{}, native_controller_current_bytes{};
  uint64_t search_source_current_bytes{}, search_controller_current_bytes{};
  uint64_t publication_source_current_bytes{}, publication_controller_current_bytes{};
  resident_minimum_spr_view_report views[4]{};
  resident_walk_job_report jobs[4]{};
  radius_spr_walk_options operation{}; // Copied configuration, never a caller borrow.
  resident_parallel_walk_report parallel_walk{};
};
// One evolving producer on the retained CURRENT generation. Native trajectories
// retain private step prefixes; ONLY all-successful joined endpoints can enter
// the PUBLIC merger, after independent final assignment. Baselines precede work.
struct resident_merger_walk_report {
  merger_stats before{}, status{};
  uint64_t sample_seed{}, move_seed{}, start{}, count{}, radius{}, pair_cap{}, max_steps{};
  uint64_t reserved_bytes{}, total_ns{};
  bool attempted{}, completed{}, cancelled{};
  errc problem{errc::none}; uint64_t problem_offset{};
  resident_feedback_snapshot initial{};
  resident_walk_phase_report phase{};
  sampling_spr_batch_metrics baseline_batch{};
  uint64_t baseline_source_current_bytes{}, baseline_controller_current_bytes{};
  uint64_t baseline_added{}, endpoint_eligible{}, endpoint_added{};
  resident_feedback_assignment baseline[4]{}, endpoint[4]{};
  merge_metrics merge{}; // CUMULATIVE retained owner, not per-call work.
  resident_spr_budget source_budget{}, controller{}, working[4]{}, assigned[4]{};
  radius_spr_walk_options operation{}; // Includes each trajectory's threshold/budget.
};
struct resident_walk_fanout_job_report {
  uint64_t id{};
  sampling_job_status status{sampling_job_status::pending};
  errc problem{errc::none}; uint64_t problem_offset{};
  radius_spr_collect_report search{};
  // Depth starts at the actual real root, excludes UA/tombstones, and is
  // observed only for endpoint_depth. effective_radius is the scan's radius.
  bool depth_known{};
  uint64_t endpoint_depth{}, effective_radius{};
  resident_spr_budget scoring_budget{};
};
struct resident_walk_fanout_report {
  // Strict-profitable only; configured radius is ignored for endpoint_depth.
  radius_spr_collect_options operation{};
  fanout_materialization_options materialization{};
  fanout_radius_policy radius_policy{fanout_radius_policy::fixed};
  bool attempted{}, completed{}, cancelled{};
  // ranked_moves sums published per-row ranks, even if a sibling scan fails;
  // only an all-successful batch may replay them. completed includes ingestion.
  uint64_t total_ns{}, ranked_moves{}, alternatives_added{};
  sampling_spr_batch_metrics search{};
  uint64_t source_current_bytes{}, controller_current_bytes{};
  resident_walk_fanout_job_report jobs[4]{};
  // Copied metadata only: 46*sizeof(resident_collect_rank_report) more than
  // the former K4 table. B1 reuses COUNT WORK/OUTPUT; B2..4 records actual
  // per-rank observations here, with physical batches only in the side report.
  resident_collect_rank_report rank[radius_spr_rank_capacity]{};
  // Logical recipes preserve evolved WORK IDs. Physical dense coordinates are
  // private lane inputs. Histories describe this one bank, not parallel SCAN.
  resident_parallel_evaluation_report materialization_waves{};
  resident_fanout_scan_report parallel_scan{};
  resident_parallel_checkpoint_report checkpoint_walk{};
};
struct resident_merger_walk_fanout_report {
  // ONE lifecycle/source/minimum/baseline/endpoint observation. completed and
  // total_ns cover the WHOLE call; phase.total_ns covers the shared factory.
  // Native search and endpoint assignment fields remain WALK-only. MAIN
  // histories cover serial phases; the opted-in bank's histories cover parallel
  // SCAN and selected assignment/preparation once, separately from MAIN.
  resident_merger_walk_report common{};
  // No second sampling/initialization: scans use those SAME working endpoints.
  resident_walk_fanout_report fanout{};
};
struct resident_walk_checkpoint_job_report {
  uint64_t id{};
  bool active{}, eligible{}, ended{};
  radius_spr_walk_report segment{}; // THIS level only, including private commits on failure.
  sampling_job_status status{sampling_job_status::pending};
  errc problem{errc::none}; uint64_t problem_offset{};
  resident_feedback_assignment checkpoint{};
};
struct resident_walk_checkpoint_level_report {
  uint64_t index{}, active_rows{}, eligible{}, added{}, total_ns{};
  // joined records a drained submitted native scope; successful covers all
  // active row segments. B2..4 has no outer COUNT batch in search. verified
  // describes fresh checkpoint assignment and stays false on an empty level.
  bool attempted{}, joined{}, successful{}, verified{}, completed{};
  sampling_spr_batch_metrics search{}, assignment{};
  uint64_t search_source_current_bytes{}, search_controller_current_bytes{};
  uint64_t assignment_source_current_bytes{}, assignment_controller_current_bytes{};
  resident_walk_checkpoint_job_report jobs[4]{};
};
struct resident_walk_checkpoint_outcome {
  uint64_t id{};
  // initialized is the native continuation binding; stopped is a normal
  // no-eligible/budget-block endpoint, NOT the configured level bound.
  bool initialized{}, stopped{}, score_known{};
  sampling_job_status search_status{sampling_job_status::pending};
  errc problem{errc::none}; uint64_t problem_offset{};
  uint64_t rng_state{}, worsening_spent{}, score{}, ua_score{}, accepted_steps{}, checkpoint_added{};
};
// Every accepted level, not merely each row's final endpoint, contributes one
// occurrence. Earlier PUBLIC levels/baselines survive a later failure. All
// reports are copied values: no continuation owner/source pointers escape.
struct resident_merger_walk_checkpoints_report {
  merger_stats before{}, status{};
  uint64_t sample_seed{}, start{}, count{}, reserved_bytes{}, total_ns{};
  uint64_t attempted_levels{}, completed_levels{}, baseline_added{}, checkpoint_eligible{}, checkpoint_added{};
  bool attempted{}, completed{}, cancelled{};
  errc problem{errc::none}; uint64_t problem_offset{};
  radius_spr_walk_options operation{};
  resident_feedback_snapshot initial{};
  // Shared preparation/views; search/publication and each row's native report
  // are LAST executed observations, not trajectory-wide summed work.
  resident_walk_phase_report phase{};
  sampling_spr_batch_metrics baseline_batch{};
  uint64_t baseline_source_current_bytes{}, baseline_controller_current_bytes{};
  resident_feedback_assignment baseline[4]{};
  resident_walk_checkpoint_level_report level[4]{};
  resident_walk_checkpoint_outcome final[4]{};
  // Physical caller-owned fixed level array, NOT controller charge or RSS.
  uint64_t copied_report_bytes{};
  merge_metrics merge{}; // CUMULATIVE public owner, never a per-level delta.
  resident_spr_budget source_budget{}, controller{}, working[4]{}, assigned[4]{};
};
struct resident_merger_walk_checkpoints_fanout_report {
  // ONE lifecycle and checkpoint walk. completed/status/problem/total and
  // final working/budget histories cover the whole operation; level/final
  // trajectory observations stay WALK-only. No extra final endpoint is added.
  // common.phase.total_ns/cancelled describe the shared factory INCLUDING
  // fanout; its job/search/publication work observations remain checkpoint-only.
  resident_merger_walk_checkpoints_report common{};
  resident_walk_fanout_report fanout{};
};
enum class enrich_preparation_mode : uint8_t {active,full_reference};
enum class enrich_round_mode : uint8_t {policy,retained,eager};
enum class enrich_diversity_mode : uint8_t {policy,enabled,disabled};
struct enrich_target_leaf_band {uint64_t minimum{},maximum{};bool supplied{};};
enum class enrich_global_feedback_mode : uint8_t {policy,off,observe,steer};
enum class enrich_feedback_update_mode : uint8_t {policy,incremental,cold};
enum class enrich_feedback_fallback_mode : uint8_t {policy,refuse,cold};
enum class enrich_feedback_response_mode : uint8_t {policy,off,on};
struct enrich_limit_override {uint64_t value{};bool supplied{};};
struct enrich_feedback_options {
  enrich_global_feedback_mode mode{enrich_global_feedback_mode::policy};
  enrich_feedback_update_mode update{enrich_feedback_update_mode::policy};
  enrich_feedback_fallback_mode fallback{enrich_feedback_fallback_mode::policy};
  enrich_feedback_response_mode response{enrich_feedback_response_mode::policy};
  // Optional whole-parent requests use the same captured feedback controller.
  // A separate leaf ceiling never raises ordinary extraction/search limits.
  enrich_feedback_response_mode parent_context{enrich_feedback_response_mode::policy};
  enrich_limit_override parent_leaves{};
  enrich_limit_override work{},owner_bytes{},role_bytes{},checkpoints{},every_rounds{},total_work{},soft_work{},soft_peak_bytes{};
  enrich_limit_override source_bytes{},session_calls{},session_work{};
};
struct workspace_options {
  storage_backend storage{storage_backend::chain};
  uint32_t workers{1};
  input_limits input{};
  uint64_t max_nodes{100000000}, max_edges{400000000};
  // Aggregate is a conservative reservation, NOT an allocation/RSS charge.
  // The main budget LIMIT is counted once, including load/serial-sample owners;
  // controller/private/merge/future-output limits are additional reservations.
  // Ckit's separately reported parse arena is not a workspace graph budget.
  uint64_t aggregate_bytes{uint64_t{12} << 30};
  uint64_t controller_bytes{uint64_t{128} << 20};
  uint64_t seed_bytes{uint64_t{128} << 20}, working_bytes{uint64_t{128} << 20};
  uint64_t score_bytes{uint64_t{128} << 20}, merge_bytes{uint64_t{2} << 30};
  uint64_t output_bytes{uint64_t{2} << 30};
  // Opt-in prepared inputs: one LIMIT per unique exact source within the call.
  uint64_t merge_preparation_bytes{uint64_t{128} << 20};
  // Explicit shared-donor preparation for prepared subdags only. Zero keeps
  // independent selector preparation; positive reserves one DONOR LIMIT per D.
  uint64_t merge_donor_bytes{};
  uint64_t max_search_nodes{4096}, max_search_leaves{2048}, attempts{1000};
  uint64_t tile_sites{16}, max_active_sites{1000000}, max_node_site_work{1000000000};
  // Token owner outlives workspace operations. Cancellation remains cooperative
  // at existing synchronous scientific/publication boundaries, never mid-kernel.
  ogi::stop_token cancellation{};
  // Assigned-tree projection/verification policy; direct working-tree scores
  // retain their separate leaf_access policy. Point preserves existing callers.
  fitch_genome_access genome_access{fitch_genome_access::point};
  // Assignment emission is independent of genome access. The journal cap is
  // generation-only and may be zero; retained direct scores use no journal.
  fitch_emission emission{fitch_emission::two_pass};
  uint64_t max_journal_entries{1000000};
  // Opt-in exact tile verification for CURRENT preparation and whole refresh.
  // 1 retains the old path; 2..64 reserve one score_bytes LIMIT per lane.
  uint64_t fitch_verify_lanes{1};
  // >1 uses one-pass private journals and requires transition_journal.
  // G/V reuse one score_bytes budget group of max(G,V), after full phase join.
  uint64_t fitch_generate_lanes{1};
  // Ordinary complete radius best/collect/CURRENT scans and inner walks.
  // Native fanout keeps explicit operation.scoring; descent/random stay full.
  working_fitch_scoring radius_scoring{working_fitch_scoring::full_tree};
  // Process-local spr_checkpoint controls; other native jobs take fitch_options.
  bool spr_source_removal_reuse{true},spr_direct_sparse_build{true};
  bool spr_numeric_source_removal{};
  uint64_t spr_numeric_source_records{1000000},spr_numeric_source_bytes{uint64_t{64}<<20},spr_numeric_source_work{1000000000};
  bool spr_productive_optimizer{};
  radius_spr_optimizer_options spr_optimizer{};
  uint64_t spr_region_root{spr_no_id};
  spr_whole_consumer spr_publications{};
  ::ogi_phylo::larch3::grammar_union_trace* grammar_union_trace{};
  // Optional synchronous productive private-commit diagnostics, after joined exact
  // acceptance. No ownership/verification authority, reentry or feedback;
  // context outlives the call. Final owned publication remains separate.
  radius_spr_optimizer_accepted_observer spr_optimizer_accepted{};
  void* spr_optimizer_accepted_context{};
  // One captured synchronous ordinary native-DAG chart policy.
  native_dag_chart_policy native_chart{};
  // chart_enrich-only diagnostic control; MODE0 skips unused outside DP.
  enrich_preparation_mode enrich_outside_preparation{enrich_preparation_mode::active};
  // Optional chart_enrich response artifact; no allocation/I/O without a path.
  uint64_t enrich_response_bytes{uint64_t{64}<<20};
  // Ordinary round diagnostics; POLICY preserves the native caller's choice.
  enrich_round_mode enrich_round_mode_override{enrich_round_mode::policy};
  enrich_diversity_mode enrich_response_diversity{enrich_diversity_mode::policy};
  enrich_target_leaf_band enrich_target_leaves{};
  // Admission only; no effect on direct enrich_round or manual RF commands.
  enrich_feedback_options enrich_global_feedback{};
  enrich_limit_override enrich_neutral_rounds{};
};
// Copied observations of a synchronous named import. input_count is the
// requested owner count; each input preserves reached open/decode metrics.
// Output current is retained storage on success, zero after failed cleanup;
// peaks/native work survive failure. No input or source borrow is retained.
struct resident_text_import_report {
  object_handle source{};
  input_metrics inputs[3]{};
  fasta_newick_metrics fasta{};
  vcf_metrics vcf{};
  uint64_t input_count{},load_number{},total_ns{};
  uint64_t output_limit_bytes{},output_current_bytes{},output_peak_bytes{},output_scratch_peak_bytes{};
  bool attempted{},completed{},published{};
};
// Original compressed/uncompressed UShER MAT plus explicit raw/one-record FASTA
// reference. Input/decode phases remain separately timed; decoded input pages
// are file-backed/capped by input_limits, not hidden in owned-heap metrics.
// Admitted failure preserves inventory/load_count/result and releases all new
// graph/input owners; peaks and attempted prefix work remain observable.
struct resident_usher_import_report {
  input_metrics inputs[2]{};graph_metrics graph{};
  uint64_t input_count{},reference_sites{},nodes{},edges{},leaves{},mutations{},alleles{},load_number{};
  uint64_t input_ns{},reference_ns{},decode_ns{},finalize_ns{},validation_ns{},total_ns{};
  uint64_t output_limit_bytes{},output_current_bytes{},output_peak_bytes{},output_scratch_peak_bytes{};
  bool attempted{},completed{},published{},cancelled{};
};
class workspace {
  friend struct detail::conditional_plan_access;
  // One concrete budget owner per newly built immutable RS backing. Aliases
  // reuse its budget; holders outlive named slots and are counted once.
  struct rs_budget_holder {
    memory_budget budget;
    rs_budget_holder* next{};
    uint64_t leases{};
    explicit rs_budget_holder(uint64_t bytes,rs_budget_holder* tail) noexcept:budget{bytes},next{tail}{}
  };
  struct entry {
    char name[64]{}; graph* value{}; uint64_t generation{1}, load_number{};
    rs_fold* fold{};
    rs_sampled_search_cursor search_cursor{};
    object_kind kind{};
    // Null means main budget; batch samples and finished/Fitch results retain
    // independently owned private budgets. Fold slots alias an rs_budget_holder
    // budget and never destroy it directly.
    memory_budget* private_budget{};
    bool occupied() const noexcept {return value||fold;}
  };
  struct run_owner;
  struct merger_owner;
  struct rs_part_bank_owner;
  struct rs_locus_round_cache;
  struct rs_locus_round_state;
  memory_budget* rs_fold_backing_budget(const rs_fold&,error&) const noexcept;
  struct rs_spr_session_owner;
  struct rs_local_spr_session_owner;
  struct rs_descent_session_owner;
  struct rs_chart_session_owner;
  struct native_chart_session_owner;
  struct rs_chart_builder_owner;
  struct rs_conditional_chart_builder_owner;
  struct rs_conditional_chart_session_owner;
  struct rs_local_domain_owner;
  struct feedback_step;
  struct fitch_verification_group;
  memory_budget* memory_{};
  workspace_options options_{};
  entry objects_[16]{};
  rs_budget_holder* rs_budgets_{};
  rs_part_bank_owner* part_bank_{};
  rs_spr_session_owner* spr_session_{};
  uint64_t spr_session_generation_{1};
  rs_local_spr_session_owner* local_spr_session_{};
  uint64_t local_spr_session_generation_{1};
  rs_descent_session_owner* descent_session_{};
  uint64_t descent_session_generation_{1};
  rs_chart_session_owner* chart_session_{};
  uint64_t chart_session_generation_{1};
  native_chart_session_owner* native_chart_session_{};
  uint64_t native_chart_session_generation_{1};
  rs_chart_builder_owner* chart_builder_{};
  rs_conditional_chart_builder_owner* conditional_chart_builder_{};
  rs_conditional_chart_session_owner* conditional_chart_session_{};
  rs_local_domain_owner* local_domain_{};
  uint64_t local_domain_generation_{1};
  const char* rs_local_domain_name() const noexcept;
  bool valid_rs_local_domain(rs_local_domain_handle,error&) const noexcept;
  bool rs_local_domain_uses_budget(const memory_budget*) const noexcept;
  void clear_rs_local_domain() noexcept;
  bool allocate_rs_local_domain_owner(const char*,rs_local_domain_owner*&,error&) noexcept;
  bool describe_rs_local_domain(resident_rs_local_domain_report&,error&) const noexcept;
  bool begin_rs_local_experiment_impl(const char*,const char*,const rs_conditional_port_spec*,
      const detail::conditional_preorder_spec*,size_t,rs_chart_band,uint64_t primary,uint64_t seed,
      rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&) noexcept;
  bool begin_rs_local_experiment_from_fold_impl(const char*,rs_fold_handle,const rs_conditional_port_spec*,
      const detail::conditional_preorder_spec*,size_t,rs_chart_band,uint64_t primary,uint64_t seed,
      rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&,const rs_scaffold_nni_spec* =nullptr,
      const rs_scaffold_nni_limits* =nullptr,rs_local_scaffold_metrics* =nullptr,bool rooted_spr=false) noexcept;
  bool prepare_rs_local_domain_source(rs_conditional_chart_builder_handle,rs_fold_handle,
      const rs_conditional_chart_builder*&,const rs_fold*&,uint64_t& primary_cut,buffer<uint64_t>& protected_cuts,
      memory_budget& query,rs_context_limits& kernel,uint64_t max_operation_work,uint64_t& work,bool& cancelled,error&) const noexcept;
  bool collect_rs_local_retirement_roots(buffer<const rs_fold*>&,memory_budget&,rs_context_limits,
      uint64_t& work,bool& cancelled,error&) const noexcept;
  bool collect_rs_local_conditional_roots(buffer<const rs_fold*>&,memory_budget&,rs_context_limits,
      uint64_t& work,bool& cancelled,error&) const noexcept;
  bool begin_rs_conditional_chart_builder_impl(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,const detail::conditional_preorder_spec*,size_t,
      rs_chart_band,rs_part_family_limits,rs_conditional_chart_builder_handle&,
      resident_rs_conditional_builder_report&,error&) noexcept;
  bool restore_rs_conditional_chart_builder_impl(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,const detail::conditional_preorder_spec*,size_t,
      rs_chart_band,const char*,rs_chart_persistence_limits,rs_conditional_chart_builder_handle&,
      resident_rs_conditional_persistence_report&,error&,bool accumulation=false,
      rs_conditional_accumulation_info* stream_output=nullptr) noexcept;
  bool restore_rs_conditional_chart_session_impl(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,const detail::conditional_preorder_spec*,size_t,
      rs_chart_band,const char*,rs_chart_persistence_limits,rs_conditional_chart_session_handle&,
      resident_rs_conditional_persistence_report&,error&) noexcept;
  uint64_t chart_builder_generation_{1};
  void clear_rs_chart_builder() noexcept;
  const char* rs_chart_builder_name() const noexcept;
  const char* rs_conditional_chart_builder_name() const noexcept;
  const char* rs_conditional_chart_session_name() const noexcept;
  void clear_rs_conditional_chart_builder() noexcept;
  void clear_rs_conditional_chart_session() noexcept;
  bool valid_rs_conditional_chart_builder(rs_conditional_chart_builder_handle,error&) const noexcept;
  bool valid_rs_conditional_chart_session(rs_conditional_chart_session_handle,error&) const noexcept;
  bool describe_rs_conditional_chart_session(resident_rs_conditional_session_report&,error&) const noexcept;
  uint64_t rs_conditional_chart_session_reserved_bytes() const noexcept;
  uint64_t rs_conditional_chart_session_owned_bytes() const noexcept;
  uint64_t rs_conditional_chart_session_peak_bytes() const noexcept;
  bool rs_conditional_chart_session_uses_budget(const memory_budget*) const noexcept;
  bool valid_rs_chart_builder(rs_chart_builder_handle,error&) const noexcept;
  bool copy_rs_chart_builder_sources(rs_part_bank_handle,const rs_fold**,size_t,size_t&,error&) const noexcept;
  bool clamp_rs_chart_builder_source_limits(rs_part_bank_handle,rs_part_family_limits&,error&) const noexcept;
  bool begin_rs_chart_builder_search_impl(const char*,const rs_chart_builder&,rs_part_bank_handle,
      rs_chart_band,rs_chart_session_limits,rs_chart_session_handle&,
      resident_rs_chart_session_report&,rs_chart_builder_search_metrics&,error&) noexcept;
  void clear_rs_chart_session() noexcept;
  void clear_native_chart_session() noexcept;
  const char* native_chart_session_name() const noexcept;
  bool native_chart_name_is(const char*) const noexcept;
  bool native_chart_source_is(object_handle) const noexcept;
  uint64_t native_chart_session_reserved_bytes() const noexcept;
  uint64_t native_chart_session_owned_bytes() const noexcept;
  uint64_t native_chart_session_peak_bytes() const noexcept;
  bool valid_native_chart_session(native_chart_session_handle,error&) const noexcept;
  bool describe_native_chart_session(resident_native_chart_session_report&,error&) const noexcept;
  bool materialize_native_chart_session(const char*,native_chart_session_handle,object_handle&,
      resident_native_chart_session_report&,bool checkpoint,error&) noexcept;
  static void classify_native_chart_report(resident_native_dag_chart_report&) noexcept;
  bool build_native_chart_witness(const graph&,dag_fitch_chart&,memory_budget&,memory_budget&,
      detail::staged_graph_output&,resident_native_dag_chart_report&,bool retire_chart,error&) noexcept;
  void publish_native_chart_output(const char*,uint32_t,detail::staged_graph_output&,
      object_handle&,resident_native_dag_chart_report&) noexcept;
  bool prepare_native_enrichment_policy(const native_enrichment_round_policy&,
                                       native_enrichment_round_policy&,error&,bool incumbent_supplied=true) const noexcept;
  bool prepare_native_enrichment_admission_policy(const native_enrichment_admission_policy&,
                                                  native_enrichment_admission_policy&,error&) const noexcept;
  const char* rs_chart_session_name() const noexcept;
  uint64_t rs_chart_session_reserved_bytes() const noexcept;
  uint64_t rs_chart_session_owned_bytes() const noexcept;
  uint64_t rs_chart_session_peak_bytes() const noexcept;
  bool rs_chart_session_uses_budget(const memory_budget*) const noexcept;
  bool valid_rs_chart_session(rs_chart_session_handle,error&) const noexcept;
  bool describe_rs_chart_session(resident_rs_chart_session_report&,error&) const noexcept;
  bool begin_rs_chart_session_impl(const char*,rs_part_bank_handle,rs_chart_band,rs_chart_session_limits,
      rs_chart_session_handle&,resident_rs_chart_session_report&,error&,sampling_executor*,
      uint32_t,rs_chart_execution_metrics*,uint64_t) noexcept;
  void clear_rs_descent_session() noexcept;
  const char* rs_descent_session_name() const noexcept;
  uint64_t rs_descent_session_reserved_bytes() const noexcept;
  uint64_t rs_descent_session_owned_bytes() const noexcept;
  uint64_t rs_descent_session_peak_bytes() const noexcept;
  bool valid_rs_descent_session(rs_descent_session_handle,error&) const noexcept;
  bool describe_rs_descent_session(resident_rs_descent_session_report&,error&) const noexcept;
  void clear_rs_spr_session() noexcept;
  const char* rs_spr_session_name() const noexcept;
  uint64_t rs_spr_session_reserved_bytes() const noexcept;
  uint64_t rs_spr_session_owned_bytes() const noexcept;
  uint64_t rs_spr_session_peak_bytes() const noexcept;
  bool valid_rs_spr_session(rs_spr_session_handle,error&) const noexcept;
  bool describe_rs_spr_session(resident_rs_spr_session_report&,error&) const noexcept;
  void clear_rs_local_spr_session() noexcept;
  const char* rs_local_spr_session_name() const noexcept;
  bool rs_local_spr_session_uses_budget(const memory_budget*) const noexcept;
  bool valid_rs_local_spr_session(rs_local_spr_session_handle,error&) const noexcept;
  bool describe_rs_local_spr_session(resident_rs_local_spr_session_report&,error&) const noexcept;
  bool initialize_rs_local_spr_session(const char*,const rs_local_spr&,uint64_t,
      rs_local_spr_search_limits,rs_local_spr_session_handle&,
      resident_rs_local_spr_session_report&,error&) noexcept;
  uint64_t part_bank_generation_{1};
  void clear_rs_part_bank() noexcept;
  const char* rs_part_bank_name() const noexcept;
  uint64_t rs_part_bank_reserved_bytes() const noexcept;
  uint64_t rs_part_bank_owned_bytes() const noexcept;
  uint64_t rs_part_bank_peak_bytes() const noexcept;
  void reclaim_rs_budgets() noexcept;
  struct conditional_accumulation_batch;
  bool describe_conditional_accumulation_bank(rs_part_bank_handle,detail::conditional_bank_binding&,error&) const noexcept;
  bool accumulate_rs_part_bank_chart_selected(rs_part_bank_handle,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,
      rs_context_limits,resident_rs_part_bank_accumulate_report&,error&,rs_part_bank_accumulate_trace*,
      resident_rs_part_bank_preserving_report*,rs_part_bank_preserving_trace*,conditional_accumulation_batch* = nullptr) noexcept;
  bool create_rs_part_display_selected(const char*,rs_fold_handle,uint64_t,const byte_view*,
      rs_fold_handle,rs_fold_handle,uint64_t,uint64_t,rs_part_family_limits,
      rs_fold_handle&,resident_rs_part_display_report&,error&) noexcept;
  bool create_rs_part_joint_selected(const char*,rs_fold_handle,uint64_t,const byte_view*,
      const rs_fold_handle*,size_t,rs_part_family_limits,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_joint_report&,error&) noexcept;
  bool create_rs_part_bank_pair_bnb(const char*,rs_part_bank_handle,rs_part_anchor_selector,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_bank_pair_report&,error&) noexcept;
  bool prepare_rs_part_bank_owner(const char*,const rs_fold&,uint64_t,rs_part_family_limits,rs_part_bank_mode,
      memory_budget&,rs_context_limits,rs_part_bank_owner*&,resident_rs_part_bank_report&,error&) noexcept;
  struct rs_sampled_prepared {rs_part_bank_owner* bank{};rs_fold* fold{};memory_budget* output{};};
  // Search-frame-only authority. The borrowed pin stays live during the
  // child call; metrics are owned values, never a pointer into its report.
  struct rs_search_seed_witness {
    const rs_fold* source{};rs_score_metrics verification{};
    rs_round_seed_authority origin{rs_round_seed_authority::fresh};
  };
  rs_sampled_search_outcome create_rs_sampled_search_selected(const char*,rs_fold_handle,uint64_t,uint64_t,
      uint64_t,uint64_t,uint64_t,rs_part_joint_limits,const rs_sampled_search_cursor*,rs_fold_handle&,
      resident_rs_sampled_search_report&,error&) noexcept;
  rs_local_spr_outcome create_rs_locus_search_selected(const char*,rs_fold_handle,
      rs_conditional_chart_builder_handle,rs_part_anchor_selector,uint64_t,uint64_t,
      rs_local_spr_search_limits,rs_fold_handle&,resident_rs_locus_search_report&,
      resident_rs_locus_round_report*,error&,bool protected_mode=false) noexcept;
  rs_local_spr_outcome execute_rs_locus_round(rs_locus_round_state&,uint64_t,uint64_t,uint64_t,
      rs_local_spr_search_limits,resident_rs_locus_search_report&,resident_rs_locus_round_report*,error&,
      bool protected_mode) noexcept;
  bool prepare_rs_sampled_round(const char*,const rs_fold&,uint64_t,uint64_t,uint64_t,uint64_t,
      rs_part_joint_limits,rs_sampled_prepared&,resident_rs_sampled_round_report&,error&,
      const rs_search_seed_witness* seed_witness=nullptr) noexcept;
  bool create_rs_part_bank_round_selected(const char*,rs_part_bank_owner&,rs_part_bank_handle,uint64_t,uint64_t,
      rs_part_joint_limits,rs_fold_handle&,resident_rs_part_bank_round_report&,bool install_bank,bool continued,error&,
      rs_sampled_prepared* detached=nullptr,const rs_search_seed_witness* seed_witness=nullptr) noexcept;
  run_owner* run_{};
  uint64_t run_generation_{1};
  merger_owner* merger_{};
  uint64_t merger_generation_{1};
  uint64_t loads_{}, inspections_{};
  bool graph_slot(const char*, uint32_t&, error&, bool needs_slot=true) const noexcept;
  bool valid_run(run_handle, error&) const noexcept;
  bool valid_merger(merger_handle, error&) const noexcept;
  const char* merger_name() const noexcept;
  uint64_t merger_owned_bytes() const noexcept;
  uint64_t merger_reserved_bytes() const noexcept;
  uint64_t merger_peak_bytes() const noexcept;
  uint64_t owned_peak_bytes() const noexcept;
  void clear_merger() noexcept;
  bool admission(uint64_t extra, bool replacing_run, error&) const noexcept;
  bool merge_fragments_impl(const char*, object_handle, const object_handle*, size_t,
                            object_handle&, resident_merge_report&,
                            fragment_context_batch_report*, subdag_context_report*,
                            uint64_t source_edge, const resident_subdag_request*,
                            subdag_context_final_report*, error&,
                            resident_fragment_prepared_final_report* = nullptr,
                            resident_subdag_prepared_final_report* = nullptr) noexcept;
  bool run_prepared_final_inputs(merge_dag&, const graph* const*, const uint64_t* source_edges,
                                  const size_t*, const size_t*, size_t, size_t,
                                  resident_fragment_prepared_final_report*,
                                  resident_subdag_prepared_final_report*, error&) noexcept;
  bool extract_clades_impl(const char*, object_handle, const uint64_t*, size_t,
                             object_handle (&)[4], resident_extraction_batch_report&, error&,
                             resident_parallel_extraction_report* = nullptr) noexcept;
  bool publish_merger_impl(const char*, merger_handle, object_handle&,
                           resident_merger_publish_report*, snapshot_plan_report*,
                           resident_merger_trimmed_publish_report*, uint64_t source_bytes,
                           error&, bool preserve_reference = false) noexcept;
  bool trim_merger_output(merge_dag&, uint64_t source_bytes, graph&, memory_budget& output,
                          resident_merger_trimmed_publish_report&, error&) noexcept;
  bool sample_trees_impl(const char*, object_handle, uint64_t seed, uint64_t start,
                         size_t count, object_handle (&outputs)[4], resident_sample_report&,
                         resident_minimum_sample_report*, error&,
                         minimum_sampling_policy = minimum_sampling_policy::local_edges,
                         mutation_record_objective = mutation_record_objective::minimum,
                         resident_rf_sample_report* = nullptr, object_handle reference = {},
                         rf_sampling_objective = rf_sampling_objective::minimum_sum) noexcept;
  bool merge_graphs_impl(const char*, const object_handle*, size_t, object_handle&,
                         resident_merge_report&, resident_prepared_merge_report*,
                         merge_preparation_scope, error&) noexcept;
  bool run_prepared_imports(merge_dag&, const graph* const*, const size_t* first,
                            const size_t* mapping, size_t count, size_t unique,
                            resident_prepared_merge_report&, merge_preparation_scope,
                            error&, bool retained = false) noexcept;
  bool spr_trees_impl(const char*, const object_handle*, size_t count, uint64_t seed,
                      uint64_t start, uint64_t trials, object_handle (&outputs)[4],
                      resident_spr_report*, resident_minimum_spr_report*,
                      resident_minimum_best_spr_report*,
                      resident_minimum_descent_spr_report*, error&, feedback_step* = nullptr,
                      resident_collect_phase_report* = nullptr,
                      resident_walk_phase_report* = nullptr) noexcept;
  bool spr_feedback_impl(const char*, object_handle, uint64_t seed, size_t count,
                         uint64_t radius, uint64_t pair_cap, uint64_t search_bound,
                         uint64_t rounds, object_handle&, resident_minimum_feedback_report*,
                         resident_minimum_collect_report*, error&) noexcept;
  bool produce_merger_impl(merger_handle, uint64_t sample_seed, uint64_t move_seed,
                            uint64_t start, size_t count, uint64_t radius, uint64_t pair_cap,
                            uint64_t bound, radius_spr_collect_acceptance,
                            resident_merger_collect_report*, resident_merger_walk_report*, error&,
                            resident_merger_walk_checkpoints_report* = nullptr,
                            resident_walk_fanout_report* = nullptr,
                            resident_merger_collect_all_report* = nullptr,
                            resident_merger_fragments_all_report* = nullptr,
                            resident_merger_auto_all_report* = nullptr,
                            resident_merger_auto_best_report* = nullptr,
                            resident_merger_auto_radii_report* = nullptr,
                            resident_merger_auto_rounds_report* = nullptr,
                            minimum_sampling_policy = minimum_sampling_policy::local_edges,
                            mutation_record_root_policy = mutation_record_root_policy::include_ua,
                            bool emit_walk_baseline = true,bool productive_endpoint = false,
                            const detail::productive_checkpoint_sink* = nullptr) noexcept;
  bool collect_merger_fragments_impl(merge_dag&, resident_merger_fragments_all_report&, error&) noexcept;
  bool collect_merger_auto_impl(merge_dag&, resident_merger_auto_all_report&, error&,
                                resident_merger_auto_best_report* = nullptr,
                                resident_merger_auto_radii_report* = nullptr,
                                resident_merger_auto_rounds_report* = nullptr) noexcept;
  bool collect_merger_productive_impl(merge_dag&,resident_merger_auto_radii_report&,
                                     resident_merger_auto_rounds_report&,error&,
                                     const detail::productive_checkpoint_sink* = nullptr) noexcept;
  bool build_current_trees(merge_dag&, sampling_executor&, memory_budget& controller,
                          memory_budget& source, memory_budget* working_memory,
                          memory_budget* tree_memory, working_tree** working, graph* trees,
                          const size_t* rows, size_t size, uint64_t seed, uint64_t start,
                          size_t count, uint64_t generation,
                          resident_current_tree_report&, error&,
                          minimum_sampling_policy = minimum_sampling_policy::local_edges,
                          tree_sampling_domain = tree_sampling_domain::minimum_records,
                          fitch_verification_group* = nullptr,
                          mutation_record_root_policy = mutation_record_root_policy::include_ua,
                          bool require_concrete = false) noexcept;
  bool observe_merger_objective(merge_dag&, uint64_t source_bytes,
                                 resident_current_objective_report&, error&) noexcept;
  bool collect_merger_random_iteration_impl(merge_dag&, uint64_t sample_id,
      const random_round_options&, uint64_t reservation, uint64_t& move_state,
      resident_random_iteration_report&, error&) noexcept;
  struct random_chunk_context;
  bool collect_merger_random_rounds_impl(merger_handle, uint64_t start,
      const random_round_options&, resident_merger_random_rounds_report&, error&,
      random_chunk_context* = nullptr) noexcept;
  struct automatic_chunk_context;
  bool collect_merger_auto_rounds_impl(merger_handle, uint64_t start, size_t count,
                                       const automatic_round_options&,
                                       resident_merger_auto_rounds_report&, error&,
                                       resident_merger_auto_drift_report* = nullptr,
                                       automatic_chunk_context* = nullptr,
                                       const detail::productive_checkpoint_sink* = nullptr) noexcept;
  bool run_auto_drift(merger_handle, uint64_t iteration, uint64_t start, size_t count,
                       resident_merger_auto_drift_report&, error&,
                       uint64_t logical_iteration = __UINT64_MAX__) noexcept;
  bool run_auto_drift_attempt(merger_handle, uint64_t iteration, uint64_t attempt,
                               uint64_t start, size_t count, resident_merger_auto_drift_report&,
                               resident_auto_drift_trace&, error&) noexcept;
  bool walk_merger_fanout_impl(merger_handle, uint64_t sample_seed, uint64_t start,
                    size_t count, const radius_spr_walk_options&, const radius_spr_collect_options&,
                    fanout_radius_policy, minimum_sampling_policy,
                    resident_merger_walk_fanout_report&, error&,
                    mutation_record_root_policy = mutation_record_root_policy::include_ua,
                    const fanout_materialization_options& = {}) noexcept;
  bool walk_merger_fanout_impl(merger_handle, uint64_t sample_seed, uint64_t start,
                    size_t count, const radius_spr_walk_options&, const radius_spr_collect_options&,
                    fanout_radius_policy, minimum_sampling_policy,
                    resident_merger_walk_checkpoints_fanout_report&, error&,
                    mutation_record_root_policy = mutation_record_root_policy::include_ua,
                    const fanout_materialization_options& = {}) noexcept;
  bool produce_merger_trees_impl(merge_dag&, uint64_t sample_seed, uint64_t move_seed,
                                  uint64_t start, size_t count, uint64_t radius, uint64_t pair_cap,
                                  uint64_t bound, radius_spr_collect_acceptance,
                                  resident_merger_collect_report*, resident_merger_walk_report*, error&,
                                  resident_merger_walk_checkpoints_report* = nullptr,
                                  resident_walk_fanout_report* = nullptr,
                                  resident_merger_collect_all_report* = nullptr,
                                  minimum_sampling_policy = minimum_sampling_policy::local_edges,
                                  mutation_record_root_policy = mutation_record_root_policy::include_ua,
                                  bool emit_walk_baseline = true) noexcept;
 public:
  explicit workspace(memory_budget&, workspace_options = {}) noexcept;
  workspace(const workspace&) = delete;
  workspace& operator=(const workspace&) = delete;
  ~workspace();
  bool load(const char* name, const char* path, object_handle&, error&) noexcept;
  // One owned imported TREE directly from original MAT (gzip auto-detected)
  // and explicit reference; no intermediate native save/reload or subprocess.
  // Same output_bytes/aggregate/slot/path limits as other owned imports. Full
  // allele lists and names are copied by the mature loader. Reference
  // sequence case is preserved; a FASTA header is syntax, not a MAT reference ID.
  bool load_usher(const char* name,const char* mat,const char* reference,
                  object_handle&,resident_usher_import_report&,error&) noexcept;
  // Raw owned TREE imports, with no hidden Fitch assignment or CLI subprocess.
  // Use the existing output_bytes private limit, admitted against ALL workspace
  // reservations. Name/slot/path/source roles stage before I/O/allocation; only
  // a complete native output publishes a new slot and increments load_count.
  // Files are never stdin; all input owners die before atomic publication.
  // Admitted failures may change MAIN descriptor allocation history, but leave
  // source payload/handles and the named graph inventory intact.
  bool load_fasta_newick(const char* name,const char* fasta,const char* newick,const char* reference,
                        object_handle&,resident_text_import_report&,error&) noexcept;
  bool apply_vcf_snps(const char* name,object_handle source,const char* vcf,byte_view contig,
                      object_handle&,resident_text_import_report&,error&) noexcept;
  // Coherent FREE-label native DAG optimum, then optional original-CG parse,
  // independent source embedding and fresh whole Fitch assignment/verification.
  // Only published=true changes RESULT. Exact value survives output failure in
  // REPORT; incomplete/score-only queries can succeed without publishing a tree.
  bool chart_free(const char* name,object_handle source,object_handle& result,
                  resident_native_dag_chart_report&,error&) noexcept;
  // Descriptor-free structural price; no chart/pattern/witness work. Source is
  // borrowed synchronously. Positive finite bounds narrow against workspace
  // graph and native-chart work caps; query uses the held score_bytes limit.
  bool price_native_grammar(object_handle,const native_grammar_price_limits&,
                           resident_native_grammar_price_report&,error&) noexcept;
  // Bounded selection of stored proper Source roots and owned complete
  // closed-DAG extraction. Root IDs remain qualified by the source generation;
  // extracted parts receive their own reference UA and can outlive Source.
  bool plan_native_chart_parts(object_handle,const native_chart_part_selection_limits&,
                               resident_native_chart_part_plan_report&,error&) noexcept;
  bool extract_native_chart_part(const char*,object_handle,uint64_t,const native_chart_part_extraction_limits&,
                                object_handle&,resident_native_chart_part_extraction_report&,error&) noexcept;
  // Copied actual frontier summary of the same part graph pinned by SESSION.
  // This neither advances the chart nor transfers a part bound to its exterior.
  bool summarize_native_chart_part(object_handle,native_chart_session_handle,const native_chart_frontier_summary_limits&,
                                  resident_native_chart_part_summary_report&,error&) const noexcept;
  // One finite chart over a proper Source-root family coupled to the exact
  // exterior of WITNESS. ROOT is a Source runtime ID, matched by original
  // named leaves to a proper witness carrier. A published whole graft or
  // witness/context checkpoint owns every byte and passes fresh whole
  // assignment/verification. Coupled bounds
  // belong only to this fixed-exterior graft family. Normal merger adoption
  // remains explicit. Captured chart output allowance must permit one tree.
  bool chart_context(const char*,object_handle source,object_handle witness,uint64_t source_root,
                     object_handle&,resident_native_chart_context_report&,error&) noexcept;
  // Optional scientific controls: ENRICH selects bounded context additions;
  // VARIANTS bounds retained Source root variants in 1..16. The omitted form
  // above keeps ENRICH=true and VARIANTS=8.
  bool chart_context(const char*,object_handle source,object_handle witness,uint64_t source_root,
                     object_handle&,resident_native_chart_context_report&,error&,bool enrich,
                     uint64_t max_source_variants=8) noexcept;
  // Up to eight ordered explicit roots on one checked immutable WITNESS;
  // MODE0 chart only, MODE1 random only, MODE2 warm plus random. Total starts
  // include identity/warm/random and remain in1..8. A later cap/cancellation
  // can preserve an independently owned best no worse than the checked baseline.
  bool chart_portfolio(const char*,object_handle source,object_handle witness,const uint64_t* roots,size_t count,
                       uint64_t seed,uint64_t mode,object_handle&,resident_native_chart_portfolio_report&,error&,
                       uint64_t starts=8,uint64_t max_source_variants=8) noexcept;
  // Owned ordinary whole fixed-scaffold grammar only; no whole tree/score
  // receipt. All requested original-W carriers must be proper and disjoint.
  // MODE0 retains Source+witness families, MODE1 random local search, MODE2
  // warm+random. Explicit chart_free selects and verifies a whole witness later.
  bool chart_enrich(const char*,object_handle source,object_handle witness,const uint64_t* roots,size_t count,
                    uint64_t seed,uint64_t mode,object_handle&,resident_native_chart_enrich_report&,error&,
                    uint64_t starts=8,uint64_t max_source_variants=8,const char* response_path=nullptr) noexcept;
  // Joint solve of one actual whole FAMILY with explicit original-W carriers.
  // Exact fixed scaffold/observations are checked afresh. A resource cap or
  // nonwinner can retain the fresh verified baseline; earlier ties win. Family
  // value, exact nonwinner and owned whole output are independent receipts.
  bool chart_join(const char*,object_handle family,object_handle witness,const uint64_t* carriers,size_t count,
                  object_handle&,resident_native_chart_join_report&,error&) noexcept;
  // One bounded joined enrichment round with two atomic owned publications.
  // Names/slots are distinct and do not replace existing objects. Numeric caps
  // narrow against workspace graph/chart/Fitch/provider limits. Assignment
  // access/emission follows the workspace policy. The optional prior tree is
  // independently checked and explicitly union-added by the native round.
  // True+PUBLISHED can preserve a checkpoint after a downstream cap/refusal;
  // inspect ROUND_COMPLETE/NEXT_STEERING_READY, not only command acceptance.
  // All callbacks are joined borrows and must not mutate/reenter this workspace.
  bool enrich_round(const char* family_name,const char* best_name,object_handle source,
                    const native_enrichment_round_policy&,object_handle& family,object_handle& best,
                    resident_native_enrichment_report&,error&,const object_handle* incumbent=nullptr) noexcept;
  // Joined ordinary sample/productive-SPR/merge followed by a finite admitted
  // enrichment loop. Capture existing whole checkpoints only, cloning strict
  // best replacements into two separately capped providers. All native workers
  // and producer borrowers drain before the snapshot/chart handoff. Producer
  // policy must select ordinary productive endpoints without legacy drift or
  // chunk continuation. No named intermediates or retained controller appear.
  // Existing merger prefixes survive failure; two final outputs publish only
  // together. An optional prior is checked against the producer's original
  // owned reference identity and current observations, then retained before
  // sampling. Explicit merger_add or a replacement builder adopts FAMILY for
  // a later ordinary loop; this method leaves the actual producer prefix.
  // Callbacks must not reenter/mutate this workspace or its merger.
  bool merger_enrich(const char* family_name,const char* best_name,merger_handle,
                     uint64_t start,size_t count,const automatic_round_options&,
                     const native_enrichment_admission_policy&,object_handle& family,object_handle& best,
                     resident_merger_enrichment_report&,error&,const object_handle* incumbent=nullptr) noexcept;
  // One source-pinning retained chart. Captured numerical limits never refill;
  // finish has one cumulative admitted attempt, including failed attempts.
  bool begin_native_chart_session(const char*,object_handle,native_chart_session_handle&,
                                  resident_native_chart_session_report&,error&) noexcept;
  bool lookup_native_chart_session(const char*,native_chart_session_handle&,error&) const noexcept;
  bool advance_native_chart_session(native_chart_session_handle,uint64_t quota,
                                    resident_native_chart_session_report&,error&) noexcept;
  // Checked additive ordinary Source update. False preserves the previous
  // binding; true pins the adopted Source, with numerical readiness explicit.
  // Existing lifetime caps and the single finish allowance never refill.
  bool extend_native_chart_session(native_chart_session_handle,object_handle,
                                    resident_native_chart_session_report&,error&) noexcept;
  bool inspect_native_chart_session(native_chart_session_handle,resident_native_chart_session_report&,error&) const noexcept;
  bool inspect_native_chart_node(native_chart_session_handle,uint64_t node,
                                 dag_fitch_chart_node_metrics&,error&) const noexcept;
  bool inspect_native_chart_frontier(native_chart_session_handle,uint64_t node,uint64_t row_start,
      uint64_t row_count,uint64_t pattern_start,uint64_t pattern_count,native_chart_frontier_page&,error&) const noexcept;
  // Read only, on the explicitly expected session Source handle. Uses a
  // separate transient numerical allowance; the retained chart is unchanged.
  bool quote_native_chart_port(native_chart_session_handle,uint64_t source_slot,uint64_t source_generation,
      native_grammar_port,uint64_t max_work,resident_native_chart_port_report&,error&) const noexcept;
  // An exact checked witness for the current Source without spending finish.
  // Each adopted Source binding grants one admitted checkpoint attempt. Chart
  // work and workspace memory remain subject to the existing lifetime caps.
  bool checkpoint_native_chart_session(const char*,native_chart_session_handle,object_handle&,
                                       resident_native_chart_session_report&,error&) noexcept;
  bool finish_native_chart_session(const char*,native_chart_session_handle,object_handle&,
                                   resident_native_chart_session_report&,error&) noexcept;
  bool end_native_chart_session(native_chart_session_handle,resident_native_chart_session_report&,error&) noexcept;
  bool lookup(const char* name, object_handle&, error&) const noexcept;
  bool inspect(object_handle, object_stats&, error&) noexcept;
  // Fixed-capacity copied inventory, ordered by occupied physical object slot.
  // Names/scalars own their values; handles remain workspace-local identities,
  // not ownership of graphs/run. Their targets can later retire independently.
  // Main budget actual/LIMIT appears ONCE in the summary, never attributed to
  // each main-backed graph. A nonprivate row's zero private bytes are NOT a
  // claim that graph owns zero storage. Run bytes exclude its borrowed source
  // budget; remaining run reservation includes any future finish output quota.
  // Const/bounded observation: no allocation, inspection increment, admission,
  // source walk, tracked graph copy, execution or borrowed-view retirement.
  // Stage all fields first; checked arithmetic/invariant failure leaves output
  // unchanged. Exact UINT64_MAX is a valid sum, not an overflow sentinel.
  bool list_objects(workspace_snapshot&, error&) const noexcept;
  // Read-only exact validation of 1..4 current graph handles, all kinds and
  // repeated sources allowed. Copy/resolve EVERY handle and check graph caps
  // before allocation. Each source uses its actual frozen UA genome boundary;
  // validation does not impose a reference-UA policy on assigned trees.
  // Add ONE controller LIMIT and count distinct score LIMITS to ALL workspace
  // reservations, including active-run/future-output quotas. Runtime and each
  // job's initially empty scratch budget are independent of all source/main/
  // private/run budgets. No source owner, counter, history, cache or view changes.
  // Report resets on entry and owns copied values only. Every accepted job is
  // joined/drained before return; scratch/controller current is then zero.
  // Completed sibling success/failure and partial native metrics survive any
  // failure. Error selects first failed request slot, else first cancelled slot.
  // Cancellation is before synchronous validator entry, never mid-validator.
  bool validate_graphs(const object_handle*, size_t count,
                       resident_validation_report&, error&) const noexcept;
  // Extract one complete bounded clade from an eligible sampled/Fitch TREE,
  // not a DAG, prior fragment or nonreference-UA atlas source. NODE is a live
  // sampled-runtime node ID; UA is excluded and singleton leaves are allowed.
  // Always prepare a fresh full-source atlas under controller_bytes, then use
  // output_bytes for one independent fragment, including imported actual
  // source-parent UA state, finalization and exact verification scratch.
  // Admission adds both LIMITS to the COMPLETE workspace reservations. Local
  // max_search_nodes includes the synthetic UA; max_search_leaves bounds leaves.
  // Borrowed destination and value inputs are copied before report reset. The
  // caller output is separate from report storage and changes only on success.
  // Failure publishes no owner/name, preserves runs/views and discards partial
  // output. Main wrapper history may rise; source payload and private/run
  // histories do not change. Reports own only copied observations, no atlas or
  // anchor provenance; fragments survive source drop but carry no reinsertion authority.
  // Cancellation is synchronous phase/prepublication gating, not interruption.
  // Fragment operations are stats/objects/validate/Fitch/SPR/drop/clear and the
  // checked merge_clade bridge, never ordinary complete-graph merging.
  bool extract_clade(const char* destination, object_handle source, uint64_t node,
                     object_handle&, resident_extraction_report&, error&) noexcept;
  // Extract 1..4 bounded clades using ONE fresh transient full-source atlas.
  // Prefix identifier1..61 creates PREFIX_0..3. Repeated/overlapping nodes are
  // allowed and each output has a distinct private output_bytes LIMIT/owner.
  // Source eligibility and fragment permissions match extract_clade exactly.
  // Copy prefix/node values before report reset; source is already by value.
  // Valid input spans may alias a prior report; outputs/report are disjoint.
  // Resolve all slots/IDs/full LIMIT admission before allocating, then prepare
  // and cap ALL anchors before acquiring ANY output wrapper. Native bodies
  // run serially; no task pool or within-batch parallelism is implied.
  // All outputs publish after all exact verifications and the final stop gate,
  // or all are destroyed. Entire caller array is unchanged on failure; success
  // writes only count entries. Report owns copied observations and discarded
  // currents are zero, while actual work/history/peaks remain. Atlas/controller
  // cost appears once. Same source/run immutability and main-history exception
  // as single extraction; independent outputs survive every source drop.
  bool extract_clades(const char* prefix, object_handle source, const uint64_t* nodes, size_t count,
                      object_handle (&outputs)[4], resident_extraction_batch_report&, error&) noexcept;
  // Opt-in extraction-only jobs on the existing executor. Same source/slot /
  // ALL-anchor preflight and atomic publication as extract_clades; one private
  // output per row, no working/Fitch owners. Outputs/report must be disjoint;
  // incompatible overlap rejects before writes, and input aliases stage first.
  bool extract_clades_parallel(const char* prefix, object_handle source, const uint64_t* nodes,
                                size_t count, object_handle (&outputs)[4],
                                resident_parallel_extraction_report&, error&) noexcept;
  // Save a checked graph's existing native wire PROJECTION, not an archival
  // representation. Path is nonempty, at most 4095 bytes and not "-"; existing
  // files/stream aliases are never overwritten by the exclusive writer.
  // Caller supplies a dedicated EMPTY external budget, not main/private/run
  // storage. Known main/private/controller aliases reject; the caller must not
  // pass ANY borrowed run budget, including otherwise unexposed empty budgets.
  // Its LIMIT is admitted transiently against complete workspace reservations;
  // only that writer budget's allocation/scratch observations may change.
  // Metrics reset before all preflight. Save is synchronous and ignores the
  // search stop token. No inspection/science/view/owner changes, stat/unlink,
  // implicit retry, overwrite, atomic publication, fsync or durability promise.
  // A failed writer can leave a NEW partial (or complete) file: a failed command
  // is not filesystem rollback. Successful response/output is a separate step.
  bool save_graph(object_handle, const char* path, memory_budget& writer,
                  error&, native_save_metrics&) const noexcept;
  // The same exclusive-save/admission contract, but a TREE-only topology
  // projection with quoted primary leaf names. UA, internal labels, aliases,
  // weights, genomes and boundary context are omitted; see save_newick.hpp.
  bool save_graph_newick(object_handle, const char* path, memory_budget& writer,
                         error&, newick_save_metrics&) const noexcept;
  // Destroy one checked graph/name owner and invalidate its handles/views.
  // The source of ANY retained run phase is protected until that run retires.
  // Independent sampled/result copies and unrelated graphs/runs survive; this
  // never cascades, snapshots or rolls back. Private result quotas are released,
  // while dropping a main-budget graph does not release the main LIMIT reserve.
  bool drop_graph(object_handle, error&) noexcept;
  // Publishes an exactly verified independently owned TREE. Additional anchored
  // SPR eligibility (e.g. no unary internals/duplicate names) is checked by begin.
  bool sample(const char* destination, object_handle source, uint64_t seed,
              uint64_t logical_id, object_handle&, error&) noexcept;
  // One-shot owned sampling: PREFIX_0.._3 for count1..4, prefix identifier1..61.
  // Complete graph kinds may enter, never anchored fragments, subject to exact
  // sampler semantic checks. IDs
  // are start+i with checked final ID; no prefix owner/retired session slots.
  // Prepare ONE sampler under a transient controller LIMIT, then reuse it for
  // native sample_batch runtime. Frozen actual-UA boundary is explicit during
  // preparation AND every job. Query options use one worker, batch uses the
  // requested workspace workers; seed/ID choices are scheduling-independent.
  // Each private output LIMIT covers sample/verification scratch and its owner.
  // Full snapshot reservations + controller + count*output LIMIT are admitted
  // before allocation. Native jobs join/drain before ALL outputs publish, or
  // ALL are destroyed, including successful siblings after any failure/stop.
  // Entire caller array is unchanged on ANY failure; success writes only count
  // entries. Report resets before preflight, retains actual native work/status,
  // and distinguishes discarded current0 from historical peaks/counters.
  // Source/run science/views/load/inspection remain unchanged; main descriptor
  // allocation/peak history may rise on admitted failures, not be rolled back.
  // Prestop is checked before allocation; later stop checks are synchronous
  // phase/publication boundaries, never a mid-kernel cancellation promise.
  // Outputs independently survive source drop, but anchored eligibility is
  // still separately validated by begin/clades. Existing serial sample is unchanged.
  bool sample_trees(const char* prefix, object_handle source, uint64_t seed,
                    uint64_t start, size_t count, object_handle (&outputs)[4],
                    resident_sample_report&, error&) noexcept;
  // Explicit minimum STORED mutation-record sampling, including UA edge
  // records; not float weights or a new Fitch optimum. Each reached clade
  // chooses locally uniformly among optimal edges, not among whole optimal
  // trees. One immutable cost plan is validated/prepared under the existing
  // controller LIMIT and read through the joined owned-output batch. Actual
  // source UA boundary, fresh output transfer/full verification, atomic
  // publication, quota/cancellation/ABA and independent ownership match
  // sample_trees. The plan retires before the controller observation/return.
  // preparation timers are nested in common.source_prepare_ns, not additive.
  bool sample_min_trees(const char* prefix, object_handle source, uint64_t seed,
                        uint64_t start, size_t count, object_handle (&outputs)[4],
                        resident_minimum_sample_report&, error&) noexcept;
  // Same transaction, with opt-in exact64 full minimum-tree sampling. The
  // count table shares the existing controller; overflow publishes no output.
  bool sample_min_trees(const char* prefix, object_handle source, uint64_t seed,
                        uint64_t start, size_t count, minimum_sampling_policy,
                        object_handle (&outputs)[4], resident_minimum_sample_report&, error&) noexcept;
  // Exact full physical maximum-record trees, including actual UA records.
  // Counts, budgets, independent sampled TREE owners and atomic batch publish
  // use the same transaction as sample_min_trees. No Fitch reassignment occurs.
  bool sample_max_trees(const char* prefix, object_handle source, uint64_t seed,
                        uint64_t start, size_t count, object_handle (&outputs)[4],
                        resident_maximum_sample_report&, error&) noexcept;
  // Fresh independently owned DAG containing ALL maximum-record paths/ties.
  // The retained union's record total may exceed the per-tree optimum.
  bool trim_max_graph(const char* destination, object_handle source, object_handle&,
                      resident_record_trim_report&, error&) noexcept;
  // Counted full physical RF-optimal trees, or their all-tie owned DAG union.
  // Source/reference must have identical unique primary-name taxon sets.
  // RF uses clade occurrences, independent of genotypes/weights; output copies
  // SOURCE payload and UA. Both handles are checked, reference is used at prep.
  bool sample_rf_trees(const char* prefix, object_handle source, object_handle reference,
                       uint64_t seed, uint64_t start, size_t count, rf_sampling_objective,
                       object_handle (&outputs)[4], resident_rf_sample_report&, error&) noexcept;
  bool trim_rf_graph(const char* destination, object_handle source, object_handle reference,
                     rf_sampling_objective, object_handle&, resident_rf_trim_report&, error&) noexcept;
  // Native K remains caller-planned; this registry wrapper preserves its1..4
  // output batch width. Shortfall is successful and publishes only the chosen
  // prefix. Accepted failure publishes none and discards private partials.
  bool sample_diverse_trees(const char* prefix,object_handle source,uint64_t seed,uint64_t start,
                            uint64_t pool_size,size_t count,uint64_t keep_target,
                            object_handle (&outputs)[4],resident_diverse_sample_report&,error&) noexcept;
  // Null consumer is summary-only; callbacks borrow one copied row and must
  // not mutate/drop this workspace during the call. Scientific failure has
  // no publication. Projection publishes its fully verified owner BEFORE row
  // delivery: a consumer error retains that owner with report.published=true.
  // Analysis marks analyzed before delivery. Both preserve real row prefixes.
  bool edge_penalties(object_handle source,edge_penalty_consumer,resident_edge_penalty_report&,error&) noexcept;
  bool penalty_graph(const char* destination,object_handle source,object_handle&,
                     edge_penalty_consumer,resident_edge_penalty_report&,error&) noexcept;
  // Read-only ALL-physical histogram, with explicit support/work/QUERY plan.
  // Null consumer is summary-only. Scientific completion precedes delivery;
  // consumer failure preserves analyzed=true and the accepted copied prefix.
  // Callbacks must not mutate/drop the workspace during this synchronous call.
  bool score_histogram(object_handle source,record_histogram_limits,record_histogram_consumer,
                       resident_record_histogram_report&,error&) noexcept;
  // Direct original raw-observation TREE only, native-multiway policy. Private
  // observations and scratch retire before return; no witness/export claim.
  bool rs_score(object_handle source,rs_limits,resident_rs_score_report&,error&) noexcept;
  // Typed scientific folds share the existing16 named slots and reservations.
  // Graph-only APIs reject them; each successful fold owns all observations.
  bool create_rs_fold(const char* destination,object_handle source,rs_limits,
                      rs_fold_handle&,resident_rs_fold_report&,error&) noexcept;
  bool create_rs_fold(const char* destination,object_handle source,rs_normalization,rs_limits,
                      rs_fold_handle&,resident_rs_fold_report&,error&) noexcept;
  bool lookup_rs_fold(const char*,rs_fold_handle&,error&) const noexcept;
  const rs_fold* rs_fold_view(rs_fold_handle,error&) const noexcept;
  bool drop_rs_fold(rs_fold_handle,error&) noexcept;
  bool inspect_rs_fold(rs_fold_handle,rs_fold_metrics&,error&) const noexcept;
  bool rs_score(rs_fold_handle,rs_limits,resident_rs_score_report&,error&) noexcept;
  // O(1) payload share, with one extra named wrapper and no new private
  // reservation; ordinary slot/budget accounting still runs. A native alias
  // from a borrowed view remains bounded
  // by this workspace's lifetime, including after its named source retires.
  bool share_rs_fold(const char* destination,rs_fold_handle source,rs_fold_handle&,
                     resident_rs_share_report&,error&) noexcept;
  bool share_rs_part_bank_carrier(const char* destination,rs_part_bank_handle,rs_fold_handle&,
      resident_rs_bank_carrier_report&,error&) noexcept;
  bool compatible_rs_folds(rs_fold_handle left,rs_fold_handle right,rs_limits,
                           resident_rs_compat_report&,error&) noexcept;
  // Root partitions merge only when their canonical child clades agree.
  // Unchanged subtrees retain their immutable parent backings; output records
  // and synchronous compatibility scratch have separate private limits.
  bool union_rs_folds(const char* destination,rs_fold_handle left,rs_fold_handle right,
                      rs_union_limits,rs_fold_handle&,resident_rs_union_report&,error&) noexcept;
  bool create_rs_optimized(const char* destination,rs_fold_handle source,rs_joint_limits,
      rs_fold_handle&,resident_rs_optimize_report&,error&) noexcept;
  bool create_rs_spr_swept(const char* destination,rs_fold_handle source,rs_spr_limits,
      rs_fold_handle&,resident_rs_spr_report&,error&) noexcept;
  // Returns true for a published retained checkpoint as well as convergence;
  // report.descent distinguishes incomplete resource stops from completion.
  bool create_rs_spr_descent(const char* destination,rs_fold_handle source,rs_spr_descent_limits,
      rs_fold_handle&,resident_rs_spr_descent_report&,error&) noexcept;
  // One resident full-pattern search. Names and generations are independent
  // of graph slots; retiring the named source does not revoke its owning pin.
  // Limits freeze at begin. Advance yields only after whole cut batches and
  // never refuels cumulative work. Finish consumes and freshly verifies the
  // complete winner, or publishes the verified seed as explicitly incomplete.
  bool begin_rs_spr_session(const char*,rs_fold_handle,rs_spr_limits,
      rs_spr_session_handle&,resident_rs_spr_session_report&,error&) noexcept;
  bool lookup_rs_spr_session(const char*,rs_spr_session_handle&,error&) const noexcept;
  bool advance_rs_spr_session(rs_spr_session_handle,uint64_t,
      resident_rs_spr_session_report&,error&) noexcept;
  bool advance_rs_spr_session_parallel(rs_spr_session_handle,uint64_t,uint32_t workers,
      resident_rs_spr_parallel_report&,error&) noexcept;
  bool inspect_rs_spr_session(rs_spr_session_handle,resident_rs_spr_session_report&,error&) const noexcept;
  bool finish_rs_spr_session(const char*,rs_spr_session_handle,rs_fold_handle&,
      resident_rs_spr_session_report&,error&) noexcept;
  bool drop_rs_spr_session(rs_spr_session_handle,error&) noexcept;
  bool checkpoint_rs_spr_session(rs_spr_session_handle,const char*,rs_spr_persistence_limits,
      resident_rs_spr_persistence_report&,error&) noexcept;
  bool restore_rs_spr_session(const char*,rs_fold_handle,const char*,rs_spr_persistence_limits,
      rs_spr_session_handle&,resident_rs_spr_persistence_report&,error&) noexcept;
  // One lazy resident full-pattern descent controller, mutually exclusive with
  // the single-sweep facade. Two linked output budget holders survive drop
  // while any finished fold alias is live; QUERY belongs only to this owner.
  bool begin_rs_descent_session(const char*,rs_fold_handle,rs_spr_descent_limits,
      rs_descent_session_handle&,resident_rs_descent_session_report&,error&) noexcept;
  bool lookup_rs_descent_session(const char*,rs_descent_session_handle&,error&) const noexcept;
  bool advance_rs_descent_session(rs_descent_session_handle,uint64_t,
      resident_rs_descent_session_report&,error&) noexcept;
  bool advance_rs_descent_session_parallel(rs_descent_session_handle,uint64_t,uint32_t workers,
      resident_rs_descent_parallel_report&,error&) noexcept;
  bool inspect_rs_descent_session(rs_descent_session_handle,resident_rs_descent_session_report&,error&) const noexcept;
  bool finish_rs_descent_session(const char*,rs_descent_session_handle,rs_fold_handle&,
      resident_rs_descent_session_report&,error&) noexcept;
  bool drop_rs_descent_session(rs_descent_session_handle,error&) noexcept;
  bool checkpoint_rs_descent_session(rs_descent_session_handle,const char*,rs_spr_persistence_limits,
      resident_rs_descent_persistence_report&,error&) const noexcept;
  bool restore_rs_descent_session(const char*,rs_fold_handle,const char*,rs_spr_persistence_limits,
      rs_descent_session_handle&,resident_rs_descent_persistence_report&,error&) noexcept;
  // One lazy resident chart owner; distinct domain/query and two persistent
  // output holders. The original bank may retire after immutable pinning.
  bool begin_rs_conditional_chart_builder(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,size_t,rs_chart_band,rs_part_family_limits,
      rs_conditional_chart_builder_handle&,resident_rs_conditional_builder_report&,error&) noexcept;
  // A separate local owner. A null SOURCE.owner explicitly selects the paired
  // BANK carrier; a supplied source must have that exact current backing.
  bool begin_rs_local_domain(const char*,rs_conditional_chart_builder_handle,rs_fold_handle,uint64_t seed,
      rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&) noexcept;
  // Fresh closed-clade PLAN from a directly loaded original raw TREE, carved
  // before its declared binary normalization. Legacy small and named fresh
  // policies retain their existing geometry and explicit cumulative W/P/J.
  // Construction/normalization/bootstrap/whole checks are charged to new W;
  // no file or persistence work is introduced. No eligible proper part is an
  // honest completed no_ports construction and refuses domain publication.
  // The staged construction and domain own every source observation and the
  // original display/clade binding. The source graph may retire after success.
  // A prior owner stays live until successful atomic replacement; failed
  // staging preserves it and reports actual spent work on the new history.
  bool begin_rs_local_carved_experiment(const char* name,object_handle original,
      rs_normalization,rs_chart_band,uint64_t seed,rs_locus_trajectory_limits policy,
      rs_local_domain_allowances,rs_local_domain_handle&,rs_local_construction_metrics&,
      resident_rs_local_domain_report&,error&) noexcept;
  // A separately admitted moderate experiment, bootstrapped from a fixed PB.
  // PRIMARY is an actual freshly loaded carrier node ID, never a preorder.
  bool begin_rs_local_experiment(const char* name,const char* pb_path,const rs_conditional_port_spec* plan,
      size_t plan_count,rs_chart_band band,uint64_t primary,uint64_t seed,rs_locus_trajectory_limits policy,
      rs_local_domain_allowances,rs_local_domain_handle&,resident_rs_local_domain_report&,error&) noexcept;
  bool begin_rs_local_experiment_preorder(const char* name,const char* pb_path,
      const detail::conditional_preorder_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary,
      uint64_t seed,rs_locus_trajectory_limits policy,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&) noexcept;
  // Fresh carrier-only experiment from a named immutable owning fold. All
  // transitive source providers remain leased until the new owner retires.
  // An existing local owner remains live throughout staging; only successful
  // validation replaces it and invalidates its handle. Failure preserves it
  // exactly, while the returned report debits the attempted new experiment.
  // Explicit allowances belong to the new history; no old policy, pruning,
  // RNG, trials, or additional allowance is inferred from the source owner.
  bool begin_rs_local_experiment_from_fold(const char* name,rs_fold_handle source,
      const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary,
      uint64_t seed,rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&) noexcept;
  bool begin_rs_local_experiment_from_fold_preorder(const char* name,rs_fold_handle source,
      const detail::conditional_preorder_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary,
      uint64_t seed,rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&) noexcept;
  // Explicit new-domain scaffold search. Coordinates are native source node
  // IDs; old local-domain protection and search history are not inferred.
  bool begin_rs_local_scaffold_experiment(const char* name,rs_fold_handle source,
      rs_scaffold_nni_spec,const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band,
      uint64_t primary,uint64_t seed,rs_locus_trajectory_limits,rs_local_domain_allowances,
      rs_scaffold_nni_limits,rs_local_domain_handle&,resident_rs_local_scaffold_report&,error&) noexcept;
  bool begin_rs_local_scaffold_spr_experiment(const char* name,rs_fold_handle source,
      rs_scaffold_spr_spec,const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band,
      uint64_t primary,uint64_t seed,rs_locus_trajectory_limits,rs_local_domain_allowances,
      rs_scaffold_spr_limits,rs_local_domain_handle&,resident_rs_local_scaffold_report&,error&) noexcept;
  bool inspect_rs_local_domain_policy(rs_local_domain_handle,rs_locus_trajectory_limits&,
      rs_local_experiment_geometry&,error&) const noexcept;
  bool lookup_rs_local_domain(const char*,rs_local_domain_handle&,error&) const noexcept;
  bool inspect_rs_local_domain(rs_local_domain_handle,resident_rs_local_domain_report&,error&) const noexcept;
  bool inspect_rs_local_domain_trials(rs_local_domain_handle,rs_local_trial_accounting&,error&) const noexcept;
  // Current owned language observations: no resident builder alias, allocation
  // or debit. Every failure preserves the caller's output.
  bool inspect_rs_local_domain_language(rs_local_domain_handle,rs_conditional_chart_metrics&,error&) const noexcept;
  bool inspect_rs_local_domain_language_port(rs_local_domain_handle,uint64_t,
      rs_conditional_port_metrics&,error&) const noexcept;
  // Synchronous read-only access to the actual current owned language. After
  // the same availability/currentness checks as the metrics getter, invoke
  // a nonnull callback once. Builder inspect* observers are permitted. A caller
  // may also construct, inspect and destroy a read-only rs_induced_grammar with
  // distinct private budgets and finite diagnostic WORK wholly inside this
  // callback. Its WORK is separately observed outside owner acquisition and
  // grants no adoption/bracket authority. No envelope/display evaluation,
  // workspace query/search/persistence, reentry or concurrent mutation is
  // permitted. The builder, derived grammar, views and pins must all retire
  // before return; no provider/alias/pointer may escape. The wrapper creates
  // no resident-builder alias or owner debit. True means only observation ran,
  // not semantic acceptance; refusals never invoke callback.
  bool inspect_rs_local_domain_language_view(rs_local_domain_handle,void* context,
      void (*inspect)(void*,const rs_conditional_chart_builder&) noexcept,error&) const noexcept;
  // Synchronous read-only ORIGINAL construction view under the same callback
  // lifetime/reentry restrictions as the language observer. Its carrier and
  // bindings describe initial construction, not the possibly adopted current
  // carrier. Use only construction inspect/accessors and carrier structural,
  // name or mask observers; no scoring/query/search/persistence or alias
  // acquisition is permitted. No allocation/debit occurs in this wrapper.
  // Old/noncarved/restored owners return
  // unsupported without invoking the callback; no provenance is invented.
  bool inspect_rs_local_domain_construction_view(rs_local_domain_handle,void* context,
      void (*inspect)(void*,const rs_local_construction&) noexcept,error&) const noexcept;
  rs_local_spr_outcome advance_rs_local_domain(rs_local_domain_handle,uint64_t max_loci,
      resident_rs_local_domain_report&,error&,ogi::stop_token={}) noexcept;
  rs_scaffold_outcome query_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,
      rs_chart_session_limits,resident_rs_local_query_report&,error&,ogi::stop_token={}) noexcept;
  bool inspect_rs_local_query(rs_local_domain_handle,rs_local_query_summary&,error&) const noexcept;
  // SOURCE is an explicit current whole ordinary carrier. No bridge is
  // inferred from a fold handle; native exact matching/refusals apply.
  bool enrich_rs_local_domain(rs_local_domain_handle,object_handle source,uint64_t expected_revision,uint64_t port,
      rs_local_enrichment_limits,resident_rs_local_enrichment_report&,error&,ogi::stop_token={}) noexcept;
  // Retained preparation owns its exact ordinary source; warm part calls need
  // no graph handle and remain guarded by the current domain revision.
  bool begin_rs_local_enrichment(rs_local_domain_handle,object_handle source,uint64_t expected_revision,
      rs_local_enrichment_limits,resident_rs_local_enrichment_report&,error&,ogi::stop_token={}) noexcept;
  bool enrich_prepared_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,uint64_t port,
      rs_local_enrichment_limits,resident_rs_local_enrichment_report&,error&,ogi::stop_token={}) noexcept;
  bool end_rs_local_enrichment(rs_local_domain_handle,uint64_t expected_revision,
      resident_rs_local_enrichment_report&,error&) noexcept;
  bool inspect_rs_local_enrichment(rs_local_domain_handle,rs_local_enrichment_summary&,error&) const noexcept;
  rs_scaffold_outcome sweep_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,
      rs_local_rich_sweep_limits,resident_rs_local_rich_sweep_report&,error&,ogi::stop_token={}) noexcept;
  rs_scaffold_outcome optimize_rs_local_domain_parts(rs_local_domain_handle,uint64_t expected_revision,
      rs_local_part_round_limits,resident_rs_local_part_round_report&,error&,ogi::stop_token={}) noexcept;
  bool diagnose_rs_local_domain_parts(rs_local_domain_handle,uint64_t expected_revision,
      rs_context_limits,resident_rs_local_split_report&,error&,ogi::stop_token={}) noexcept;
  // CSV payload contains sorted unique canonical ranks; empty means epsilon.
  bool induced_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,
      const char* csv,size_t,rs_induced_limits,resident_rs_local_induced_report&,
      error&,ogi::stop_token={},const rs_local_induced_observer* =nullptr) noexcept;
  // Optimize coherent induced displays against a proper current part's fixed
  // exterior, staging completed endpoints under native publication rules.
  bool optimize_induced_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,uint64_t port,
      rs_local_induced_optimize_limits,resident_rs_local_induced_optimize_report&,error&,ogi::stop_token={}) noexcept;
  // Capture one native finite policy. Subsequent advances never re-clamp or
  // refill it; status/advance0 only observe, discard removes scheduling only.
  bool begin_rs_local_session(rs_local_domain_handle,uint64_t expected_revision,
      rs_local_session_limits,resident_rs_local_session_report&,error&,ogi::stop_token={}) noexcept;
  rs_scaffold_outcome advance_rs_local_session(rs_local_domain_handle,uint64_t max_steps,
      resident_rs_local_session_report&,error&,ogi::stop_token={}) noexcept;
  bool inspect_rs_local_session(rs_local_domain_handle,resident_rs_local_session_report&,error&) const noexcept;
  bool discard_rs_local_session(rs_local_domain_handle,resident_rs_local_session_report&,error&) noexcept;
  bool continue_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,uint64_t expected_query,
      uint64_t expected_joint,uint64_t expected_old_ceiling,uint64_t new_joint_ceiling,uint64_t operation_work,
      resident_rs_local_continuation_report&,error&) noexcept;
  bool inspect_rs_local_continuation(rs_local_domain_handle,resident_rs_local_continuation_report&,error&) const noexcept;
  rs_local_refinement_outcome refine_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,uint64_t root,
      rs_local_refinement_seed,rs_local_refinement_limits,resident_rs_local_refinement_report&,error&,ogi::stop_token={}) noexcept;
  bool inspect_rs_local_refinement(rs_local_domain_handle,rs_local_refinement_summary&,error&) const noexcept;
  bool begin_rs_local_prepared_refinement(rs_local_domain_handle,uint64_t expected_revision,uint64_t root,
      const rs_local_prepared_start*,size_t,rs_local_prepared_limits,resident_rs_local_prepared_report&,
      error&,ogi::stop_token={}) noexcept;
  rs_local_refinement_outcome advance_rs_local_prepared_refinement(rs_local_domain_handle,uint64_t expected_revision,
      uint64_t neighborhoods,rs_context_limits,resident_rs_local_prepared_report&,error&,ogi::stop_token={}) noexcept;
  rs_local_refinement_outcome advance_rs_local_prepared_refinement(rs_local_domain_handle,uint64_t expected_revision,
      rs_local_prepared_quantum,rs_context_limits,resident_rs_local_prepared_report&,error&,ogi::stop_token={}) noexcept;
  rs_local_refinement_outcome publish_rs_local_prepared_refinement(rs_local_domain_handle,uint64_t expected_revision,
      rs_context_limits,resident_rs_local_prepared_report&,error&,ogi::stop_token={}) noexcept;
  bool discard_rs_local_prepared_refinement(rs_local_domain_handle,resident_rs_local_prepared_report&,error&) noexcept;
  bool inspect_rs_local_prepared_refinement(rs_local_domain_handle,resident_rs_local_prepared_report&,error&) const noexcept;
  bool fork_rs_local_domain(const char*,const char*,rs_local_fork_request,rs_chart_persistence_limits,uint64_t&,
      rs_local_domain_handle&,resident_rs_local_fork_report&,error&) noexcept;
  bool inspect_rs_local_domain_locus(rs_local_domain_handle,uint64_t,rs_local_locus_metrics&,error&) const noexcept;
  bool inspect_rs_local_domain_locus_member(rs_local_domain_handle,uint64_t,uint64_t,uint64_t&,error&) const noexcept;
  bool rs_local_domain_changed_member_count(rs_local_domain_handle,uint64_t,uint64_t,uint64_t&,error&) const noexcept;
  bool inspect_rs_local_domain_changed_member(rs_local_domain_handle,uint64_t,uint64_t,uint64_t,uint64_t&,error&) const noexcept;
  bool checkpoint_rs_local_domain(rs_local_domain_handle,const char*,rs_chart_persistence_limits,
      resident_rs_local_persistence_report&,error&) noexcept;
  bool restore_rs_local_domain(const char*,const char*,rs_chart_persistence_limits,uint64_t& extra_persistence_work,
      rs_local_domain_handle&,resident_rs_local_persistence_report&,error&) noexcept;
  bool finish_rs_local_domain(const char*,rs_local_domain_handle,rs_fold_handle&,resident_rs_local_domain_report&,error&) noexcept;
  bool drop_rs_local_domain(rs_local_domain_handle,error&) noexcept;
  // Explicit diagnostics charge the live owner's cumulative P allowance.
  // Returned WORK is actual and remains charged on failure.
  bool inspect_rs_local_domain_retirement(rs_local_domain_handle,rs_context_limits,
      resident_rs_local_retirement_report&,error&) noexcept;
  bool lookup_rs_conditional_chart_builder(const char*,rs_conditional_chart_builder_handle&,error&) const noexcept;
  bool add_rs_conditional_chart_builder(rs_conditional_chart_builder_handle,rs_fold_handle,rs_context_limits,
      resident_rs_conditional_builder_report&,error&) noexcept;
  bool inspect_rs_conditional_chart_builder(rs_conditional_chart_builder_handle,
      rs_conditional_chart_metrics&,error&) const noexcept;
  bool inspect_rs_conditional_chart_builder_port(rs_conditional_chart_builder_handle,uint64_t,
      rs_conditional_port_metrics&,error&) const noexcept;
  bool drop_rs_conditional_chart_builder(rs_conditional_chart_builder_handle,error&) noexcept;
  bool begin_rs_conditional_chart_search(const char*,rs_conditional_chart_builder_handle,rs_chart_session_limits,
      rs_conditional_chart_session_handle&,resident_rs_conditional_session_report&,error&) noexcept;
  bool lookup_rs_conditional_chart_session(const char*,rs_conditional_chart_session_handle&,error&) const noexcept;
  bool inspect_rs_conditional_chart_session(rs_conditional_chart_session_handle,
      resident_rs_conditional_session_report&,error&) const noexcept;
  bool inspect_rs_conditional_chart_assignment(rs_conditional_chart_session_handle,rs_conditional_assignment_set,
      uint64_t,rs_conditional_chart_assignment&,error&) const noexcept;
  bool advance_rs_conditional_chart_session(rs_conditional_chart_session_handle,uint64_t,
      resident_rs_conditional_session_report&,error&) noexcept;
  bool advance_rs_conditional_chart_session_parallel(rs_conditional_chart_session_handle,uint64_t,uint32_t,
      resident_rs_conditional_parallel_report&,error&) noexcept;
  bool finish_rs_conditional_chart_session(const char*,rs_conditional_chart_session_handle,rs_fold_handle&,
      resident_rs_conditional_session_report&,error&) noexcept;
  bool drop_rs_conditional_chart_session(rs_conditional_chart_session_handle,error&) noexcept;
  bool checkpoint_rs_conditional_chart_builder(rs_conditional_chart_builder_handle,const char*,
      rs_chart_persistence_limits,resident_rs_conditional_persistence_report&,error&) const noexcept;
  bool restore_rs_conditional_chart_builder(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,size_t,rs_chart_band,const char*,rs_chart_persistence_limits,
      rs_conditional_chart_builder_handle&,resident_rs_conditional_persistence_report&,error&) noexcept;
  bool checkpoint_rs_conditional_chart_session(rs_conditional_chart_session_handle,const char*,
      rs_chart_persistence_limits,resident_rs_conditional_persistence_report&,error&) const noexcept;
  bool restore_rs_conditional_chart_session(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,size_t,rs_chart_band,const char*,rs_chart_persistence_limits,
      rs_conditional_chart_session_handle&,resident_rs_conditional_persistence_report&,error&) noexcept;
  bool begin_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle,uint64_t,uint64_t,
      rs_chart_band,rs_context_limits,resident_rs_conditional_accumulation_report&,error&) noexcept;
  bool continue_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle,uint64_t,
      resident_rs_conditional_accumulation_report&,error&,ogi::stop_token={},rs_conditional_accumulation_trace* = nullptr) noexcept;
  bool inspect_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle,
      rs_conditional_accumulation_info&,error&) const noexcept;
  bool checkpoint_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle,const char*,
      rs_chart_persistence_limits,resident_rs_conditional_accumulation_persistence_report&,error&) const noexcept;
  bool restore_rs_conditional_chart_accumulation(const char*,rs_part_bank_handle,const rs_conditional_port_spec*,size_t,
      rs_chart_band,const char*,rs_chart_persistence_limits,rs_conditional_chart_builder_handle&,
      resident_rs_conditional_accumulation_persistence_report&,error&) noexcept;
  bool begin_rs_chart_session(const char*,rs_part_bank_handle,rs_chart_band,rs_chart_session_limits,
      rs_chart_session_handle&,resident_rs_chart_session_report&,error&) noexcept;
  bool begin_rs_chart_session_parallel(const char*,rs_part_bank_handle,rs_chart_band,rs_chart_session_limits,uint32_t,
      rs_chart_session_handle&,resident_rs_chart_parallel_report&,error&) noexcept;
  bool lookup_rs_chart_session(const char*,rs_chart_session_handle&,error&) const noexcept;
  bool inspect_rs_chart_session(rs_chart_session_handle,resident_rs_chart_session_report&,error&) const noexcept;
  bool advance_rs_chart_session(rs_chart_session_handle,uint64_t,resident_rs_chart_session_report&,error&) noexcept;
  bool advance_rs_chart_session_parallel(rs_chart_session_handle,uint64_t,uint32_t,
      resident_rs_chart_parallel_report&,error&) noexcept;
  bool finish_rs_chart_session(const char*,rs_chart_session_handle,rs_fold_handle&,
      resident_rs_chart_session_report&,error&) noexcept;
  bool drop_rs_chart_session(rs_chart_session_handle,error&) noexcept;
  bool checkpoint_rs_chart_session(rs_chart_session_handle,const char*,rs_chart_persistence_limits,
      resident_rs_chart_persistence_report&,error&) const noexcept;
  bool restore_rs_chart_session(const char*,rs_part_bank_handle,const char*,rs_chart_persistence_limits,
      rs_chart_session_handle&,resident_rs_chart_persistence_report&,error&) noexcept;
  bool begin_rs_chart_builder(const char*,rs_part_bank_handle,rs_chart_band,rs_part_family_limits,
      rs_chart_builder_handle&,resident_rs_chart_builder_report&,error&) noexcept;
  bool lookup_rs_chart_builder(const char*,rs_chart_builder_handle&,error&) const noexcept;
  bool add_rs_chart_builder(rs_chart_builder_handle,rs_fold_handle,rs_context_limits,
      resident_rs_chart_builder_report&,error&) noexcept;
  bool inspect_rs_chart_builder(rs_chart_builder_handle,rs_chart_builder_metrics&,error&) const noexcept;
  bool inspect_rs_chart_builder_port(rs_chart_builder_handle,uint64_t,
      rs_chart_builder_port_metrics&,error&) const noexcept;
  bool drop_rs_chart_builder(rs_chart_builder_handle,error&) noexcept;
  bool begin_rs_chart_builder_search(const char*,rs_chart_builder_handle,rs_chart_session_limits,
      rs_chart_session_handle&,resident_rs_chart_builder_search_report&,error&) noexcept;
  bool checkpoint_rs_chart_builder(rs_chart_builder_handle,const char*,rs_chart_persistence_limits,
      resident_rs_chart_builder_persistence_report&,error&) const noexcept;
  bool restore_rs_chart_builder(const char*,rs_part_bank_handle,const char*,rs_chart_persistence_limits,
      rs_chart_builder_handle&,resident_rs_chart_builder_persistence_report&,error&) noexcept;
  bool create_rs_part_display(const char* destination,rs_fold_handle carrier,uint64_t part_leaves,
      rs_fold_handle source0,rs_fold_handle source1,uint64_t left,uint64_t right,rs_part_family_limits,
      rs_fold_handle&,resident_rs_part_display_report&,error&) noexcept;
  // One exact local-neighborhood sweep within the selected ordered child of
  // the named proper anchor. Trial scoring keeps the fixed outside context;
  // publication owns a whole-verified output, including a retained verified
  // seed on an incomplete stop. This grants no whole-SPR plateau authority.
  rs_local_spr_outcome create_rs_locus_spr(const char*,rs_fold_handle,rs_part_anchor_selector,
      uint64_t slot,rs_local_spr_limits,rs_fold_handle&,resident_rs_locus_spr_report&,error&) noexcept;
  rs_local_spr_outcome create_rs_locus_search(const char*,rs_fold_handle,
      rs_conditional_chart_builder_handle,rs_part_anchor_selector,uint64_t slot,uint64_t seed,
      rs_local_spr_search_limits,rs_fold_handle&,resident_rs_locus_search_report&,error&) noexcept;
  bool begin_rs_local_spr_session(const char*,rs_fold_handle,rs_conditional_chart_builder_handle,
      rs_part_anchor_selector,uint64_t slot,uint64_t seed,rs_local_spr_search_limits,
      rs_local_spr_session_handle&,resident_rs_local_spr_session_report&,error&) noexcept;
  bool lookup_rs_local_spr_session(const char*,rs_local_spr_session_handle&,error&) const noexcept;
  bool advance_rs_local_spr_session(rs_local_spr_session_handle,uint64_t,
      resident_rs_local_spr_session_report&,error&) noexcept;
  bool inspect_rs_local_spr_session(rs_local_spr_session_handle,
      resident_rs_local_spr_session_report&,error&) const noexcept;
  bool finish_rs_local_spr_session(const char*,rs_local_spr_session_handle,rs_fold_handle&,
      resident_rs_local_spr_session_report&,error&) noexcept;
  bool drop_rs_local_spr_session(rs_local_spr_session_handle,error&) noexcept;
  bool checkpoint_rs_local_spr_session(rs_local_spr_session_handle,const char*,rs_spr_persistence_limits,
      resident_rs_local_spr_persistence_report&,error&) noexcept;
  bool restore_rs_local_spr_session(const char*,rs_fold_handle,const char*,rs_spr_persistence_limits,
      rs_local_spr_session_handle&,resident_rs_local_spr_persistence_report&,error&) noexcept;
  rs_local_spr_outcome create_rs_locus_round(const char*,rs_fold_handle,
      rs_conditional_chart_builder_handle,rs_part_anchor_selector,uint64_t slot,uint64_t seed,
      rs_local_spr_search_limits,rs_fold_handle&,resident_rs_locus_round_report&,error&) noexcept;
  rs_local_spr_outcome create_rs_locus_round_protected(const char*,rs_fold_handle,
      rs_conditional_chart_builder_handle,rs_part_anchor_selector,uint64_t slot,uint64_t seed,
      rs_local_spr_search_limits,rs_fold_handle&,resident_rs_locus_round_report&,error&) noexcept;
  // Sampled locus exhaustion is incomplete, never a global SPR plateau.
  rs_local_spr_outcome create_rs_locus_trajectory(const char*,rs_conditional_chart_builder_handle,uint64_t seed,
      rs_locus_trajectory_limits,rs_fold_handle&,resident_rs_locus_trajectory_report&,error&) noexcept;
  // Additive observed entry keeps the original member-function type intact.
  // Both enter the same compiled transaction; observation grants no authority.
  rs_local_spr_outcome create_rs_locus_trajectory_observed(const char*,rs_conditional_chart_builder_handle,uint64_t seed,
      rs_locus_trajectory_limits,rs_fold_handle&,resident_rs_locus_trajectory_report&,error&,
      const rs_locus_trajectory_observer*) noexcept;
  bool create_rs_part_display(const char* destination,rs_fold_handle carrier,rs_part_anchor_selector,
      rs_fold_handle source0,rs_fold_handle source1,uint64_t left,uint64_t right,rs_part_family_limits,
      rs_fold_handle&,resident_rs_part_display_report&,error&) noexcept;
  // cache_right selects the explicit query-local cached BnB path; its checked
  // O(C) rows share existing query/work limits and never fall back on censor.
  // bound_early_cut additionally permits proper tile-prefix pruning at the
  // verified upper bound with a nonnegative remaining-class tail bound of0.
  bool create_rs_part_joint(const char* destination,rs_fold_handle carrier,uint64_t part_leaves,
      rs_fold_handle source0,rs_fold_handle source1,rs_part_family_limits,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_joint_report&,error&) noexcept;
  bool create_rs_part_joint(const char* destination,rs_fold_handle carrier,rs_part_anchor_selector,
      rs_fold_handle source0,rs_fold_handle source1,rs_part_family_limits,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_joint_report&,error&) noexcept;
  // A call-local ordered slice of exactly two or three donors. Source wrappers
  // may retire after this call; the published fixed output owns its topology.
  bool create_rs_part_joint(const char* destination,rs_fold_handle carrier,uint64_t part_leaves,
      const rs_fold_handle* sources,size_t source_count,rs_part_family_limits,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_joint_report&,error&) noexcept;
  bool create_rs_part_joint(const char* destination,rs_fold_handle carrier,rs_part_anchor_selector,
      const rs_fold_handle* sources,size_t source_count,rs_part_family_limits,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_joint_report&,error&) noexcept;
  // One persistent frozen-context family, independent of the sixteen named
  // graph/fold slots. Only begin resolves the current name/cardinality locator;
  // all later work uses the pinned carrier and exact native context members.
  // Adds rebuild under one controller limit with old and staged owners live
  // together. Failure or a validated duplicate preserves version and domain.
  // Sources may retire; returned outputs own topology and pin observations.
  bool begin_rs_part_bank(const char*,rs_fold_handle,rs_part_anchor_selector,rs_part_family_limits,
      rs_part_bank_handle&,resident_rs_part_bank_report&,error&) noexcept;
  // Mode is immutable for this bank. The default overload remains strict;
  // partitioned mode admits alternative ordered root partitions in memory.
  bool begin_rs_part_bank(const char*,rs_fold_handle,rs_part_anchor_selector,rs_part_family_limits,rs_part_bank_mode,
      rs_part_bank_handle&,resident_rs_part_bank_report&,error&) noexcept;
  bool lookup_rs_part_bank(const char*,rs_part_bank_handle&,error&) const noexcept;
  bool inspect_rs_part_bank(rs_part_bank_handle,rs_part_bank_stats&,error&) const noexcept;
  // Copy one current family-owned row. Serial inspection grants no borrowed
  // row lifetime or authority across a later add/retire operation.
  bool inspect_rs_part_bank_partition(rs_part_bank_handle,uint64_t,rs_part_partition_metrics&,error&) const noexcept;
  bool add_rs_part_bank(rs_part_bank_handle,rs_fold_handle,rs_context_limits,
      resident_rs_part_bank_report&,error&) noexcept;
  // Retain a compatible whole-new source even when the primary anchor family
  // is unchanged. Preserve every BEFORE common clade in this declared band;
  // other bands/carrier changes need their own proof. Legacy adds stay held.
  bool add_rs_part_bank_chart(rs_part_bank_handle,rs_fold_handle,uint64_t min_leaves,uint64_t max_leaves,
      rs_context_limits,resident_rs_part_bank_chart_add_report&,error&) noexcept;
  // Sample actual scoped SPR donors on the unchanged carrier, retaining every
  // whole-new source that preserves the current common clades in this band.
  // One completed batch publishes atomically. Any failure rolls back all
  // sources; attempted RNG/work remain diagnostic, next_rng_state is available
  // only on completion. The existing primary-anchor cursor is never changed.
  // Materialized donors are unscored; use chart_optimize for a fresh owned UB.
  bool accumulate_rs_part_bank_chart(rs_part_bank_handle,uint64_t seed,uint64_t max_loci,
      uint64_t draws_per_locus,uint64_t min_leaves,uint64_t max_leaves,rs_context_limits,
      resident_rs_part_bank_accumulate_report&,error&,rs_part_bank_accumulate_trace* =nullptr) noexcept;
  // Opt-in law: sample uniformly within the complete clade-preserving legal
  // pair subset. Loci remain uniformly sampled with replacement. Protect all
  // common band clades and the primary anchor (also its children in STRICT).
  // A local no-preserving-pair result is not an empty locus/global domain.
  // Atomic publication, unscored donors and primary cursor follow the old API.
  bool accumulate_rs_part_bank_chart_preserving(rs_part_bank_handle,uint64_t seed,uint64_t max_loci,
      uint64_t draws_per_locus,uint64_t min_leaves,uint64_t max_leaves,rs_context_limits,
      resident_rs_part_bank_preserving_report&,error&,rs_part_bank_preserving_trace* =nullptr) noexcept;
  // Explicitly create/reset a resident preserving stream without sampling.
  // It binds policy/RNG to this exact current bank basis; PRIMARY metadata is
  // unchanged. Default/PRIMARY checkpoints omit this separate value.
  bool begin_rs_part_bank_accumulation_stream(rs_part_bank_handle,uint64_t seed,uint64_t draws_per_locus,
      uint64_t min_leaves,uint64_t max_leaves,rs_context_limits,
      resident_rs_part_bank_accumulation_stream_report&,error&) noexcept;
  // Passive copied observation, including unconfigured/stale streams. No work,
  // cancellation, allocation, RNG or accounting controls run. Invalid handles
  // leave output unchanged; inspecting never resets/rebinds either cursor.
  bool inspect_rs_part_bank_accumulation_stream(rs_part_bank_handle,
      rs_part_bank_accumulation_info&,error&) const noexcept;
  // Reject absent/stale state before even MAX_LOCI==0. One complete held batch
  // commits both sources and next stream boundary; any failure rolls both back.
  // Read-only/duplicate operations leave a current basis valid, while another
  // actual basis publication requires explicit begin/reset before continuing.
  bool continue_rs_part_bank_accumulation_stream(rs_part_bank_handle,uint64_t max_loci,rs_context_limits,
      resident_rs_part_bank_accumulation_stream_report&,error&,rs_part_bank_preserving_trace* =nullptr) noexcept;
  // Retain the ordered whole donor if either the primary or this exact
  // disjoint secondary family grows. The secondary selector is call-local;
  // legacy add remains primary-only. All staged owners share the same cap.
  bool add_rs_part_bank_pair(rs_part_bank_handle,rs_fold_handle,rs_part_anchor_selector,rs_context_limits,
      resident_rs_part_bank_pair_add_report&,error&) noexcept;
  bool create_rs_part_bank_joint(const char*,rs_part_bank_handle,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_bank_query_report&,error&) noexcept;
  // Generate proposals at this bank's explicit frozen anchor, accumulate useful
  // donors and probe their collective family. Strict adoption rebuilds current
  // context and retains the previous carrier before atomic bank/result publish.
  // On failure both published bank and destination are unchanged.
  bool create_rs_part_bank_round(const char*,rs_part_bank_handle,uint64_t seed,uint64_t draws,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_bank_round_report&,error&) noexcept;
  // Continue only the last successfully published proposal stream at this
  // bank's exact anchor. Cursorless banks require the explicit-seed overload.
  bool create_rs_part_bank_round(const char*,rs_part_bank_handle,uint64_t draws,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_bank_round_report&,error&) noexcept;
  // Uniform over current proper loci in the inclusive band whose two child
  // clades each admit nonidentity SPR. A private PARTITIONED bank and the
  // verified witness publish together. Count0 succeeds without either handle.
  bool create_rs_sampled_round(const char*,const char*,rs_fold_handle,uint64_t seed,uint64_t draws,
      uint64_t min_leaves,uint64_t max_leaves,rs_part_joint_limits,rs_part_bank_handle&,rs_fold_handle&,
      resident_rs_sampled_round_report&,error&) noexcept;
  // Query-only maximal closed-clade carve of this bank's CURRENT resolved
  // carrier. Full ordered contributor grammars supply LB; the frontend U is
  // the explicit simultaneous identity tuple, not an optimized selection.
  rs_scaffold_outcome create_rs_scaffold_bounds(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      rs_context_limits,rs_fold_handle&,resident_rs_scaffold_report&,error&,rs_scaffold_trace* trace=nullptr) noexcept;
  // Coherent optimization of the same current fixed-scaffold language. The
  // mandatory fresh identity is separate from the optional witness allowance;
  // strict gains publish only after owned emission and fresh whole scoring.
  rs_scaffold_outcome create_rs_scaffold_optimize(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t max_extra_witnesses,rs_context_limits,rs_fold_handle&,resident_rs_scaffold_optimize_report&,
      error&,rs_scaffold_trace* trace=nullptr) noexcept;
  // The explicit prefix mode reuses fixed-option responses and bounds complete
  // port prefixes; the original overload remains the exhaustive control.
  rs_scaffold_outcome create_rs_scaffold_optimize(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t max_extra_witnesses,rs_scaffold_search_mode,rs_context_limits,rs_fold_handle&,
      resident_rs_scaffold_optimize_report&,error&,rs_scaffold_trace* trace=nullptr) noexcept;
  // The common-band chart includes nested clades and returns bounds plus a
  // freshly verified identity. It does not optimize nested port choices.
  rs_scaffold_outcome create_rs_chart_bounds(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      rs_context_limits,rs_fold_handle&,resident_rs_chart_report&,error&,rs_chart_trace* trace=nullptr) noexcept;
  // Prefix LB and the returned fresh GLOBAL identity have distinct scopes.
  // A nonidentity prefix need not contain that point; this performs no search.
  rs_scaffold_outcome create_rs_chart_prefix_bounds(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t prefix_count,uint64_t prefix_ordinal,rs_context_limits,rs_fold_handle&,
      resident_rs_chart_prefix_report&,error&,rs_chart_prefix_trace* trace=nullptr) noexcept;
  // Complete a parent proof, then bound its immediate raw siblings on one
  // chart. Only all siblings authorize a split bound; the point stays GLOBAL.
  rs_scaffold_outcome create_rs_chart_prefix_fanout(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t parent_count,uint64_t parent_ordinal,uint64_t max_children,rs_context_limits,rs_fold_handle&,
      resident_rs_chart_fanout_report&,error&,rs_chart_fanout_trace* trace=nullptr) noexcept;
  // Coherent nested DFS on one immutable finite chart; whole-verified strict
  // improvements alone replace the owned incumbent. No ensemble is persisted.
  rs_scaffold_outcome create_rs_chart_optimize(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t max_prefixes,uint64_t max_extra_witnesses,rs_context_limits,rs_fold_handle&,
      resident_rs_chart_optimize_report&,error&,rs_chart_optimize_trace* trace=nullptr) noexcept;
  // Serial current-locus search. Each local family retires before the next
  // selection. One allowance returns a verified seed/current checkpoint on a
  // resource, cancellation or configured-round stop; only the final fold is
  // public. Invalid requests/failures publish nothing. The full form starts
  // a new lineage, even when its source owns a prior search cursor.
  rs_sampled_search_outcome create_rs_sampled_search(const char*,rs_fold_handle,uint64_t seed,uint64_t max_rounds,
      uint64_t draws,uint64_t min_leaves,uint64_t max_leaves,rs_part_joint_limits,rs_fold_handle&,
      resident_rs_sampled_search_report&,error&) noexcept;
  // Continue an owned completed-boundary cursor without consuming its source.
  // A NEW invocation allowance and fresh whole verification apply. The saved
  // semantic policy/ceilings remain fixed; current/call limits only narrow it.
  rs_sampled_search_outcome create_rs_sampled_search(const char*,rs_fold_handle,uint64_t max_rounds,
      rs_context_limits,rs_fold_handle&,resident_rs_sampled_search_report&,error&) noexcept;
  // Explicit one-PB search envelope. Plain rs_checkpoint remains unchanged.
  bool checkpoint_rs_sampled_search(rs_fold_handle,const char*,rs_checkpoint_limits,
      resident_rs_search_checkpoint_report&,error&) noexcept;
  bool restore_rs_sampled_search(const char*,const char*,rs_checkpoint_limits,
      rs_fold_handle&,resident_rs_search_restore_report&,error&) noexcept;
  // Simultaneous product of this bank and a disjoint second clade
  // on its carrier, using ONLY the bank's retained ordered contributors. The
  // second family is call-local and shares the existing controller ceiling.
  // Optional BnB conditions a private working carrier per A choice; RIGHT
  // caching is local to each B solver, with optional tile-prefix cutoff.
  bool create_rs_part_bank_joint(const char*,rs_part_bank_handle,rs_part_anchor_selector,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_bank_pair_report&,error&) noexcept;
  // Three pairwise-disjoint proper anchors on the same original carrier.
  // Only exhaustive search is admitted; secondary families are query-local.
  bool create_rs_part_bank_joint(const char*,rs_part_bank_handle,rs_part_anchor_selector,rs_part_anchor_selector,
      rs_part_joint_limits,rs_fold_handle&,resident_rs_part_bank_triple_report&,error&) noexcept;
  // Uncached C BnB per fixed original A/B prefix; no global UB import. Each C
  // solver freshly verifies its whole seed and every strict incumbent. Final
  // ownership comes from a freshly verified ORIGINAL simultaneous triple.
  bool create_rs_part_bank_triple_bnb(const char*,rs_part_bank_handle,rs_part_anchor_selector,rs_part_anchor_selector,
      rs_part_joint_limits,rs_fold_handle&,resident_rs_part_bank_triple_bnb_report&,error&) noexcept;
  // One source-owned global whole incumbent, complete current-C bounds, and
  // strict ORIGINAL triple whole witnesses. Old local-C entry is unchanged.
  bool create_rs_part_bank_triple_global_bnb(const char*,rs_part_bank_handle,rs_part_anchor_selector,rs_part_anchor_selector,
      rs_context_limits,rs_fold_handle&,resident_rs_part_bank_triple_global_report&,error&) noexcept;
  bool retire_rs_part_bank(rs_part_bank_handle,error&) noexcept;
  // Concrete bank persistence BETWEEN synchronous operations: strict uses
  // version1 and partitioned version2, including an identity-only family. This
  // retains the complete frozen carrier and ordered resident donors; their
  // primary-contributor pins can be a subset after a secondary-aware add. It
  // does not resume an in-flight search. Output publication never replaces a
  // caller file. Restore stages privately, verifies the complete family, and
  // publishes one fresh handle retaining the saved topology mode.
  bool checkpoint_rs_part_bank(rs_part_bank_handle,const char*,rs_checkpoint_limits,
      resident_rs_part_bank_checkpoint_report&,error&) noexcept;
  // Opt-in format3 retains the committed between-round cursor; the overload
  // above retains byte-compatible family-only format1/2 without a cursor.
  // Format4 instead saves the configured/current accumulation boundary and
  // the independent PRIMARY cursor, when present. A begin-only stream is
  // valid. Restore checks every source before installing the declared state;
  // the next call receives a fresh bounded allowance, not in-flight work.
  bool checkpoint_rs_part_bank(rs_part_bank_handle,const char*,rs_part_bank_checkpoint_policy,rs_checkpoint_limits,
      resident_rs_part_bank_checkpoint_report&,error&) noexcept;
  bool restore_rs_part_bank(const char*,const char*,rs_checkpoint_limits,
      rs_part_bank_handle&,resident_rs_part_bank_restore_report&,error&) noexcept;
  bool create_rs_context_optimized(const char* destination,rs_fold_handle carrier,uint64_t cut,
      rs_fold_handle grammar,uint64_t root_partition,uint64_t root_slot,rs_joint_limits,
      rs_fold_handle&,resident_rs_context_optimize_report&,error&) noexcept;
  bool rs_checkpoint(rs_fold_handle source,const char* path,rs_checkpoint_limits,
      resident_rs_checkpoint_report&,error&) noexcept;
  // Full-grammar per-class relaxation over a typed immutable fold. Query rows
  // and scratch retire before return; only a complete aggregate is published.
  // This is neither a feasible witness score nor a joint grammar optimum.
  bool rs_envelopes(rs_fold_handle,rs_envelope_limits,resident_rs_envelopes_report&,error&) noexcept;
  // One canonical local cut in a fixed carrier; real root and leaves are
  // allowed. The temporary owned response and private scratch retire before
  // return. Only complete fixed-carrier/identity aggregates are returned.
  bool rs_context(rs_fold_handle,uint64_t cut,rs_context_limits,resident_rs_context_report&,error&) noexcept;
  // Context preparation and the selected ROOT-slot class relaxation share one
  // work cap. Results contain aggregates only, never an adopted witness.
  bool rs_context_envelopes(rs_fold_handle carrier,uint64_t cut,rs_fold_handle grammar,
      uint64_t root_partition,uint64_t root_slot,rs_envelope_limits,
      resident_rs_context_envelopes_report&,error&) noexcept;
  // Explicit finite completed-packet best checkpoint on an actual SPR-eligible
  // loaded/sampled/Fitch/imported TREE. Source stays immutable; fragments defer.
  // Reserve controller, each lane WORK/SCORE, private MAIN and OUTPUT limits
  // before work. Only replay+independent exact Fitch-verified improving trees
  // publish atomically. A successful fence without improvement publishes
  // nothing and leaves result unchanged; it never substitutes the baseline.
  // Native error/cancellation before the fence publishes nothing. Verification
  // is a separately bounded synchronous phase, not an interrupted kernel.
  // Options may alias a previous copied report: copy before resetting it.
  // Optional support_cache_rows is explicit0..16/default0; positive requests
  // require index scoring. Report actual selected rows/read/copy cost separately.
  // max_scan_ns is soft at packet boundaries and excludes independent replay/
  // verification. A zero packet limit requires a positive soft budget.
  // Final assignment honors workspace G/V lanes (1..64); 1/1 retains serial.
  // G>1 requires transition_journal. Fully joined phases reuse SCORE roots;
  // lanes above workers reserve additional score_bytes limits before scanning.
  bool spr_checkpoint(const char* destination,object_handle source,const spr_checkpoint_options&,
                      object_handle& result,resident_spr_checkpoint_report&,error&) noexcept;
  // One-shot 1..4 independent retained-SPR trajectories from sampled/Fitch
  // trees or anchored fragments, followed by assigned exact-verified owners
  // PREFIX_0.._3. EACH fragment input remains anchored_fragment, including
  // empty-UA/mixed/repeated/re-SPR inputs; ordinary inputs produce fitch_tree.
  // Fragment outputs do not gain complete-tree/ordinary-merge permissions;
  // only merge_clade can publish a checked whole-DAG clade substitution.
  // Prefix is an identifier1..61; IDs are checked start+i; trials1..8 counts
  // VALID proposals, with all-trial capacity including rollback tombstones.
  // Sources may repeat; graph-based initialization proves actual eligibility
  // with each source's frozen UA. Local search caps bound the ORIGINAL input;
  // nonbinary nonsuppression can grow live results under global graph caps.
  // Full workspace reservations + controller + count*(working+output LIMIT)
  // are checked before allocation. Working owns topology/compact projection;
  // the same output LIMIT serves direct-score scratch then assigned output.
  // ONE joined executor runs direct/stream search then compact/point Fitch.
  // Final assignment score/UA must equal the retained final optimum. Initial
  // and final optima are NOT original endpoint mutation counts; final native
  // reassignment.source_score describes the unassigned working projection.
  // Join/drain, final stop gate, then publish ALL or destroy ALL including
  // successful siblings. Entire caller array stays unchanged on any failure.
  // Reports reset before preflight and copy values, not native owner pointers.
  // Sources/run science/views stay unchanged; admitted main history may rise.
  // Published outputs survive source drop; temporary owners do not escape.
  bool spr_trees(const char* prefix, const object_handle* sources, size_t count,
                 uint64_t seed, uint64_t start, uint64_t trials,
                 object_handle (&outputs)[4], resident_spr_report&, error&) noexcept;
  // Select count1..4 minimum-record source views, copy only their mutable
  // topology into private working trees, then run the SAME retained random
  // SPR/final assigned Fitch pipeline. sample_seed and SPR seed are distinct;
  // IDs start+i match across selection/search. Source is a complete ordinary
  // DAG/tree, never an anchored_fragment. Global bounds apply to source;
  // search bounds apply to each selected tree. The actual UA stays fixed.
  // One executor/controller serves selection, search and final assignment.
  // Views/plan/sampler retire after working initialization; source survives all
  // working borrowers through assignment/cleanup. No initial graph projection
  // is published; final Fitch and fresh owned full verification remain required.
  // Same ALL/NONE publication, full held quotas, stop boundaries and ABA as
  // spr_trees; old API/schema/RNG unchanged. Reports hold no borrowed pointers.
  // New phase timers and runtime prepare are nested in common.prepare_ns;
  // common.seed is the SPR seed, not sample_seed.
  bool spr_min_trees(const char* prefix, object_handle source, uint64_t sample_seed,
                     uint64_t spr_seed, uint64_t start, size_t count, uint64_t trials,
                     object_handle (&outputs)[4], resident_minimum_spr_report&, error&) noexcept;
  // Complete deterministic radius-neighborhood search on minimum source views.
  // Every emitted pair (including invalid/no-op pairs) consumes pair_cap. Only
  // a COMPLETE scan may replay the strict lowest score, lex(src,dst) on ties.
  // Cap/cancel/error cannot publish a prefix best. Plan pair_cap+1 tentative
  // graft slots, not accepted moves; inactive rollback history remains charged.
  // Uses the same private view/working/final-assignment transaction above, but
  // has no random SPR seed, trial journal or RNG observations. The full native
  // candidate journal retires with the controller; reports copy only aggregates.
  bool spr_min_best_trees(const char* prefix, object_handle source, uint64_t sample_seed,
                          uint64_t start, size_t count, uint64_t radius, uint64_t pair_cap,
                          object_handle (&outputs)[4], resident_minimum_best_spr_report&,
                          error&) noexcept;
  // Repeat COMPLETE radius-best epochs on each one privately initialized
  // topology. Complete no-improvement means converged; a committed last allowed
  // epoch means successful bounded progress/epoch_limit_reached, not converged.
  // Plan max_epochs*(pair_cap+1) stable graft slots and both charged journals.
  // Native failure preserves prior private commits/current-epoch baseline;
  // resident failure publishes NONE. Minimum selection and fresh final assigned
  // output occur ONCE each, with final score/UA independently checked. Reports
  // copy aggregates/last epoch only, never borrowed dynamic record pointers.
  bool spr_min_descent_trees(const char* prefix, object_handle source, uint64_t sample_seed,
                             uint64_t start, size_t count, uint64_t radius, uint64_t pair_cap,
                             uint64_t max_epochs, object_handle (&outputs)[4],
                             resident_minimum_descent_spr_report&, error&) noexcept;
  // One private seeded-once accumulator, 1..2 frozen canonical generations.
  // Each round uses IDs round*count+i, assigns/verifies ALL baselines before
  // ordered ingestion, then reuses the SAME output budgets for descent and
  // assigned strict endpoints only. Baseline-first differs from reference
  // alternative-first chronology. Initial and post-round snapshots are fresh
  // fully validated graphs; no raw-BASE/cached normalization authority exists.
  // All private borrowers retire before the one generation budget is reused.
  // Only the final merged_result enters ONE public slot; every failure destroys
  // the real private accepted prefix and preserves result/public science.
  bool spr_min_feedback(const char* destination, object_handle base, uint64_t sample_seed,
                         size_t count, uint64_t radius, uint64_t pair_cap,
                         uint64_t max_epochs, uint64_t rounds, object_handle& result,
                         resident_minimum_feedback_report&, error&) noexcept;
  // Collect COMPLETE strict-profitable move records on ONE frozen baseline,
  // rank by (score,src,dst), then independently replay/assign/rollback each rank.
  // Equivalent output topologies are NOT deduplicated. All eligible rows verify
  // and resolve their trial tokens before any rank ingestion. One assigned
  // budget per trajectory serves every rank; old feedback/descent stays exact.
  bool spr_min_collect(const char* destination, object_handle base, uint64_t sample_seed,
                        size_t count, uint64_t radius, uint64_t pair_cap,
                        uint64_t max_moves, uint64_t rounds, object_handle& result,
                        resident_minimum_collect_report&, error&) noexcept;
  // Joined 1..4 independently owned assigned outputs from sampled/Fitch trees
  // or anchored fragments. Each fragment output preserves anchored_fragment,
  // including empty-UA fragments; every ordinary output is fitch_tree. Mixed
  // batches and repeated assignment never grant complete-tree permissions to
  // a fragment. Each actual source UA remains fixed in its own imported store.
  // Names are copied before effects; sources may repeat. Serial initialization
  // validates the actual tree with its frozen UA boundary using one transient
  // controller budget, then fitch_batch reuses that budget. Each output gets a
  // distinct private output LIMIT, including DP/verification scratch. Admission
  // adds controller + count*output LIMIT to the complete workspace reservation.
  // ALL verified outputs publish together, or ALL staged outputs are destroyed,
  // even native successful siblings. Sources/run science/views are unchanged.
  // The four caller handles remain unchanged on ANY failure; success writes
  // only the first count. Report resets before preflight and retains real work,
  // including successful-but-discarded sibling status/peaks. Admitted failures
  // can increase historical main descriptor-allocation/peak counters; current
  // charges/quota are released, not those historical observations rolled back.
  bool fitch_trees(const resident_fitch_request*, size_t count,
                   object_handle (&outputs)[4], resident_fitch_report&, error&) noexcept;
  // Merge 1..4 ordered current graph projections into ONE new merged_result.
  // Complete graph kinds may enter, never anchored fragments; native add still
  // enforces complete ordinary
  // reference-UA inputs, identical reference bytes and compatible sample
  // identities/universe/genomes. Repeated arguments contribute once each, not
  // a prior merged result's original occurrence ancestry. Snapshot is the
  // canonical scientific projection, not an archival or commutative merge.
  // Native add/snapshot and final validate_semantics are entirely SERIAL under
  // private merge/output LIMITs, admitted in addition to full workspace quotas.
  // The temporary merger outlives snapshot/validation, then is always retired.
  // Any failed add poisons it; ANY failure discards all private staged state,
  // preserves the caller handle and sources/run science/views, and publishes
  // nothing. Report resets before preflight and retains the real attempted
  // prefix/metrics; main descriptor allocation/peak history can still increase.
  // Cancellation is checked after cheap admission/before initialization and at
  // add/snapshot/validation/publication boundaries, never inside these kernels.
  bool merge_graphs(const char* destination, const object_handle* sources,
                    size_t count, object_handle&, resident_merge_report&, error&) noexcept;
  // Opt-in independent private preparation on the existing pool. Exact source
  // handles share ONE preparation within this call; EVERY ordered argument is
  // imported once. All preparations must succeed before any import. Temporary
  // borrowers retire before the same snapshot/validation/ALL-NONE publication
  // tail as merge_graphs. Held admission adds controller+unique preparation
  // LIMITs; the old serial API/default/schema is unchanged.
  // Typed input handles may borrow report storage and are staged before reset.
  // Result must not overlap report; that incompatible output alias is rejected
  // with invalid_graph before any report/result/workspace writes. External
  // result/input aliasing remains allowed.
  bool merge_graphs_prepared(const char* destination, const object_handle* sources,
                             size_t count, object_handle&, resident_prepared_merge_report&, error&) noexcept;
  // Explicit structural scope consumes source-local labels as well as genomes.
  // The old overload remains genomes_only. Invalid scope rejects before reset
  // or input interpretation; nested native reports record actual scope/work.
  bool merge_graphs_prepared(const char* destination, const object_handle* sources,
                             size_t count, merge_preparation_scope, object_handle&,
                             resident_prepared_merge_report&, error&) noexcept;
  // Enrich one complete BASE with 1..3 ordered anchored_fragment inputs.
  // Ingest BASE ordinarily, then attach each fragment to ALL existing matching
  // child-clade contexts through add_fragment_contexts. The boundary reconstructs
  // fragment absolute genomes; it does not restrict matching parent genomes.
  // EACH call freezes its current canonical prefix: later fragments see earlier
  // new contexts, never the reverse. Order can change science; no-match fails
  // immediately, with no future rescue or retroactive attachment. Repeats are
  // legal and contribute local occurrences once per ingestion.
  // Native proper-subset/identity/genome/reference/branching checks remain in the
  // fragment ingestions, with no UA fallback, atlas or retained orphan queue.
  // One temporary merger, ONE snapshot/full validation and one merged_result;
  // admit full workspace reservations plus merge/output LIMITs, NO controller.
  // Copy all valid requests before report reset, resolve ALL cheap checks before
  // initialization. Invalid pointer/arity rejects without indexing or count+1;
  // report.count is zero then, otherwise 1+count. Inputs0 BASE/1..count fragments;
  // report.added counts successful ingestions, later rows stay unattempted. Native
  // graphs_added counts only BASE; separate fragment counters describe local
  // work/history, never complete-input UA/outside occurrences. Execution remains
  // SERIAL1, with synchronous phase stop gates. Any failure discards staged
  // state and preserves result/names/source science/run views, retaining the
  // copied attempted-prefix metrics. MAIN descriptor history may increase.
  // Success owns every projected byte and survives ALL input drops. BASE is
  // passed by value; report/result/name storage is otherwise distinct.
  bool merge_fragments(const char* destination, object_handle base,
                       const object_handle* fragments, size_t count,
                       object_handle& result, resident_merge_report&, error&) noexcept;
  // Count1 compatibility delegate; report/input/response semantics unchanged.
  bool merge_fragment(const char* destination, object_handle base,
                      object_handle fragment, object_handle& result,
                      resident_merge_report&, error&) noexcept;
  // Distinct request-final-context mode: stage ALL 1..3 fragments before
  // attaching any root to one final prefix. Existing ordered APIs are unchanged.
  // One BASE/merger/snapshot/validation/owned output, same global admission and
  // synchronous stop gates, no controller/atlas/intermediate quota. All cheap
  // inputs are checked before native initialization. Failures publish nothing.
  // Common input attempted means stage-attempted; added means ROOT fully attached,
  // not batch/publication success. add_ns sums active stage+attach work without
  // waiting. Common added is BASE success plus attached roots. Native rows retain
  // all-staged/partially-attached work, problems and separate batch completion.
  // Output survives ALL inputs; source/run views and normal ABA rules hold.
  bool merge_fragments_final(const char* destination, object_handle base,
                             const object_handle* fragments, size_t count,
                             object_handle& result, resident_fragment_final_report&,
                             error&) noexcept;
  // Explicit structural anchored preparation on the existing pool, then the
  // SAME request-final transaction. Exact fragment handles share preparation;
  // EACH ordered occurrence stages. ALL jobs join before ANY fragment stage,
  // all stages precede the final prefix, and borrowers retire before snapshot.
  // Invalid result/report overlap rejects before writes. Input handles/name
  // may borrow report storage and are captured before reset. Old APIs/wires stay.
  bool merge_fragments_final_prepared(const char* destination, object_handle base,
                                      const object_handle* fragments, size_t count,
                                      object_handle&, resident_fragment_prepared_final_report&,
                                      error&) noexcept;
  // Direct closed-descendant DAG merge-back; DONOR is ordinary/reference-UA,
  // not an anchored fragment. No intermediate graph/controller/atlas quota.
  // Full donor semantic validation and selection are charged to the merge
  // budget/stage time. Common row1 reports stage/attachment, not publication.
  // BASE and DONOR may alias; one owned output survives both source drops.
  bool merge_subdag(const char* destination, object_handle base, object_handle donor,
                    uint64_t source_edge, object_handle& result,
                    resident_subdag_merge_report&, error&) noexcept;
  // Distinct bounded request-final mode: all selected local DAGs stage before
  // any root attaches, with validation reused per immutable donor within this
  // call only. All cheap inputs are copied/checked before one BASE/merger/output
  // transaction. Common input rows map to requests, including repeated donors;
  // add_ns is active stage+attach, added means fully attached root, not staged.
  bool merge_subdags_final(const char* destination, object_handle base,
                           const resident_subdag_request*, size_t count,
                           object_handle& result, resident_subdag_final_report&,
                           error&) noexcept;
  // Opt-in parallel selected-DAG preparation on the same request-final
  // transaction. Exact handle+edge repeats share a job; ALL logical requests
  // stage before ONE final prefix. BASE is seeded first; all jobs join before
  // any selected stage. Artifacts/runtime retire before snapshot allocation.
  // Positive merge_donor_bytes first joins D exact-donor preparations on that
  // same pool; U then borrows those projections until integration completes.
  // Alias requests/name are staged before reset; result/report overlap rejects
  // before any writes. Outer failures preserve result and publish no output.
  bool merge_subdags_final_prepared(const char* destination, object_handle base,
                                    const resident_subdag_request*, size_t count,
                                    object_handle&, resident_subdag_prepared_final_report&,
                                    error&) noexcept;
  // Optional counts-only diagnostics: one BASE prefix, each unique preparation
  // queried before ANY logical stage. No request is filtered or reordered.
  bool merge_subdags_final_prepared(const char* destination, object_handle base,
                                    const resident_subdag_request*, size_t count,
                                    const subdag_novelty_options&, object_handle&,
                                    resident_subdag_prepared_final_report&, error&) noexcept;
  // One independently named private merger; no BASE/DONOR graph is retained.
  // All limits/current bytes participate in ordinary workspace admissions.
  // Cheap preflight preserves the owner; accepted native failures poison it.
  bool begin_merger(const char* name, object_handle base, merger_handle&,
                    resident_merger_begin_report&, error&) noexcept;
  bool lookup_merger(const char* name, merger_handle&, error&) const noexcept;
  bool inspect_merger(merger_handle, merger_stats&, error&) const noexcept;
  bool stage_merger(merger_handle, object_handle donor, uint64_t source_edge,
                    resident_merger_stage_report&, error&) noexcept;
  // Stage an explicitly tagged compact anchored TREE, including an empty fixed
  // UA boundary. Native validation imports that boundary for local projection,
  // not context filtering. No source pointer, output or extra LIMIT is retained.
  bool stage_merger_fragment(merger_handle, object_handle source,
                             resident_merger_fragment_report&, error&) noexcept;
  // Add ONE complete ordinary projection, not a selected fragment or imported
  // occurrence ancestry. Native mutation-authoritative source-cache policy is
  // preserved; no source pointer, output, extra LIMIT or root intent is retained.
  bool add_merger(merger_handle, object_handle source,
                  resident_merger_add_report&, error&) noexcept;
  // Independent private preparation, then ordered PUBLIC imports into this
  // usable owner (including dirty/WAITING). No slot/output/reseed/reconcile.
  // Typed handles may borrow report storage: stage before reset. Zero-import
  // failures preserve native history/phase/intents; actual imports can retain
  // prefixes/poison on failure. Donors may retire after all borrows join/return.
  bool add_merger_prepared(merger_handle, const object_handle* sources, size_t count,
                           resident_merger_prepared_add_report&, error&) noexcept;
  // Same public-prefix/WAITING contract with explicit private preparation scope.
  // The old overload remains genomes_only; invalid scope changes no report or
  // owner state and does not interpret the requested input span.
  bool add_merger_prepared(merger_handle, const object_handle* sources, size_t count,
                           merge_preparation_scope, resident_merger_prepared_add_report&, error&) noexcept;
  // READY-only one-batch collection into the CURRENT retained complete DAG.
  // Baseline/rank accepted prefixes survive failure; callers explicitly publish
  // or reconcile afterwards. No BASE/source handle or graph slot is acquired.
  bool collect_merger(merger_handle, uint64_t sample_seed, uint64_t start, size_t count,
                       uint64_t radius, uint64_t pair_cap, uint64_t max_moves,
                       resident_merger_collect_report&, error&) noexcept;
  // Explicit acceptance applies to THIS call only. The overload above remains
  // strict-profitable; nonworsening additionally retains equal-score records.
  bool collect_merger(merger_handle, uint64_t sample_seed, uint64_t start, size_t count,
                       uint64_t radius, uint64_t pair_cap, uint64_t max_moves,
                       radius_spr_collect_acceptance,
                       resident_merger_collect_report&, error&) noexcept;
  // Complete strict ALL-record collection from one CURRENT minimum source.
  // No K cap or new graph slot: baseline FIRST, then traversal ordinal and
  // logical-row ordered verified imports. Public prefixes survive failure;
  // native poison may occur even when the failing import adds zero records.
  bool collect_merger_all(merger_handle, uint64_t sample_seed, uint64_t start, size_t count,
                           uint64_t radius, uint64_t pair_cap,
                           resident_merger_collect_all_report&, error&) noexcept;
  // COUNT/MAX_ROUNDS/PATIENCE1..4; fixed seed and checked contiguous round IDs.
  // All inputs are by value (including values borrowed from a previous report).
  // No extra snapshot or output publication; accepted PUBLIC prefixes survive
  // later failure. A round is attempted when its ALL call is entered, even if
  // that call rejects before its source preparation; only success observes an
  // objective/updates idle. Patience has priority over the last round limit.
  bool collect_merger_all_rounds(merger_handle, uint64_t sample_seed, uint64_t start, size_t count,
                                  uint64_t radius, uint64_t pair_cap,
                                  uint64_t max_rounds, uint64_t patience,
                                  resident_merger_collect_rounds_report&, error&) noexcept;
  // Explicit anchored TREE donors only; preserve each actual fixed UA, including
  // empty boundaries. Stage 1..4 handles before resetting an aliased report.
  // Complete strict ALL scans and fresh total+UA barriers precede rollback-all /
  // ordered add_fragment_contexts into ALL matching child-clade contexts, never
  // a parent-genome filter. Local improvement is not global improvement.
  // No minimum sampling, source snapshot, new graph slot or implicit publication.
  // Public prefixes/native poison survive failure; donors may drop after this
  // joined call returns, before explicit retained publication.
  bool collect_merger_fragments_all(merger_handle, const object_handle* fragments, size_t count,
                                     uint64_t start, uint64_t radius, uint64_t pair_cap,
                                     resident_merger_fragments_all_report&, error&) noexcept;
  // Optional positive novelty penalty: query the call-entry CURRENT partition
  // prefix after fresh Fitch verification, then keep gain > penalty*novel.
  // Default0 bypasses capture/query/reservation entirely; baseline FIRST and
  // directed traversal counts/order remain unchanged. Checked cost overflow or
  // query failure rolls back ALL current-ordinal trials before returning; prior
  // public prefixes survive. Options/handles may borrow the previous report.
  bool collect_merger_fragments_all(merger_handle, const object_handle* fragments, size_t count,
                                     uint64_t start, uint64_t radius, uint64_t pair_cap,
                                     const all_novelty_options&,
                                     resident_merger_fragments_all_report&, error&) noexcept;
  // Automatic source selection/routing over ALREADY assigned Fitch TREEs.
  // Whole/root/empty fallback uses the SAME tree, never CURRENT resampling.
  // Proper clades retain their actual parent boundary. No public temporary
  // handles/slots or output publication; actual PUBLIC prefixes survive errors.
  bool collect_merger_auto_all(merger_handle, const object_handle* trees, size_t count,
                                uint64_t start, const automatic_clade_options&,
                                resident_merger_auto_all_report&, error&) noexcept;
  // Complete explicit-delta-domain weighted bestK over the SAME selected TREE.
  // Both options/handles stage before reset. selection.novelty must be disabled;
  // signed coefficients belong only to weighted options. Baselines import FIRST,
  // then ALL rows finish evaluation/trim before any candidate add. Query the
  // frozen call-entry prefix only when novelty_coefficient!=0. Fresh TOTAL+UA /
  // ALL rollback barriers apply during evaluation and selected replay. Cost<0
  // by default; explicit reference_nodes uses cost<=0. Checked arithmetic
  // failure keeps baseline prefix, while later selected
  // import failure retains its real public prefix/poison. No parsimony3K pretrim.
  bool collect_merger_auto_best(merger_handle, const object_handle* trees, size_t count,
                                 uint64_t start, const automatic_clade_options& selection,
                                 const weighted_collect_options&,
                                 resident_merger_auto_best_report&, error&) noexcept;
  // Fixed-source DOUBLING radii2,4,8,...<=2*real-root depth. selection.radius must2;
  // No re-selection/extraction. Default refresh_whole=false takes no CURRENT
  // snapshot/resample or extra reservation. Opt-in refresh uses one explicit
  // shared SOURCE limit; only actual refresh replaces whole WORK/TREE bindings.
  // Both options/handles stage before reset. QUERY/runtime survive all stages;
  // every active radius repeats real baseline imports and
  // captures a fresh CURRENT novelty prefix before them. Stage-limit completion
  // is not convergence. Earlier PUBLIC prefixes survive later errors.
  bool collect_merger_auto_radii(merger_handle, const object_handle* trees, size_t count,
                                  uint64_t start, const automatic_clade_options& selection,
                                  const weighted_radius_options&,
                                  resident_merger_auto_radii_report&, error&) noexcept;
  // Each iteration samples private CURRENT TREEs in the configured domain,
  // assigns fresh Fitch genomes, then runs the existing automatic ladder.
  // Each radius imports accepted alternatives before assigning/importing its
  // baseline, then refreshes CURRENT when eligible. Read-only fixed-UA TOTAL/
  // UA controls precede scans. Errors retain actual ALT/baseline prefixes;
  // direct assigned-TREE collectors retain their baseline-FIRST contract.
  // The configured ORIGINAL objective is observed only after whole iteration
  // success: rawDP for minimum_records, minimum fresh full Fitch for ALL-source
  // sampling, and the selected weight/RF objective for their domains.
  // Fixed sample IDs occupy I*S*COUNT; selection.iteration
  // advances from its copied base. No registry slots, drift or continuation
  // across sources. Weighted best shortlists each complete scan by raw score:
  // K before generation at node coefficient0, otherwise3K before novelty/cost.
  // Stable native ties are (score,src,dst,candidate_index); reference raw-score
  // ties are unspecified. Options may alias the previous report.operation.
  bool collect_merger_auto_rounds(merger_handle, uint64_t start, size_t count,
                                   const automatic_round_options&,
                                   resident_merger_auto_rounds_report&, error&) noexcept;
  // COUNT1/I/P1..4; sample IDs start+i*(A+1), followed by A alternative IDs.
  // ORIGINAL source objective patience is distinct from full candidate Fitch.
  // The keyed xorshift/unbiased stream continues across iterations. Native
  // no-op filtering/RNG differ from larch2; public prefixes survive failure.
  bool collect_merger_random_rounds(merger_handle, uint64_t start,
      const random_round_options&, resident_merger_random_rounds_report&, error&) noexcept;
  // COUNT1; bind MERGE identity/revision, fixed TOTAL/start and every option
  // except rounds.max_iterations, the actual per-call cap1..4. Check the full
  // TOTAL ID/attempt/carry windows before work; no TOTAL-sized storage exists.
  // The single native RNG stream, original objective and patience cross chunks.
  // Cheap rejection preserves state; admitted failure stores a terminal actual
  // prefix. Reset caller-owned state explicitly to begin a new run.
  bool collect_merger_random_chunk(merger_handle, uint64_t start,
      const random_run_options&, random_run_state&, resident_merger_random_chunk_report&, error&) noexcept;
  // Admitted begin replaces the other owned optimizer cursor, including an
  // admitted failure; cheap rejection preserves it. Begin respects the supplied
  // cap(default1). Step sets cap1..4; no TREE/WORK/pool survives a call.
  bool begin_merger_random(merger_handle, uint64_t start, const random_run_options&,
      resident_merger_random_chunk_report&, error&) noexcept;
  bool step_merger_random(merger_handle, uint64_t chunk,
      resident_merger_random_chunk_report&, error&) noexcept;
  bool inspect_merger_random(merger_handle, resident_merger_random_status_report&, error&) const noexcept;
  // Opt-in bounded fresh whole-CURRENT drift attempts at patience, only with another
  // ordinary iteration available. Drift IDs follow the full I*S*COUNT normal
  // window: start+I*S*COUNT+(iteration*A+attempt)*COUNT+row; check I*(S+A)*COUNT.
  // Each noescape attempt retains additions and resamples fresh CURRENT, up to
  // A=max_attempts; each source starts a new native RNG/budget/cooling binding.
  // A1 preserves the original IDs and trajectory. Global rawDP must strictly
  // decrease from fresh drift entry to the real post-probe before idle resets;
  // best is retained. New sources start new native RNG/budget trajectories.
  // Both options may alias the previous report; disabled policy ignores its
  // geometry and adds no ID/LIMIT/probe work to the original107 path.
  bool collect_merger_auto_rounds(merger_handle, uint64_t start, size_t count,
                                   const automatic_round_options&, const automatic_drift_options&,
                                   resident_merger_auto_drift_report&, error&) noexcept;
  // Bind once to MERGE generation/revision, fixed TOTAL/start/count and all
  // scientific configuration/seeds. Only rounds.max_iterations (chunk1..4)
  // may change. Each chunk samples fresh CURRENT; no TREE/WORK/pool survives.
  // Patience/drift use global remaining budget, even at a chunk boundary.
  // Cheap rejection preserves state; an admitted failure terminalizes it and
  // retains actual public prefixes. Reset state explicitly to start a new run.
  // Patience0 disables stopping/drift triggers; positive patience may exceed4.
  // State/report may not overlap;
  // operation may alias either previous record. Error must be separate from
  // state/report; forbidden output overlap returns without writing them.
  bool collect_merger_auto_chunk(merger_handle, uint64_t start, size_t count,
                                  const automatic_run_options&, automatic_run_state&,
                                  resident_merger_auto_chunk_report&, error&) noexcept;
  // ONE scalar cursor belongs to the retained merger. Counted begin executes
  // chunk1 at COUNT1..4, retaining explicit scan lanes or using workspace workers.
  // Only admitted work replaces an earlier automatic/random cursor, including
  // an admitted terminal failure. The original overload forwards COUNT1.
  // Options may alias a previous copied report. No TREE/WORK/pool survives a call.
  bool begin_merger_automatic(merger_handle, uint64_t start,
                               const automatic_run_options&,
                               resident_merger_auto_chunk_report&, error&) noexcept;
  bool begin_merger_automatic(merger_handle, uint64_t start, size_t count,
                               const automatic_run_options&,
                               resident_merger_auto_chunk_report&, error&) noexcept;
  // Chunk1..4 resumes the stored configuration/window. Cheap rejection leaves
  // its cursor unchanged. Status is read-only, including uninitialized, stale
  // or terminal states; current revision is a separate native observation.
  bool step_merger_automatic(merger_handle, uint64_t chunk,
                              resident_merger_auto_chunk_report&, error&) noexcept;
  bool inspect_merger_automatic(merger_handle, resident_merger_optimize_status_report&,
                                 error&) const noexcept;
  // Uniform ALL-record nonworsening choices on CURRENT private working topology.
  // A bounded final endpoint (including neutral steps/revisits) is assigned once;
  // baseline/endpoint accepted PUBLIC prefixes remain on failure as above.
  bool walk_merger(merger_handle, uint64_t sample_seed, uint64_t move_seed,
                    uint64_t start, size_t count, uint64_t radius, uint64_t pair_cap,
                    uint64_t max_steps, resident_merger_walk_report&, error&) noexcept;
  // Explicit threshold/budget apply independently to each trajectory. Options
  // are copied before report reset, so report.operation may be the input value.
  // A normal budget stop can ingest a known endpoint after prior commits;
  // a failed joined batch ingests no endpoints, but PUBLIC baselines remain.
  bool walk_merger(merger_handle, uint64_t sample_seed, uint64_t start, size_t count,
                    const radius_spr_walk_options&, resident_merger_walk_report&,
                    error&) noexcept;
  // Same frozen source/working trajectories and per-trajectory RNG/budget,
  // with fresh verified assignment and ordered PUBLIC ingestion after EVERY
  // all-successful accepted level. Count/steps stay1..4; no graph slot is used.
  bool walk_merger_checkpoints(merger_handle, uint64_t sample_seed, uint64_t start,
                    size_t count, const radius_spr_walk_options&,
                    resident_merger_walk_checkpoints_report&, error&) noexcept;
  // Strict ranked alternatives from the SAME walked endpoints, not a new
  // minimum sample. Baselines/endpoints precede fanout; prior PUBLIC prefixes
  // survive later failure. Both option values may alias their copied reports.
  bool walk_merger_fanout(merger_handle, uint64_t sample_seed, uint64_t start,
                    size_t count, const radius_spr_walk_options&,
                    const radius_spr_collect_options&,
                    resident_merger_walk_fanout_report&, error&) noexcept;
  // endpoint_depth uses max(1,2*actual final WORK depth), independently per
  // row. It never expands pair_cap or resamples/reinitializes the endpoint.
  bool walk_merger_fanout(merger_handle, uint64_t sample_seed, uint64_t start,
                    size_t count, const radius_spr_walk_options&,
                    const radius_spr_collect_options&, fanout_radius_policy,
                    resident_merger_walk_fanout_report&, error&) noexcept;
  // Parallel final fanout: B2..4, COUNT1..4, checked
  // B*(WORK+OUTPUT) reservation. SOURCE owns the verified baseline/endpoint
  // until every packet retires. Options may alias copied report fields.
  bool walk_merger_fanout(merger_handle, uint64_t sample_seed, uint64_t start,
                    size_t count, const radius_spr_walk_options&,
                    const radius_spr_collect_options&, const fanout_materialization_options&,
                    resident_merger_walk_fanout_report&, error&) noexcept;
  bool walk_merger_fanout(merger_handle, uint64_t sample_seed, uint64_t start,
                    size_t count, const radius_spr_walk_options&,
                    const radius_spr_collect_options&, fanout_radius_policy,
                    const fanout_materialization_options&,
                    resident_merger_walk_fanout_report&, error&) noexcept;
  // Retain every accepted checkpoint, then strict fanout from the SAME final
  // working owners. Both options are copied before resetting the report.
  bool walk_merger_checkpoints_fanout(merger_handle, uint64_t sample_seed, uint64_t start,
                    size_t count, const radius_spr_walk_options&,
                    const radius_spr_collect_options&,
                    resident_merger_walk_checkpoints_fanout_report&, error&) noexcept;
  bool walk_merger_checkpoints_fanout(merger_handle, uint64_t sample_seed, uint64_t start,
                    size_t count, const radius_spr_walk_options&,
                    const radius_spr_collect_options&, fanout_radius_policy,
                    resident_merger_walk_checkpoints_fanout_report&, error&) noexcept;
  bool walk_merger_checkpoints_fanout(merger_handle, uint64_t sample_seed, uint64_t start,
                    size_t count, const radius_spr_walk_options&,
                    const radius_spr_collect_options&, const fanout_materialization_options&,
                    resident_merger_walk_checkpoints_fanout_report&, error&) noexcept;
  bool walk_merger_checkpoints_fanout(merger_handle, uint64_t sample_seed, uint64_t start,
                    size_t count, const radius_spr_walk_options&,
                    const radius_spr_collect_options&, fanout_radius_policy,
                    const fanout_materialization_options&,
                    resident_merger_walk_checkpoints_fanout_report&, error&) noexcept;
  // Successful WAITING leaves result/name unchanged and allocates no output.
  // READY reconciliation can persist even if later output work fails. Each
  // publication owns an independent graph; the private merger remains alive.
  bool publish_merger(const char* destination, merger_handle, object_handle&,
                      resident_merger_publish_report&, error&) noexcept;
  // Restore the exact captured BASE reference identity on the staged graph
  // before validation and publication. Restoration uses the held merger
  // budget. The output is suitable for the exact reference-UA chart mapper.
  bool publish_merger_preserving_reference(const char* destination, merger_handle, object_handle&,
                                           resident_merger_publish_report&, error&) noexcept;
  // Optional owner-local planning reuse. Every output is still independently
  // constructed and validated. WAITING never attempts plan preparation; plan
  // allocation/output failure leaves the usable merger available for retry.
  bool publish_merger_prepared(const char* destination, merger_handle, object_handle&,
                               resident_merger_prepared_publish_report&, error&) noexcept;
  // Publish every root-optimal mutation-record path of CURRENT as one owned
  // merged_result. Uses distinct SOURCE_BYTES/controller/score/output limits;
  // no sampling, tree-count table or Fitch reassignment. WAITING does no graph
  // work; READY reconciliation can persist after later private failure. The
  // name and by-value handle may come from the old report. A result reference
  // overlapping the report is rejected before either is written.
  bool publish_merger_trimmed(const char* destination, merger_handle, uint64_t source_bytes,
                              object_handle&, resident_merger_trimmed_publish_report&, error&) noexcept;
  // Destruction-only cleanup is allowed despite stop or native poison.
  bool retire_merger(merger_handle, resident_merger_retire_report&, error&) noexcept;
  // Publish ONE owned merged_result: the complete parent PLUS its variant with
  // one clade replaced, not destructive grafting or exactly two encoded trees.
  // Parent is an eligible ordinary reference-UA sampled/Fitch tree; fragment
  // must retain anchored_fragment kind. NODE is the PARENT's non-UA runtime ID.
  // A fresh full-source atlas, a bound native merger and its prepared anchor
  // prove reference/boundary/EXACT named-leaf/genome compatibility. No caller
  // anchor/provenance authority, cache or ordinary fragment-merge bypass.
  // Input/output GLOBAL graph caps apply, not SPR's original-input local caps.
  // Reserve ALL workspace LIMITs + controller + merge + output before work.
  // All three private budgets coexist; source/fragment and retained-run science,
  // views/history stay frozen, while admitted main wrapper history may rise.
  // Native execution is serial (workers_used1), with cooperative phase/final
  // stop gates, not mid-kernel interruption. A failed add is destroy-only.
  // Publish only after complete snapshot/full validation; every failure keeps
  // the result unchanged and retires partial output/temporary owners. Reports
  // own copied phases/counts/native prefixes/budgets, never borrowed authority.
  // By-value inputs allow natural result-variable reuse; report/result/name
  // storage is otherwise separate, with no arbitrary overlap guarantee.
  // Output owns all projected data and survives BOTH source drops. Native
  // added success is not a novelty/improvement/archival-persistence promise.
  bool merge_clade(const char* destination, object_handle parent, uint64_t node,
                   object_handle fragment, object_handle& result,
                   resident_clade_merge_report&, error&) noexcept;
  // Ingest 1..3 ordered independent parent[NODE := fragment] variants against
  // ONE frozen original parent, then publish original PLUS those variants as
  // one owned merged_result. Not cumulative grafts or a unique-tree promise.
  // Eligibility, compatibility, global caps and permissions match merge_clade.
  // Repeated/nested/disjoint anchors are legal when native checks succeed.
  // Cheap-preflight/copy ALL requests, admit one controller/merger/output LIMIT
  // in addition to full workspace reservations, then prepare ALL merger-bound
  // anchors before the first serial addition. One atlas/bind/snapshot/validation
  // serves the transaction; each addition still scans the complete source.
  // No partial publication: ANY failure discards every temporary variant and
  // preserves result, with copied native prefix metrics and request problems.
  // Sources/run history stay frozen; admitted main wrapper history may rise.
  // Stop gates are synchronous, not mid-kernel interruption. Output owns its
  // data independently of every input. Inputs/result/report/name storage is
  // otherwise distinct; by-value parent permits natural result-variable reuse.
  bool merge_clades(const char* destination, object_handle parent,
                    const resident_clade_merge_request*, size_t count,
                    object_handle& result, resident_clade_merge_batch_report&,
                    error&) noexcept;
  // Fuse checked original-parent variants with an explicit complete BASE DAG.
  // Ordered ingestions are PARENT, its 1..2 independent variants, then BASE;
  // there is no requirement that PARENT was sampled from/represented by BASE.
  // BASE accepts ordinary graph kinds (including PARENT itself), never a
  // fragment. Parent/fragment eligibility and exact anchored checks stay as
  // merge_clades; BASE's exact reference/universe/genome compatibility is
  // checked by its native ordinary add AFTER the anchored prefix succeeds.
  // One atlas/bound owner/snapshot/validation/output LIMIT; full workspace
  // admission, serial work, immutable sources and destroy-only failures remain
  // unchanged. Each anchored add still scans the entire original parent.
  // Source occurrence counts follow EACH complete ingestion, not a previous
  // materialized snapshot's ancestry. First-equal weights follow this order.
  // Report owns values, with anchored successes in clades.added and BASE's
  // attempted/success/problem separately in base. Every failure preserves
  // result/names/owners; success owns one DAG surviving EVERY input drop.
  bool merge_clades_into(const char* destination, object_handle base,
                         object_handle parent, const resident_clade_merge_request*,
                         size_t count, object_handle& result,
                         resident_clade_merge_into_report&, error&) noexcept;
  // Cheap invalid preflight preserves finalized state. Accepted replacement
  // retires it BEFORE acquiring a new run: even failed new initialization makes
  // old run handles/views stale, but never retires previous graph/result owners.
  bool begin_run(const char* name, object_handle tree, const uint64_t* roots,
                 size_t root_count, uint64_t waves, uint64_t trials,
                 uint64_t seed, run_handle&, error&) noexcept;
  bool lookup_run(const char* name, run_handle&, error&) const noexcept;
  bool advance(run_handle, error&) noexcept;
  bool inspect(run_handle, run_stats&, error&) const noexcept;
  bool finish(const char* destination, run_handle, object_handle&, error&) noexcept;
  // Raw runtime-node cursor, not eligible-row offset. Every examined ID counts
  // toward scan_nodes, including UA/leaves/nonmatches. Stop immediately at the
  // scan or row bound; a filtered empty page can therefore be nonterminal.
  // max_leaves is additionally capped by max_search_leaves, and emitted clades
  // fit max_search_nodes including their synthetic UA. These structural bounds
  // do not promise successful proposals or feasible requested trial counts.
  // Reuse a same-source run atlas, otherwise prepare ONE temporary full-source
  // atlas under the main budget/caps and release it before returning. Full
  // source validation/index preparation is separate from bounded page scanning.
  // On failure, caller rows and summary remain unchanged. Rows own plain values.
  bool inventory(object_handle, const clade_query&, clade_row*, size_t capacity,
                 clade_page&, error&) noexcept;
  // All run calls are synchronous/joined. Discard its private work/history in
  // ANY phase and invalidate its handles/views, without finishing or rollback.
  // Graph owners/generations and held result quotas survive. External stopped
  // tokens remain stopped; retirement itself is always allowed for cleanup.
  bool retire_run(run_handle, error&) noexcept;
  // Borrowed read-only observations, not script values. Graph views survive
  // until that graph drops or clear/destruction. Search views expire on run
  // retirement/replacement or clear; projection/output subviews expire at NEXT VALID wave.
  const graph* graph_view(object_handle, error&) const noexcept;
  const anchored_retained_session* search_view(run_handle, error&) const noexcept;
  // Retires every owner and invalidates all issued handles. Bulk cleanup retires
  // the run before graphs; individual drop_graph never implicitly retires it.
  void clear() noexcept;
  uint64_t load_count() const noexcept { return loads_; }
  uint64_t inspection_count() const noexcept { return inspections_; }
  uint64_t object_count() const noexcept;
  uint64_t owned_bytes() const noexcept;
  uint64_t reserved_bytes() const noexcept;
};

}  // namespace ogi_phylo::larch3
