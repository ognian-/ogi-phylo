#pragma once
#include <ogi_phylo/native_chart_part.hpp>
#include <ogi_phylo/native_context_boundary.hpp>
#include <ogi_phylo/native_context_compose.hpp>
namespace ogi_phylo {
inline constexpr size_t native_context_chart_variant_capacity=16;
enum class native_context_chart_stage : uint8_t {none,witness,extract,match,variants,enrichment,local_union,boundary,chart,materialization,graft,checkpoint_sink,complete};
enum class native_context_chart_producer : uint8_t {none,charted_graft,context_checkpoint,witness_checkpoint};
// chart_exact means this lease is a CHARTED_GRAFT attaining its exact scoped
// value, never merely an exact value alongside a different fallback tree.
struct native_context_chart_checkpoint {uint64_t source_root{},witness_carrier{},total{},ua{};bool chart_exact{},strict_improvement{};};
using native_context_chart_sink=bool(*)(void*,const graph&,const native_context_chart_checkpoint&,error&) noexcept;
struct native_context_chart_policy {
 native_chart_part_extraction_limits extraction{};dag_fitch_chart_limits chart{};native_context_boundary_limits boundary{};
 native_context_limits enrichment{.max_target_leaves=2048,.max_work=2000000000,.max_trials=1000000,.outcomes={.max_count=3}};
 fitch_options assignment{};uint64_t warm_sample_limit{8},max_source_variants{8},matching_work{100000000},graft_work{600000000000ULL};
 uint64_t role_bytes{uint64_t{128}<<20},merge_bytes{uint64_t{512}<<20},aggregate_bytes{uint64_t{8}<<30};
 bool enrich{true},warm_starts{};native_context_chart_sink checkpoint_sink{};void* checkpoint_context{};
};
struct native_context_chart_report {
 native_context_chart_stage stage{native_context_chart_stage::none};native_context_chart_producer producer{native_context_chart_producer::none};error deferred_error{},sink_error{},warm_sampling_error{};
 native_chart_part_extraction_report initial_extraction{};native_context_boundary_report boundary{};
 dag_fitch_chart_metrics chart{};dag_fitch_chart_witness_metrics materialization{};native_context_graft_report graft{};native_context_report enrichment{};
 fitch_metrics witness_assignment{};fitch_validation_metrics witness_verification{};
 uint64_t source_root{},witness_carrier{__UINT64_MAX__},part_leaves{},baseline_total{},baseline_ua{},whole_total{},whole_ua{};
 uint64_t source_variants_available{},source_variants_retained{},source_variant_roots[native_context_chart_variant_capacity]{};
 uint64_t warm_candidates{},warm_sampling_failures{},warm_sampling_ns{},warm_sampling_copy_bytes{};
 uint64_t local_inputs{},context_inputs{},matching_work{},extraction_work{},extraction_validation_ns{},reserved_bytes{},private_peak_bytes{},private_copy_bytes{},total_ns{};
 // When reused, copied assignment/verification/boundary metrics describe the
 // once-shared receipt; their timings are not newly performed regional work.
 bool witness_check_reused{},boundary_preparation_reused{};
 bool attempted{},witness_verified{},observations_verified{},clade_matched{},variants_truncated{},local_union_complete{},local_family_contains_witness{},boundary_ready{},materialized{},whole_verified{},published{},improved{},completed{},cancelled{};
 bool graft_family_optimum_available{},source_bound_available{},original_source_membership_available{},checkpoint_sink_called{},checkpoint_sink_succeeded{},copy_counter_saturated{};
};
// Reserve thirteen private ROLE limits, local MERGE, optional retention and output.
// Caller charges held input ownership separately. Bad policy preserves BYTES.
bool native_context_chart_reservation(const native_context_chart_policy&,uint64_t output_limit,uint64_t&,error&) noexcept;
// Mandatory current whole WITNESS is freshly reassigned in the already reserved
// RAW role, independently verified, then that temporary is retired before local
// materialization. Matching/boundary/search KEEP ORIGINAL INPUT runtime IDs.
// The whole witness is independently rechecked against Source
// observations; it is never replaced by a weaker Source seed for steering.
// Match selected Source clade by exact named leaves/observations (at least two).
// LCA's COMPLETE descendant set must equal the clade; extra leaves refuse.
// Carrier is
// the DEEPEST witness node containing those leaves (LCA); unary ancestors with
// the same leafset remain in the unchanged exterior, never silently contracted.
// Bounded Source root variants with the same exact clade (selected root first,
// then runtime order; valid maximum1..16) and ALWAYS the witness part are
// normal-unioned locally, even after Source variant truncation. Optional
// bounded context restarts add checked primary/extra local topologies; no whole
// graph per proposal. This explicitly EDITED graft family can exceed the original
// Source span. Its exact coupled optimum is no original Source/global bound.
// Whole materialization uses exact outside masks, fresh graft assignment and
// independent verification; local stored labels/scores grant no whole authority.
// Successful output is a whole verified chart graft or preserved witness/context
// checkpoint; it may follow a chart cap and need not improve WITNESS. Caller
// retains its baseline separately. COMPLETED includes declared enrichment and
// exact chart completion; graft-family optimum has its own availability flag.
// False grants no output authority; partial output is destroy-only. Input graphs
// remain immutable. All providers outlive their graphs and joined calls; output
// is fresh and distinct from input providers. Numeric/provider caps are finite.
// Exact scoped graft-family VALUE may survive RESOURCE-limited emission/graft
// failure; invalid/malformed semantic contradiction withdraws its authority.
// Literal chart metrics remain diagnostic. A value is no whole-witness receipt.
// After outside/witness-part preparation, chart caps attempt a checked witness/
// context fallback through the SAME finite graft_work and output provider. If
// that publication also refuses, false grants no output; no budget is refilled.
// Optional sink is called at most once for the final successful owned output,
// as a synchronous read-only whole-checkpoint lease; normal union
// may consume it, but sink success alone establishes no Source membership. Sink
// refusal is recorded separately, makes COMPLETED false and cannot erase a
// valid true/published/whole_verified output. No baseline-improvement guarantee.
// Call and policy.chart cancellation are call borrows: an absent call token
// inherits the policy token; distinct nonempty tokens refuse before mutation.
// The resolved token governs every joined stage. Reservation validates operative
// assignment tile/access/emission and enrichment engine as well as numeric caps.
bool run_native_context_chart(const graph& source,const graph& current_witness,uint64_t source_root,
 graph& output,const load_options& output_options,native_context_chart_policy,
 native_context_chart_report&,error&,ogi::stop_token={}) noexcept;
// One invocation, at most eight explicit Source-runtime roots and ORIGINAL
// frozen WITNESS throughout. Shared observations/name join/outside preparation
// is private to this call; no caller-forgeable verification receipt is accepted.
// Regions are independent fixed-exterior searches, never implicit rebases or a
// joint optimum. Repeated/nested/overlapping roots are legal and stay explicit.
inline constexpr size_t native_context_portfolio_capacity=8;
struct native_context_portfolio_policy {
 native_context_chart_policy region{};
 native_context_witness_limits witness{};
 // Independent finite allowance for EACH shared phase (witness preparation
 // and one outside batch); this never raises any regional search/chart cap.
 // Their summed SHARED_WORK may exceed this scalar; no aggregate cap is claimed.
 uint64_t shared_work_limit{20000000000ULL};
 // Shared witness owner, one region, retained best and current candidate are
 // charged simultaneously. Each regional phase keeps its own declared cap.
 uint64_t shared_bytes{uint64_t{128}<<20},boundary_bytes{uint64_t{128}<<20},retained_bytes{uint64_t{256}<<20};
 uint64_t aggregate_bytes{uint64_t{16}<<30};
};
struct native_context_portfolio_report {
 native_context_chart_report regions[native_context_portfolio_capacity]{};
 error region_errors[native_context_portfolio_capacity]{},deferred_error{};
 native_context_witness_report shared_witness{};native_context_boundary_batch_report boundary_batch{};
 fitch_metrics witness_assignment{};fitch_validation_metrics witness_verification{};
 uint64_t requested{},attempted{},skipped{},completed_regions{},capped_regions{},published_regions{};
 uint64_t baseline_total{},baseline_ua{},best_total{},best_ua{},best_region{__UINT64_MAX__};
 uint64_t planning_work{},planning_extraction_work{},planning_validation_ns{},planning_ns{};
 uint64_t shared_work_limit{},shared_work{},shared_prepare_ns{},shared_peak_bytes{},shared_copy_bytes{};
 uint64_t metered_work{},reserved_bytes{},private_peak_bytes{},private_copy_bytes{},total_ns{};
 // Prepared calls retain baseline score/UA, with fresh WORK/NS/counters zero.
 // Round/session receipt owns the sole actual baseline/shared preparation cost.
 bool witness_check_reused{},shared_preparation_reused{},source_observations_reused{};
 bool attempted_call{},witness_verified{},observations_verified{},published{},whole_verified{},improved{},completed{},cancelled{},copy_counter_saturated{},work_counter_saturated{};
};
// Finite aggregate reservation includes all simultaneously held role LIMITS,
// not just current usage. BYTES and output/report are unchanged on bad policy.
bool native_context_portfolio_reservation(const native_context_portfolio_policy&,
 uint64_t output_limit,uint64_t&,error&) noexcept;
// ROOTS is a call-borrowed array of 1..8 Source-runtime node IDs. MODE is set
// through region.enrich/warm_starts: chart only, random only, or warm+random.
// !region.enrich ignores the nonoperative warm flag and performs no warm work.
// Warm mode draws region.warm_sample_limit local minimum-record trees (default8,
// valid1..16), fairly distributed over retained Source variants with seeded
// repeated tie draws when variants are fewer than the pool, then uses
// exact coupled WHOLE Q to rank/dedup against identity. Up to min(3,starts-1)
// within regret8 of the BEST exact Q among identity and all scored candidates
// are admitted; identity is restart0 and random starts fill the declared
// total region.enrichment.starts (0 means8). Rejected/duplicate seeds consume
// work but no restart. A failed warm sampling prepass leaves high-level
// COMPLETED false even if all random-filled restarts finish; its cause is
// retained separately. Malformed/incompatible seed graphs refuse that region.
// WITNESS is freshly assigned/verified once; original runtime IDs are retained.
// Best is min(checked baseline, every independently whole-verified region),
// with deterministic earlier ties. Later refusal/cancellation preserves this
// owned checked best. False grants no output authority. A true baseline-only
// result may be incomplete. Per-region errors and caps remain visible; no
// addition of overlapping gains or Source/global bound transfer is permitted.
// METERED_WORK is a saturating sum of shared preparation and reported regional
// matching/extraction/boundary/chart/search/retention/publication numerical work;
// saturation sets WORK_COUNTER_SATURATED. It is not total CPU instructions:
// graph validation/allocation, min-sampling and full-Fitch work have separate
// finite graph/provider/site admission limits. No aggregate numeric work
// hardceiling is claimed: <=8 regions and finite phase caps bound the work.
// Source/Witness/roots remain immutable; output fresh and providers distinct.
// All private owners retire before return. No borrowed preparation escapes.
// Optional region sink is invoked for each successful regional whole output,
// at most once per region; sink refusal preserves that owned candidate but
// makes the portfolio incomplete. No implicit normal union is performed.
bool run_native_context_chart_portfolio(const graph& source,const graph& witness,
 const uint64_t* roots,size_t count,graph& best,const load_options&,
 native_context_portfolio_policy,native_context_portfolio_report&,error&,
 ogi::stop_token={}) noexcept;
// Owned fixed-scaffold grammar production; no chart or whole publication.
// Local-only construction ignores unused region graft_work, chart numerical
// work/combinations/states/patterns and primary/extra whole-publication caps.
// Source/local graph node/edge, local search/retention and emission caps remain
// operative; ordinary eager chart/portfolio validators are unchanged.
struct native_context_enrich_policy {
 native_context_portfolio_policy portfolio{};
 native_context_compose_limits composition{};
 uint64_t local_family_bytes{uint64_t{512}<<20},local_emission_work{100000000};
 native_context_local_capture_limits capture{};
 // Optional final-endpoint response delivery, separate from the mandatory
 // topology/family sink. Its finite owner/scratch reservation is sequential
 // across regions; an unavailable optional reservation leaves the family path.
 native_context_response_capture response_capture{};
 native_context_preparation_mode preparation_mode{native_context_preparation_mode::active};
};
struct native_context_enrich_report {
 // Only checked BASELINE, shared/planning and regional preparation/search
 // fields are used. Its best/output/whole-publication fields remain unavailable.
 native_context_portfolio_report preparation{};
 native_context_local_report local[native_context_portfolio_capacity]{};
 native_context_compose_report composition{};
 uint64_t local_families{},local_outcomes{},neutral_outcomes{},local_emission_work{},local_emission_ns{},local_emission_copy_bytes{};
 uint64_t local_family_peak_bytes{},local_family_copy_bytes{},reserved_bytes{},private_peak_bytes{},private_copy_bytes{},total_ns{};
 bool local_q_available[native_context_portfolio_capacity]{};
 uint64_t local_q[native_context_portfolio_capacity]{};
 // Contains W topology plus original terminal observations in the topology
 // span; normalized labels need not preserve its old LABELED internal parse.
 bool attempted{},family_published{},contains_checked_witness{},completed{},cancelled{},copy_counter_saturated{};
 // Owned grammar grants no coherent tree, score/UA or Source-span receipt.
 bool whole_score_available{},whole_verified{},source_bound_available{},original_source_membership_available{};
 uint64_t response_capture_reserved_bytes{};
 error response_capture_error{};
 bool response_capture_requested{},response_capture_admitted{},response_capture_refused{};
};
bool native_context_enrich_reservation(const native_context_enrich_policy&,
 uint64_t output_limit,uint64_t&,error&) noexcept;
// Sink-off/MODE0 adds no response reservation or work. When the valid optional
// owner+scratch limits cannot fit aggregate capacity, response delivery is
// declined separately and the original family operation remains operative.
// Local response WORK/copies are additional to search and counted once in
// preparation.metered_work/private_copy_bytes. Delivery completion and errors
// stay separate from primary search/family COMPLETED and ownership authority.
// ROOTS1..8 is a call borrow in SOURCE runtime frame. Every requested clade
// must match frozen original WITNESS exactly and be a distinct proper carrier;
// duplicate/nested/overlapping requests refuse without selecting a subset.
// Output is fresh ordinary reference-UA ownership, distinct from input owners.
// Baseline W is freshly assigned/independently verified once. Local families
// always normal-union its identity part, retained Source variants and available
// local search arrivals. Neutral capture is optional/capped; strict descent and
// proposal eligibility are unchanged. Leases become OWNED families in-call.
// All family root alternatives are spliced into their fixed clade slots in one
// W scaffold, preserving unary/n-ary shape, without Cartesian enumeration.
// Internal labels may be reference; original terminal observations stay exact.
// This edited grammar is not a parse/bound of the original SOURCE.
// NO chart solve or whole-TOTAL/UA receipt is produced. local_q_available/Q
// describes an actually delivered single-carrier endpoint under frozen-W
// exterior, never a local-family optimum or joint parse. Q values do not add.
// MODE0 (!region.enrich) retains Source+witness only, MODE1 adds random local
// search, MODE2 warm+random. Baseline TOTAL/UA remain baseline-only.
// MODE0 performs no outside preparation. ACTIVE uses invocation-private fresh
// checks and exact carrier-variable ORIGINAL classes plus inactive constants;
// FULL_REFERENCE retains the independent all-column preparation. Neither mode
// accepts a caller-supplied verification flag/score. Counts/work retain original
// class weights; actual whole UA remains a later whole-witness measurement.
// Valid capped local search may produce a complete grammar, COMPLETED=false;
// every requested identity-containing family must remain owned and sound.
// Structural/extraction/merge/missing-family/composition failure hard-fails;
// no partial/subset artifact is published. Failed output is destroy-only.
// FAMILY's mutation-record count is never a score. All phase/provider bounds
// are finite; local_family_bytes covers all retained families simultaneously.
// local_emission_work is cumulative over all emissions, never refilled.
// External whole checkpoint sinks are unsupported. Inputs/preparation remain
// immutable; private owners retire before return. Output survives retirement
// of Source/Witness/preparation and is usable by ordinary sample/merge/chart.
bool run_native_context_enrich(const graph& source,const graph& witness,
 const uint64_t* roots,size_t count,graph& family,const load_options&,
 native_context_enrich_policy,native_context_enrich_report&,error&,
 ogi::stop_token={}) noexcept;
} // namespace ogi_phylo
