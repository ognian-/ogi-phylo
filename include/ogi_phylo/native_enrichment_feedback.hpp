#pragma once
#include <ogi_phylo/native_enrichment_round.hpp>
#include <ogi_phylo/native_grammar_price.hpp>
namespace ogi_phylo {
enum class native_enrichment_feedback_mode : uint8_t {off,observe,steer};
enum class native_enrichment_checkpoint_status : uint8_t {unattempted,refused,incomplete,exact,invalid};
enum class native_enrichment_checkpoint_stage : uint8_t {none,price,preparation,solve,frontiers,emission,embedding,assignment,verification,map,complete};
// Provider-lifetime snapshots: reusable empty output banks retain historical
// peak/copy/allocation counters. These are not fresh per-checkpoint deltas.
struct native_enrichment_feedback_budget {uint64_t limit_bytes{},current_bytes{},peak_bytes{},scratch_peak_bytes{},copy_bytes{},allocations{};};
struct native_enrichment_checkpoint_policy {
 native_grammar_price_limits price{};dag_fitch_chart_limits chart{};
 native_chart_frontier_summary_limits frontiers{};
 fitch_options assignment{.max_node_site_work=600000000000ULL};
 // Ordinary materialization consumes the SAME captured chart remaining WORK;
 // EMISSION_WORK is an additional call ceiling, never an independent refill.
 uint64_t emission_work{600000000000ULL},map_work{10000000},publication_work{600000000000ULL};
 // Meter = price + chart(including emission) + frontier summary + map proof
 // + whole assignment/verification node_site_cells and edge_site_cells once.
 uint64_t max_work{2000000000000ULL};
 uint64_t chart_bytes{uint64_t{2}<<30},role_bytes{uint64_t{128}<<20},retained_bytes{uint64_t{256}<<20},aggregate_bytes{uint64_t{8}<<30};
 // Optional caller observation excluding Source provider; not an ownership
 // receipt or extra allowance. Unknown caller holdings are never claimedzero.
 uint64_t caller_held_bytes{};bool caller_held_bytes_known{};
};
struct native_enrichment_feedback_policy {
 native_enrichment_feedback_mode mode{native_enrichment_feedback_mode::off};
 native_enrichment_checkpoint_policy checkpoint{};
 // Active modes: max_checkpoints0..8 and total WORK0..UINT64_MAX-1;
 // zero disables that allowance. Cadence is positive finite, first trial due.
 uint64_t max_checkpoints{2},every_rounds{1},max_total_work{4000000000000ULL};
 // Peak pressure/estimates use checkpoint-PRIVATE provider high-water proxies,
 // never a safe whole-operation peak. Held owners are separately hard-reserved.
 // Heuristic soft costs; no final-work or peak bound is inferred from them.
 uint64_t work_soft_limit{100000000000ULL},peak_soft_limit{uint64_t{2}<<30};
 // Pressure only narrows existing positive proposal/retention ceilings. Keep
 // one carrier and an extra response when the original count permits them.
 uint64_t pressure_max_selected{1},pressure_max_outcomes{2};
 // Cumulative cost-pressured neutral exploration admitted before deferral;
 // bounded additionally by the ordinary admission neutral allowance.
 uint64_t neutral_exploration_rounds{1};
};
// STATUS/cost_complete describe the requested checkpoint operation. Exact chart
// value may survive a later bounded emission/publication refusal while STATUS
// remains incomplete/censored and no owned witness is published.
struct native_enrichment_checkpoint_report {
 native_enrichment_checkpoint_status status{native_enrichment_checkpoint_status::unattempted};
 native_enrichment_checkpoint_stage stage{native_enrichment_checkpoint_stage::none};
 native_grammar_price_report price{};dag_fitch_chart_metrics chart{};
 native_chart_frontier_summary frontiers{};dag_fitch_chart_witness_metrics materialization{};
 fitch_metrics assignment{};fitch_validation_metrics verification{};error problem{},publication_error{};
 // GENERATION is a caller's call-local immutable candidate tag, not a content
 // hash or a trusted score/ownership receipt. Counts come from actual Source.
 uint64_t generation{},source_nodes{},source_edges{},source_columns{};
 uint64_t metered_work{},publication_work{},map_work{},reserved_bytes{},private_peak_bytes{},private_copy_bytes{},total_ns{};
 uint64_t preparation_ns{},solve_ns{},emission_ns{},embedding_ns{},publication_ns{},map_ns{};
 uint64_t whole_total{},actual_ua{};
 native_enrichment_feedback_budget owner{},scratch{},working{},raw{},output{};
 uint64_t source_provider_current_bytes{},source_provider_peak_bytes{},caller_held_bytes{},coexistence_observed_peak_bytes{};
 bool caller_held_bytes_known{}; // explicit provider-charge milestone, never RSS
 bool attempted{},price_complete{},frontiers_complete{},cost_complete{},censored{},cancelled{};
 bool family_value_available{},family_value_exact{},family_lower_bound_available{};
 bool published{},whole_verified{},family_member_verified{},copy_counter_saturated{};
 // Value/LB belong only to this actual whole Source grammar generation. A
 // refused/capped prefix is NOT a final cost, nonwinner, optimum or zero estimate.
};
// Pure validation/reservation of all checkpoint-private role LIMITS and optional
// output. Caller separately holds Source/current candidate/global BEST. Output
// bytes may be0 only when no output graph is requested, ignoring unused whole
// publication/retention limits. BYTES preserved onfalse.
bool native_enrichment_checkpoint_reservation(const native_enrichment_checkpoint_policy&,
 uint64_t output_limit,uint64_t& bytes,error&) noexcept;
// Immutable actual whole Source ONLY: ordinary price + reference-UA native chart,
// never RF/profile substitution. No trusted baseline scalar/session input. With
// nonnull output/options, completed exact chart may materialize, whole-reassign,
// independently verify original observations/literal TOTAL/actualUA and Source
// embedding into one fresh owned TREE. Earlier external BEST remains caller-owned.
// Exact family value and owned verified witness are separate availability facts.
// Resource refusal returns true with explicit refused/incomplete metrics, without
// invalidating a completed retained round. Semantic contradictions returnfalse.
// Configuration/token/provider alias refusal preserves report/output. Output and
// provider, when supplied, are fresh/distinct; partial failed output destroy-only.
// Cancellation is explicit, never inferred from a known semantic failure.
bool checkpoint_native_enrichment_source(const graph& source,uint64_t generation,
 graph* output,const load_options* output_options,native_enrichment_checkpoint_policy,
 native_enrichment_checkpoint_report&,error&,ogi::stop_token={}) noexcept;
struct native_enrichment_feedback_input {
 uint64_t candidate_generation{},source_nodes{},source_edges{},candidate_nodes{},candidate_edges{};
 uint64_t before_best{},candidate_best{},neutral_exploration_spent{},next_seed{};
};
enum class native_enrichment_feedback_reason : uint8_t {none,off,observe,stale,unknown,measured_pressure,censored_pressure,predicted_pressure,neutral_exploration,neutral_defer};
struct native_enrichment_feedback_decision {
 native_enrichment_feedback_reason reason{native_enrichment_feedback_reason::none};
 uint64_t generation{},estimated_work{},estimated_peak_bytes{},next_selected{},next_outcomes{},next_seed{};
 bool next_explore_first{}; // actual next single-carrier exploration policy
 // CURRENT requires matching attempted scope, or an explicit current policy
 // resource refusal; an unavailable/default unattempted report is not current.
 // COST_AVAILABLE means complete uncensored measured cost. ESTIMATE_AVAILABLE
 // additionally requires checked projection; estimates are always uncertain.
 bool current{},cost_available{},estimate_available{},estimate_uncertain{},pressure{},steered{};
 bool defer_neutral{},spend_neutral_exploration{};
};
// Pure heuristic only. NEXT starts from captured ceilings and may only narrow
// them/choose a new deterministic seed; no owner/score/optimality authority is
// conferred. Freshness requires the exact candidate generation and dimensions.
// Censored/refused costs may cause pressure, never a calibrated final estimate.
// Complete measured costs may yield UNCERTAIN next-batch estimates: measured
// candidate cost * max(candidate nodes+edges,source nodes+edges)/(source nodes
// +edges), checked ceiling division. This repeats the last counted growth and
// is neither a final-work bound nor a linearity claim.
// Off/observe preserve NEXT and never defer/spend; stale/unknown signals cannot
// become current facts. A finite neutral exploration reserve survives pressure.
// Invalid configuration/arithmetic preserves NEXT and DECISION onfalse.
bool validate_native_enrichment_feedback_policy(const native_enrichment_feedback_policy&,error&) noexcept;
bool decide_native_enrichment_feedback(const native_enrichment_feedback_policy&,
 const native_enrichment_checkpoint_report&,const native_enrichment_feedback_input&,
 native_enrichment_round_policy& next,native_enrichment_feedback_decision&,error&) noexcept;
} // namespace ogi_phylo
