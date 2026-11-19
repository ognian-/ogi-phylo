#pragma once
#include <ogi_phylo/rs_conditional_chart.hpp>
#include <ogi_phylo/rs_locus_trajectory.hpp>
#include <ogi_phylo/rs_locus_round.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>

namespace ogi_phylo {
namespace rs_context_detail {struct selected_context_view;}
// Every role is distinct and survives the owner. Existing caller/workspace
// limits apply; this interface creates no larger default memory allowance.
struct rs_local_domain_budgets {
  memory_budget* controller{};memory_budget* domain{};memory_budget* observations{};
  memory_budget* context{};memory_budget* local_owner{};memory_budget* scratch{};
  memory_budget* primary{};memory_budget* alternate{};
};
struct rs_local_domain_allowances {
  uint64_t work_limit{},work_spent{},persistence_limit{},persistence_spent{};
};
// Read-only actual owner accounting. Scaffold/prepared objectives already
// belong to acquisition_trials and must not be counted a second time.
struct rs_local_trial_accounting {
  uint64_t acquisition_trials{},refinement_candidates{},refinement_seed_evaluations{};
  uint64_t joint_trials{},joint_ceiling{};
};
enum class rs_local_attempt_phase : uint8_t {
  none,source_verification,round_admission,selection_index,selection,member_binding,protection,
  context,preparation,seed_binding,search,model_copy,endpoint_binding,projection,merge,
  materialization,winner_verification,rebase,compile,round_verification,epoch_copy,epoch_append,
  inventory,final_verification,reporting,committed
};
// Latest admitted acquisition attempt, process-local and diagnostic only.
// Retries may share locus_ordinal. No members/keys/receipts are borrowed or
// persisted; reset/new initialization/fresh-owner restore leave this empty.
struct rs_local_attempt_metrics {
  rs_local_attempt_phase phase{rs_local_attempt_phase::none};
  rs_local_spr_outcome search_outcome{rs_local_spr_outcome::unavailable};
  rs_local_spr_search_stop search_stop{rs_local_spr_search_stop::none};
  errc source_error{errc::none},search_error{errc::none},failure_code{errc::none};
  uint64_t locus_ordinal{},input_revision{},work_before_spent{},work_after_spent{};
  uint64_t source_work{},context_work{},preparation_work{},search_work{};
  uint64_t member_count{},local_nodes{},classes{},active_classes{},invariant_classes{};
  uint64_t starts_attempted{},starts_finished{},start_duplicates{},sweeps_attempted{},sweeps_completed{},moves_scored{};
  uint64_t local_endpoints{},selected_endpoints{};
  // Partial preparation counters are observations, not a complete partition
  // unless profile_complete. Search retention is not a committed locus.
  bool present{},phase_completed{},selected{},context_entered{},context_complete{};
  bool preparation_entered{},preparation_complete{},profile_complete{};
  bool search_entered{},search_returned{},search_retained{},committed{},cancelled{};
};
struct rs_local_domain_metrics {
  rs_local_spr_outcome outcome{rs_local_spr_outcome::unavailable};
  rs_locus_trajectory_stop stop{rs_locus_trajectory_stop::none};error stop_error{};
  rs_local_domain_allowances allowances{};
  uint64_t revision{},leaves{},sites{},classes{},ports{},partitions{},contexts{};
  uint64_t logical_local_entries{},legacy_donors{},carrier_handles{},whole_backings{};
  uint64_t loci{},moves{},starts{},adoptions{},next_rng{},score{},ua{};
  uint64_t changed_parts{},new_contexts{},no_change{},outside_projections{},retired_ports{},retired_contexts{};
  uint64_t work{},copy_bytes{},domain_current_bytes{},domain_peak_bytes{},controller_current_bytes{};
  bool ready{},completed{},retained{},published{},cancelled{};
  rs_local_attempt_metrics attempt{};
};
struct rs_local_locus_metrics {
  rs_locus_selection_metrics selection{};
  rs_local_spr_search_metrics search{};
  uint64_t initial_rng{},next_rng{},moves{},starts{},new_contexts{},changed_parts{},member_count{},score{},ua{};
  bool committed{},adopted{},outside_changed{},no_change{},detail_available{};
};
struct rs_local_domain_persistence_metrics {
  rs_local_domain_metrics domain{};
  rs_checkpoint_metrics carrier{};
  uint64_t work{},bytes{},identity_work{},value_work{},epoch_work{},rebuild_work{},copy_bytes{};
  bool attempted{},completed{},published{},restored{},cancelled{},temporary_created{},temporary_cleaned{};
};
class rs_local_domain;
struct rs_local_refinement_seed;struct rs_local_refinement_limits;struct rs_local_refinement_metrics;
struct rs_local_refinement_summary;struct rs_local_fork_request;struct rs_local_fork_metrics;
struct rs_local_prepared_start;struct rs_local_prepared_limits;struct rs_local_prepared_metrics;
struct rs_local_prepared_quantum;
struct rs_scaffold_nni_spec;struct rs_scaffold_nni_limits;struct rs_local_scaffold_metrics;
struct rs_scaffold_spr_limits;
struct rs_local_rich_sweep_limits;struct rs_local_rich_sweep_metrics;
struct rs_local_part_round_limits;struct rs_local_part_round_metrics;struct rs_local_split_metrics;
struct rs_local_repartition_limits;struct rs_local_repartition_metrics;
struct rs_local_seam_round_limits;struct rs_local_seam_round_metrics;
struct rs_local_session_limits;struct rs_local_session_metrics;
struct rs_induced_limits;struct rs_local_induced_metrics;struct rs_local_induced_observer;
struct rs_local_induced_optimize_limits;struct rs_local_induced_optimize_metrics;
struct rs_local_session_used_locus;
struct rs_local_enrichment_limits;struct rs_local_enrichment_metrics;struct rs_local_enrichment_summary;
enum class rs_local_refinement_outcome : uint8_t;
// Process-local guard, valid only within this native owner's C++ lifetime.
// It is neither a version pin nor saved query authority.
struct rs_local_query_basis {
  const rs_local_domain* owner{};uint64_t generation{},revision{};
};
struct rs_local_query_record {
  uint64_t ordinal{},input_revision{},result_revision{},loci{};
  uint64_t before_work{},after_work{},work{},before_total{},before_ua{},after_total{},after_ua{};
  uint64_t candidate_total{},candidate_ua{},rank{};
  rs_scaffold_outcome outcome{rs_scaffold_outcome::unavailable};
  rs_chart_optimize_stop stop{rs_chart_optimize_stop::none};
  bool verified{},rank_available{},search_completed{},optimal{},adopted{},cancelled{};
};
struct rs_local_query_summary {
  uint64_t attempts{},finished{},failures{},adoptions{},work{};
  rs_local_query_record last{};
};
struct rs_local_query_budget_metrics {
  uint64_t limit{},current{},peak{},scratch_peak{},allocations{},copy_bytes{};
};
struct rs_local_query_metrics {
  rs_local_domain_metrics domain{};rs_local_query_summary summary{};
  rs_conditional_chart_session_metrics search{};
  rs_score_metrics source{},winner{},round{},final{};
  rs_local_query_budget_metrics secondary{};
  uint64_t work{},copy_bytes{},search_work{},transfer_work{},identity_work{},rebase_work{},compile_work{},inventory_work{},verification_work{},control_work{};
  uint64_t retired_ports{},retired_contexts{};
  bool attempted{},finished{},adopted{},retained{},published{},cancelled{},stale{},identity_completion{};
};
// Exactly one explicit finite large -> continued-large policy transition.
// W/P limits and every paid/history prefix survive unchanged except its W.
struct rs_local_continuation_record {
  uint64_t revision{},query_ordinal{},joint_trials{},old_ceiling{},new_ceiling{};
  uint64_t before_work{},after_work{},work{};
  bool present{};
};
struct rs_local_continuation_metrics {
  rs_local_domain_metrics domain{};rs_local_continuation_record admission{};
  uint64_t work{},copy_bytes{};
  bool attempted{},published{},stale{};
};
// One additive structural language and completed-boundary acquisition epoch.
// Local entries are contextual/structural, never whole receipts. Only the
// current fully verified carrier can be returned as an owned whole witness.
// Imported raw BANK-primary alternatives outside the conditional PLAN are not
// retained. Old BANK/selected-whole APIs and formats remain unchanged.
// Operations are synchronous and caller-confined. No overlapping mutation,
// reset, destruction or reuse of their memory providers is permitted. A basis
// is a currentness guard, not synchronization for concurrent owner access.
class rs_local_domain {
  struct state;state* data_{};memory_budget* memory_{};
  bool begin_ordinary_enrichment_impl(rs_local_query_basis,const graph*,rs_local_enrichment_limits,
      rs_local_enrichment_metrics&,error&,ogi::stop_token) noexcept;
  bool optimize_induced_part_selected(rs_local_query_basis,uint64_t,rs_local_induced_optimize_limits,
      rs_local_induced_optimize_metrics&,error&,ogi::stop_token,bool controller_owned,
      bool whole_scope=false) noexcept;
  bool automatic_induced_part(uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,
      bool&,error&,ogi::stop_token) noexcept;
  bool query_rich_whole_selected(rs_local_query_basis,rs_local_induced_optimize_limits,
      rs_local_induced_optimize_metrics&,error&,ogi::stop_token,bool controller_owned) noexcept;
  bool repartition_part_selected(rs_local_query_basis,uint64_t,rs_local_repartition_limits,
      rs_local_repartition_metrics&,error&,ogi::stop_token,bool controller_owned) noexcept;
  // Outside resettable state. Zero denotes exhausted process-local generation.
  uint64_t generation_{1};
  friend struct rs_local_domain_access;
  bool initialize_selected(bool experiment,const rs_conditional_chart_builder&,const rs_fold&,uint64_t,
      const uint64_t*,size_t,uint64_t,rs_locus_trajectory_limits,rs_local_domain_allowances,
      rs_local_domain_budgets,const load_options&,rs_local_domain_metrics&,error&,
      uint64_t operation_entry=__UINT64_MAX__,uint64_t operation_limit=600000000000ULL) noexcept;
  bool initialize_experiment_selected(const rs_fold&,const rs_conditional_port_spec*,size_t,rs_chart_band,
      uint64_t,const uint64_t*,size_t,uint64_t,rs_locus_trajectory_limits,rs_local_domain_allowances,
      rs_local_domain_budgets,const load_options&,rs_local_domain_metrics&,error&,
      uint64_t operation_entry,uint64_t operation_limit) noexcept;
  bool initialize_scaffold_selected(const rs_fold&,rs_scaffold_nni_spec,const rs_conditional_port_spec*,size_t,
      rs_chart_band,uint64_t,uint64_t,rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_budgets,
      const load_options&,rs_scaffold_nni_limits,rs_local_scaffold_metrics&,error&,bool rooted_spr) noexcept;
  bool restore_selected(const char*,rs_local_domain_budgets,const load_options&,rs_checkpoint_budgets,
      memory_budget&,rs_chart_persistence_limits,uint64_t&,rs_local_domain_persistence_metrics&,error&,uint64_t) noexcept;
  rs_scaffold_outcome query_selected_word(rs_local_query_basis,rs_chart_session_limits,
      const rs_conditional_chart_choice*,size_t,uint64_t,uint64_t,rs_local_query_metrics&,error&,ogi::stop_token) noexcept;
  bool begin_prepared_refinement_selected(rs_local_query_basis,uint64_t,const rs_local_prepared_start*,size_t,
      rs_local_prepared_limits,rs_local_prepared_metrics&,error&,ogi::stop_token,
      const rs_context_detail::selected_context_view*) noexcept;
 public:
  rs_local_domain() noexcept=default;
  ~rs_local_domain();
  rs_local_domain(const rs_local_domain&)=delete;
  rs_local_domain& operator=(const rs_local_domain&)=delete;
  bool initialize(const rs_conditional_chart_builder& legacy,const rs_fold& carrier,
      uint64_t primary_cut,const uint64_t* protected_cuts,size_t protected_count,
      uint64_t seed,rs_locus_trajectory_limits,rs_local_domain_allowances,
      rs_local_domain_budgets,const load_options&,rs_local_domain_metrics&,error&) noexcept;
  // Fresh carrier-only language in an explicitly supplied new PLAN. PRIMARY
  // remains proper; the old experiment is neither consumed nor reinitialized.
  // Source/provider lifetime and alias checks match legacy conversion.
  bool initialize_experiment(const rs_fold&,const rs_conditional_port_spec*,size_t,rs_chart_band,
      uint64_t primary,const uint64_t* protected_cuts,size_t protected_count,uint64_t seed,
      rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_budgets,
      const load_options&,rs_local_domain_metrics&,error&) noexcept;
  bool inspect_policy(rs_locus_trajectory_limits&,rs_local_experiment_geometry&,error&) const noexcept;
  // No allocation, debit or mutation. Output is unchanged on failure; old
  // archives without actual trial history return unsupported. The ceiling is
  // the saved held acquisition/prepared ceiling, including continuation.
  bool inspect_trials(rs_local_trial_accounting&,error&) const noexcept;
  // Exact whole ordinary carrier and a proper current PLAN envelope. Protect
  // every mandatory/explicit clade, admit legitimate descendant contributions,
  // and preserve all old alternatives. Adoption is a separate whole operation.
  bool enrich_ordinary_part(rs_local_query_basis,const graph&,uint64_t port,
      rs_local_enrichment_limits,rs_local_enrichment_metrics&,error&,ogi::stop_token={}) noexcept;
  // A retained preparation OWNS its exact ordinary source, WORK and sparse
  // index. Caller graph/provider may retire. Language-only unions reuse it;
  // close before other acquisition/checkpoint operations. No budget is refilled.
  bool begin_ordinary_enrichment(rs_local_query_basis,const graph&,rs_local_enrichment_limits,
      rs_local_enrichment_metrics&,error&,ogi::stop_token={}) noexcept;
  // Own an exact concrete current-carrier source; broader masks stay on RS.
  bool begin_ordinary_enrichment(rs_local_query_basis,rs_local_enrichment_limits,
      rs_local_enrichment_metrics&,error&,ogi::stop_token={}) noexcept;
  bool enrich_prepared_part(rs_local_query_basis,uint64_t,rs_local_enrichment_limits,
      rs_local_enrichment_metrics&,error&,ogi::stop_token={}) noexcept;
  bool discard_ordinary_enrichment(rs_local_enrichment_metrics&,error&) noexcept;
  bool inspect_enrichment(rs_local_enrichment_summary&,error&) const noexcept;
  // Explicit changed-domain scaffold acquisition. The PLAN must contain the
  // complete envelope; PRIMARY and requested genuine clades remain protected.
  // New scalar profile/tag is distinct from the older bounded PLAN profiles.
  bool initialize_scaffold_experiment(const rs_fold&,rs_scaffold_nni_spec,
      const rs_conditional_port_spec*,size_t,rs_chart_band,uint64_t primary,uint64_t seed,
      rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_budgets,
      const load_options&,rs_scaffold_nni_limits,rs_local_scaffold_metrics&,error&) noexcept;
  // A distinct frozen-atom rooted-SPR acquisition through the same staged
  // owned language/whole verification transaction; no owner allowance refill.
  bool initialize_scaffold_spr_experiment(const rs_fold&,rs_scaffold_nni_spec,
      const rs_conditional_port_spec*,size_t,rs_chart_band,uint64_t primary,uint64_t seed,
      rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_budgets,
      const load_options&,rs_scaffold_spr_limits,rs_local_scaffold_metrics&,error&) noexcept;
  // A bounded completed-locus prefix. Each committed boundary passes distinct
  // fresh round/final whole gates before publication. A failed later attempt
  // leaves that prior committed frontier usable and charges its actual work.
  // Valid no-growth/outside-language rows
  // still consume their ordinal, exact member exclusion and committed RNG.
  // Native WORK/P persist across calls and fresh-process restoration.
  rs_local_spr_outcome advance(uint64_t max_loci,rs_local_domain_metrics&,error&,ogi::stop_token={}) noexcept;
  bool inspect(rs_local_domain_metrics&,error&) const noexcept;
  bool inspect_locus(uint64_t,rs_local_locus_metrics&,error&) const noexcept;
  bool inspect_locus_member(uint64_t locus,uint64_t ordinal,uint64_t&,error&) const noexcept;
  // Retained epoch keys used by line.part_key and historical part records.
  // Keys append exact member identities in this epoch's namespace; they survive
  // current PLAN compaction/optional retirement, session discard and archive
  // restore. They imply no current physical port ordinal or continued presence
  // in the PLAN. Fresh initialization starts a different namespace; restored
  // copies retain the archived keys. Members are ascending canonical global
  // logical ranks in the epoch's original observation domain. These inspections
  // allocate nothing, debit no W/P/J, refresh/mutate no owner state and preserve
  // value outputs on every failure. No session policy is required.
  bool inspect_part_key_count(uint64_t&,error&) const noexcept;
  bool inspect_part_key_size(uint64_t key,uint64_t&,error&) const noexcept;
  bool inspect_part_key_member(uint64_t key,uint64_t ordinal,uint64_t&,error&) const noexcept;
  bool inspect_changed_member(uint64_t locus,uint64_t part,uint64_t ordinal,uint64_t&,error&) const noexcept;
  bool changed_member_count(uint64_t locus,uint64_t part,uint64_t&,error&) const noexcept;
  const rs_fold* carrier_view(error&) const noexcept;
  const rs_conditional_chart_builder* language_view(error&) const noexcept;
  bool finish(rs_fold&,rs_local_domain_metrics&,error&) const noexcept;
  bool query_basis(rs_local_query_basis&,error&) const noexcept;
  bool inspect_query(rs_local_query_summary&,error&) const noexcept;
  bool admit_prepared_continuation(rs_local_query_basis,uint64_t expected_query,
      uint64_t expected_joint,uint64_t expected_old_ceiling,uint64_t new_joint_ceiling,
      uint64_t operation_work,rs_local_continuation_metrics&,error&) noexcept;
  bool inspect_continuation(rs_local_continuation_metrics&,error&) const noexcept;
  // Fresh synchronous query over one immutable input version. Every actual
  // phase debits existing W; no locus/RNG row or paused cursor is created.
  // A verified strict incumbent may adopt without proving search optimality.
  rs_scaffold_outcome query_and_adopt(rs_local_query_basis,rs_chart_session_limits,
      rs_local_query_metrics&,error&,ogi::stop_token={}) noexcept;
  rs_scaffold_outcome sweep_one_away(rs_local_query_basis,rs_local_rich_sweep_limits,
      rs_local_rich_sweep_metrics&,error&,ogi::stop_token={}) noexcept;
  // Fixed PLAN-order contextual descent/union, then coherent one-away closure.
  // Every native phase shares existing cumulative W/J; normal resume is cold.
  rs_scaffold_outcome optimize_parts(rs_local_query_basis,rs_local_part_round_limits,
      rs_local_part_round_metrics&,error&,ogi::stop_token={}) noexcept;
  // Exact current-carrier child domains retain the parent's old alternatives.
  bool repartition_part(rs_local_query_basis,uint64_t port,rs_local_repartition_limits,
      rs_local_repartition_metrics&,error&,ogi::stop_token={}) noexcept;
  // Repeated fixed-atom seam search on the current accumulated owner.
  rs_scaffold_outcome sweep_seams(rs_local_query_basis,rs_scaffold_nni_spec,
      rs_local_seam_round_limits,rs_local_seam_round_metrics&,error&,ogi::stop_token={}) noexcept;
  // A durable logical schedule; numerical preparation is rebuilt and paid.
  bool begin_session(rs_local_query_basis,rs_local_session_limits,
      rs_local_session_metrics&,error&,ogi::stop_token={}) noexcept;
  rs_scaffold_outcome advance_session(uint64_t max_steps,rs_local_session_metrics&,
      error&,ogi::stop_token={}) noexcept;
  bool inspect_session(rs_local_session_metrics&,error&) const noexcept;
  // Read the retained full-line session's USED bank, distinct from acquisition
  // inspect_locus history. Active, stopped and completed policies are readable;
  // no/scoped/discarded policy is unsupported. These getters allocate nothing,
  // spend no W/P/J, mutate no owner state and preserve outputs on failure.
  bool inspect_session_used_locus_count(uint64_t&,error&) const noexcept;
  bool inspect_session_used_locus(uint64_t,rs_local_session_used_locus&,error&) const noexcept;
  bool inspect_session_used_locus_member(uint64_t locus,uint64_t ordinal,uint64_t&,error&) const noexcept;
  bool discard_session(rs_local_session_metrics&,error&) noexcept;
  // Inside-only residual minus the actual mask hitting-set floor. Diagnostic,
  // never a pruning rule or a heuristic part-selection authority.
  bool diagnose_parts(rs_local_query_basis,rs_context_limits,rs_local_split_metrics&,
      error&,ogi::stop_token={}) noexcept;
  // Exact arbitrary-member image of the current accumulated grammar. Rows are
  // classwise relaxations; they confer no coherent whole-witness authority.
  // Synchronous temporary storage retires on return. Actual WORK remains paid;
  // the carrier, grammar, revision, RNG and objective history stay unchanged.
  bool induced_response(rs_local_query_basis,const uint64_t*,size_t,rs_induced_limits,
      rs_local_induced_metrics&,error&,ogi::stop_token={},
      const rs_local_induced_observer* =nullptr) noexcept;
  // Decimal CSV payload, parsed under the same operation/cumulative WORK cap.
  bool induced_response_csv(rs_local_query_basis,const char*,size_t,rs_induced_limits,
      rs_local_induced_metrics&,error&,ogi::stop_token={},
      const rs_local_induced_observer* =nullptr) noexcept;
  bool optimize_induced_part(rs_local_query_basis,uint64_t current_port,rs_local_induced_optimize_limits,
      rs_local_induced_optimize_metrics&,error&,ogi::stop_token={}) noexcept;
  rs_local_refinement_outcome refine_part(rs_local_query_basis,uint64_t,
      rs_local_refinement_seed,rs_local_refinement_limits,rs_local_refinement_metrics&,error&,ogi::stop_token={}) noexcept;
  bool inspect_refinement(rs_local_refinement_summary&,error&) const noexcept;
  // One prepared owner pins an unchanged carrier, exact part and protection.
  // Advance preserves the actual next neighborhood and cumulative work/trials.
  // Publish stages its complete bounded union once, then retires preparation.
  // Query, acquisition and checkpoint are fenced until publish or discard.
  bool begin_prepared_refinement(rs_local_query_basis,uint64_t,const rs_local_prepared_start*,size_t,
      rs_local_prepared_limits,rs_local_prepared_metrics&,error&,ogi::stop_token={}) noexcept;
  rs_local_refinement_outcome advance_prepared_refinement(rs_local_query_basis,uint64_t,
      rs_context_limits,rs_local_prepared_metrics&,error&,ogi::stop_token={}) noexcept;
  rs_local_refinement_outcome advance_prepared_refinement(rs_local_query_basis,rs_local_prepared_quantum,
      rs_context_limits,rs_local_prepared_metrics&,error&,ogi::stop_token={}) noexcept;
  rs_local_refinement_outcome publish_prepared_refinement(rs_local_query_basis,
      rs_context_limits,rs_local_prepared_metrics&,error&,ogi::stop_token={}) noexcept;
  bool discard_prepared_refinement(rs_local_prepared_metrics&,error&) noexcept;
  bool inspect_prepared_refinement(rs_local_prepared_metrics&,error&) const noexcept;
  bool fork_checkpoint(const char*,rs_local_fork_request,rs_local_domain_budgets,const load_options&,
      rs_checkpoint_budgets,memory_budget&,rs_chart_persistence_limits,uint64_t& extra_persistence_work,
      rs_local_fork_metrics&,error&) noexcept;
  // Public persistence performs fresh source and fresh reload checks on the
  // current carrier; no local contribution may substitute a whole receipt.
  bool checkpoint(const char*,rs_checkpoint_budgets,memory_budget& io,
      rs_chart_persistence_limits,rs_local_domain_persistence_metrics&,error&) noexcept;
  bool restore(const char*,rs_local_domain_budgets,const load_options&,
      rs_checkpoint_budgets,memory_budget& io,rs_chart_persistence_limits,
      uint64_t& extra_persistence_work,rs_local_domain_persistence_metrics&,error&) noexcept;
  void reset() noexcept;
};
} // namespace ogi_phylo
