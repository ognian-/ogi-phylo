#pragma once

#include <ogi_phylo/input.hpp>
#include <ogi_phylo/larch3_workspace_types.hpp>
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

namespace ogi_phylo::larch3 {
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

struct workspace_part_bank_row {
  char name[64]{};
  rs_part_bank_handle handle{};
  uint64_t version{},anchor_cut{},donor_count{},slot_options[2]{},derivations{};
  uint64_t owned_bytes{},reserved_bytes{};
};
struct workspace_local_domain_row {
  char name[64]{};rs_local_domain_handle handle{};rs_local_domain_metrics domain{};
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

}  // namespace ogi_phylo::larch3
