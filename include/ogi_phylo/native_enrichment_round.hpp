#pragma once
#include <ogi_phylo/context_target_plan.hpp>
#include <ogi_phylo/native_context_search.hpp>
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/native_context_selection.hpp>
#include <ogi_phylo/native_context_chart.hpp>
#include <ogi_phylo/native_context_joint.hpp>
namespace ogi_phylo {
inline constexpr uint64_t native_enrichment_max_targets=64;
enum class native_enrichment_stage : uint8_t {none,initial_chart,initial_witness,initial_tension,initial_plan,contexts,merge_snapshot,final_chart,final_witness,next_tension,next_plan,publication,complete,retained_baseline,retained_selection,retained_families,retained_joint,retained_union};
struct native_enrichment_round_policy {
  bool seed_basis{true};
  // Incumbent supplied: retained by default. No incumbent: eager bootstrap.
  // True explicitly selects the old eager reference path.
  bool eager_reference{};
  native_context_selection_limits selection{};
  native_context_enrich_policy retained_enrichment{};
  native_context_joint_policy retained_joint{};
  bool response_diversity{true};
  uint64_t retained_frame_bytes{uint64_t{512}<<20},retained_check_work{20000000000ULL};
  dag_fitch_chart_limits initial_chart{},final_chart{};
  dag_witness_tension_limits tension{};
  context_target_limits targets{};
  native_context_limits context{};
  fitch_options assignment{.max_node_site_work=600000000000ULL};
  // Per individual checked map proof; report.map_work sums actual calls.
  uint64_t map_work{10000000};
  // Eager reserves twelve roles; retained uses phase maxima. MERGE_BYTES is
  // the final Source+RF+BEST union owner, distinct from nested local mergers.
  // Caller separately charges held SOURCE/INCUMBENT ownership.
  uint64_t role_bytes{uint64_t{128}<<20},merge_bytes{uint64_t{2}<<30},aggregate_bytes{uint64_t{12}<<30};
};
struct native_enrichment_target_report {
  context_target selected{};native_context_report search{};
  uint64_t extra_ingested{},primary_ingested{};
  bool attempted{},whole_checkpoint_available{};
};
struct native_enrichment_round_report {
  native_enrichment_stage stage{native_enrichment_stage::none};error deferred_error{};
  native_context_selection_report selection{};
  native_context_enrich_report retained_enrichment{};
  native_context_joint_report retained_joint{};
  // Borrowed genuine baseline keeps score/UA but fresh check costs are zero;
  // the owning admission preflight reports that actual check once.
  uint64_t retained_check_work{},retained_fresh_checks{},retained_frame_nodes{},retained_frame_edges{};
  bool baseline_check_reused{};
  bool retained_path{},retained_frame_available{},retained_contains_baseline{};
  dag_fitch_chart_metrics initial_chart{},final_chart{};
  dag_fitch_chart_witness_metrics initial_materialization{},final_materialization{};
  dag_witness_tension_metrics initial_tension{},next_tension{};
  context_target_report initial_plan{},next_plan{};
  context_target next_targets[native_enrichment_max_targets]{};
  // Eager-only rows; retained rows live in selection/retained_enrichment.
  native_enrichment_target_report targets[native_enrichment_max_targets]{};
  merge_metrics merger{};fitch_metrics baseline_assignment{};
  fitch_validation_metrics baseline_verification{},best_verification{};
  // Best individual includes baseline, checked prior and checked context arrivals.
  uint64_t baseline_total{},baseline_ua{},best_total{},best_ua{},best_individual_total{};
  uint64_t final_family_witness_total{},final_family_witness_ua{},additional_chart_gain{};
  // ingested_trees counts whole TREE inputs (including retained checked BEST),
  // excluding Source and retained RF grammars.
  // Each admitted endpoint is added once; normal merger shares duplicates and
  // retains their ordinary occurrence history (no cross-target novelty claim).
  // Both paths count actual selected/attempted targets here. Retained counts
  // structural selections and attempted local-family regions, not eager rows.
  uint64_t selected{},attempted_targets{},ingested_trees{},extra_ingested{},primary_ingested{};
  uint64_t family_nodes{},family_edges{},next_selected{},map_work{};
  // Peak sums owned role high waters plus retention peak, not simultaneous RSS.
  // A prepared first admission round excludes its borrowed parent-session cost.
  // Copies are explicit-role provider counters only; outcome.copy_bytes overlaps
  // publication and stays separate rather than being added to this total.
  uint64_t reserved_bytes{},private_peak_bytes{},private_copy_bytes{},total_ns{};
  bool copy_counter_saturated{};
  bool attempted{},baseline_verified{},checkpoint_available{},family_available{};
  bool round_complete{},all_contexts_complete{},next_steering_ready{},cancelled{};
  // Chart gain requires exact completed postchart + verified attaining witness;
  // unavailable is not a zero gain, and subtraction is never unsigned-wrapped.
  bool final_family_witness_verified{},final_span_optimum_available{},chart_gain_available{};
  // incumbent_union_added observes historical successful add; a later fallback
  // erases its membership authority, even though the add counter stays true.
  bool incumbent_verified{},incumbent_union_added{},union_complete{},source_family_fallback{};
};
// Resolve captured mode/controls without graph work; preserve output on
// refusal. Workspace narrows caps first. Retained selection inherits targets'
// band/count ceiling and context seed/caps; unused chart/tension stay ignored.
bool prepare_native_enrichment_round_policy(const native_enrichment_round_policy&,
    bool has_incumbent,native_enrichment_round_policy&,error&) noexcept;
// Eager reserves12roles+merge+retention+outputs. Retained holds checked session,
// RF+outputs plus the largest sequential private stage. Only operative caps
// are validated; HAS_INCUMBENT selects retained unless eager_reference.
// Reservation includes both distinct output provider LIMITS. Operative caps are finite;
// unused retention caps are ignored for max_count<=1. Invalid policy, arithmetic
// overflow or aggregate refusal preserves BYTES. Inputs are charged outside.
bool native_enrichment_round_reservation(const native_enrichment_round_policy&,
    uint64_t family_output_limit,uint64_t best_output_limit,uint64_t&,error&,bool has_incumbent=false) noexcept;
// Retained mode (incumbent && !eager_reference) checks ONE original-W session
// for structural matched/disjoint selection, active local families and joint
// chart. Returned FAMILY normal-unions(Source,RF,checkedBEST), preserving Source.
// RF value/LB/optimum lives ONLY in retained_joint, never the ordinary union.
// Legacy initial/final Source chart/tension stay unattempted; no surrogate tau
// or extra-chart gain is reported. Union refusal preserves Source plus checked
// best with unproved membership; unary topology is never silently contracted.
// Next steering is explicitly unavailable until a fresh actual BEST/FAMILY
// frame is selected. Old Source/original-W IDs never become next-target IDs.
// SOURCE is immutable ordinary grammar. Optional INCUMBENT is independently
// whole-rechecked against original observations and explicitly union-added;
// before this edit it is only a global UB, never a SOURCE LB/steering witness.
// Outputs begin empty in distinct caller-owned providers different from inputs.
// Providers outlive outputs. No input is mutated. Normal merge_dag unions whole
// outcomes; every target retains one fixed baseline/exterior. Outcome leases
// are ingested synchronously, never retained; no whole graph per proposal.
// Eager initial steering uses the Source-basis witness even if prior global best
// differs. When NEXT_STEERING_READY, NEXT_TARGETS name the published BEST
// runtime IDs in the new FAMILY; no stale initial-witness IDs are reused.
// Context observer retains its normal lease; outcome_sink must be null.
// True grants finalized owned FAMILY plus independently whole-verified BEST no
// worse than baseline or prior incumbent. Downstream cap/refusal can preserve
// this checkpoint while ROUND_COMPLETE/NEXT_STEERING_READY stay false and
// DEFERRED_ERROR records the reason. Global best and current-family witness
// stay distinct. Poisoned union falls back to SOURCE (explicit flag); its best
// need not be a member and never receives a current-family bound claim.
// The normal merger still refuses canonical degenerate unary/self-edge or cycle
// histories. Such refusal preserves the checkpoint; unary topology is never
// silently contracted to manufacture a completed round.
// Downstream cancellation may also return a checkpoint with CANCELLED true,
// never a partial numeric result or completed steering.
// False grants no output authority; partial outputs are safely destructible and
// all inputs remain intact. ALL_CONTEXTS_COMPLETE preserves sampled/full/capped
// distinctions.
// ROUND_COMPLETE means the bounded workflow: eager includes fresh steering;
// retained requires complete owned identity-containing RF, completed exact RF
// join and Source-preserving union (vacuous RF/join for empty selection). Local
// search/capture caps do not block this bounded completion; their exhaustion
// status remains separate in ALL_CONTEXTS_COMPLETE and deferred diagnostics.
// Retained next steering is separately unavailable. Neither is global optimum.
// Each operative stage has
// an explicit finite policy, no silent refill. No files or retained sessions.
bool run_native_enrichment_round(const graph& source,const graph* incumbent,
    graph& family,const load_options& family_options,graph& best,const load_options& best_options,
    native_enrichment_round_policy,native_enrichment_round_report&,error&,ogi::stop_token={}) noexcept;
} // namespace ogi_phylo
