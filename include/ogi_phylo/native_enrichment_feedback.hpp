#pragma once
#include <ogi_phylo/native_enrichment_round.hpp>
#include <ogi_phylo/native_grammar_price.hpp>
#include <ogi_phylo/dag_fitch_chart_extension.hpp>
#include <ogi_phylo/native_enrichment_response.hpp>
namespace ogi_phylo {
enum class native_enrichment_feedback_mode : uint8_t {off,observe,steer};
enum class native_enrichment_feedback_update : uint8_t {incremental,cold};
enum class native_enrichment_checkpoint_fallback : uint8_t {refuse,cold};
enum class native_enrichment_checkpoint_route : uint8_t {unattempted,cold_reference,retained_initialize,retained_repair,retained_unchanged,retained_refused,cold_fallback};
enum class native_enrichment_checkpoint_status : uint8_t {unattempted,refused,incomplete,exact,invalid};
enum class native_enrichment_checkpoint_stage : uint8_t {none,price,preparation,solve,frontiers,emission,embedding,assignment,verification,map,complete};
// Provider-lifetime snapshots: reusable empty output banks retain historical
// peak/copy/allocation counters. Retained routes also reuse the private role
// providers; cold-reference/fallback role rows are invocation-local histories.
// These are not fresh per-checkpoint deltas. Retained private_copy_bytes sums
// session-lifetime copies, plus the cold invocation when fallback is used.
struct native_enrichment_feedback_budget {uint64_t limit_bytes{},current_bytes{},peak_bytes{},scratch_peak_bytes{},copy_bytes{},allocations{};};
struct native_enrichment_checkpoint_policy {
 native_grammar_price_limits price{};dag_fitch_chart_limits chart{};
 dag_fitch_chart_extension_limits extension{};
 native_enrichment_response_limits response{};
 uint64_t source_snapshot_bytes{uint64_t{512}<<20},max_session_calls{8},session_max_work{8000000000000ULL};
 native_enrichment_checkpoint_fallback fallback{native_enrichment_checkpoint_fallback::refuse};
 native_chart_frontier_summary_limits frontiers{};
 fitch_options assignment{.max_node_site_work=600000000000ULL};
 // Ordinary materialization consumes the SAME captured chart remaining WORK;
 // EMISSION_WORK is an additional call ceiling, never an independent refill.
 uint64_t emission_work{600000000000ULL},map_work{10000000},publication_work{600000000000ULL};
 // Meter = price + chart(including emission) + optional response prepare/finish
 // + frontier summary + map proof
 // + whole assignment/verification node_site_cells and edge_site_cells once.
 uint64_t max_work{2000000000000ULL};
 uint64_t chart_bytes{uint64_t{2}<<30},role_bytes{uint64_t{128}<<20},retained_bytes{uint64_t{256}<<20},aggregate_bytes{uint64_t{8}<<30};
 // Optional caller observation excluding Source provider; not an ownership
 // receipt or extra allowance. Unknown caller holdings are never claimedzero.
 uint64_t caller_held_bytes{};bool caller_held_bytes_known{};
};
struct native_enrichment_parent_context_policy {
 // Actual parent/sibling search suggestions, never whole-gain or membership.
 bool enabled{};
 uint64_t max_requests{2},max_parent_leaves{128};
};
struct native_enrichment_feedback_policy {
 native_enrichment_feedback_mode mode{native_enrichment_feedback_mode::off};
 native_enrichment_feedback_update update{native_enrichment_feedback_update::incremental};
 native_enrichment_checkpoint_policy checkpoint{};
 native_enrichment_parent_context_policy parent_context{};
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
// Optional response availability has its own scope. Its bounded refusal does
// not make an otherwise completed whole checkpoint incomplete or censored.
struct native_enrichment_checkpoint_report {
 native_enrichment_checkpoint_status status{native_enrichment_checkpoint_status::unattempted};
 native_enrichment_checkpoint_stage stage{native_enrichment_checkpoint_stage::none};
 native_enrichment_checkpoint_route route{native_enrichment_checkpoint_route::unattempted};
 native_grammar_price_report price{};dag_fitch_chart_metrics chart{};
 native_chart_frontier_summary frontiers{};dag_fitch_chart_witness_metrics materialization{};
 native_enrichment_response_report response{};
 fitch_metrics assignment{};fitch_validation_metrics verification{};error problem{},publication_error{};
 // GENERATION is a caller's call-local immutable candidate tag, not a content
 // hash or a trusted score/ownership receipt. Counts come from actual Source.
 uint64_t generation{},source_nodes{},source_edges{},source_columns{};
 // RETAINED_GENERATION identifies the last owned retained Source by caller tag;
 // it may differ from GENERATION after a refused new candidate. Only current
 // readiness grants numerical authority to the candidate named by GENERATION.
 uint64_t retained_generation{},chart_work_delta{},lifetime_work{},session_calls{},snapshot_copy_bytes{},fallback_prefix_work{};
 bool current_source_ready{},repair_ready{},reused_frontiers{},incremental_accepted{},cold_fallback_used{},owner_exhausted{};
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
 native_enrichment_checkpoint_report&,error&,ogi::stop_token={},
 const native_enrichment_response_request* response_request=nullptr) noexcept;
// Caller-owned lifetime, with explicit finite control storage and two owned
// Source snapshots. Reset/destruction retires all chart/graph ownership. No
// Source argument or output provider is borrowed after checkpoint returns.
struct native_enrichment_checkpoint_session_report {
 native_enrichment_checkpoint_policy policy{};native_enrichment_checkpoint_report last{};
 uint64_t calls{},lifetime_work{},generation{},reserved_bytes{},owned_bytes{},peak_bytes{};
 bool active{},has_source{},current_source_ready{},owner_exhausted{};
};
class native_enrichment_checkpoint_session {
 struct state;state* state_{};memory_budget* control_{};
 native_enrichment_checkpoint_policy policy_{};native_enrichment_checkpoint_report last_{};
 uint64_t calls_{},work_{};bool blocked_{};error poisoned_{};
 public:
 native_enrichment_checkpoint_session() noexcept=default;
 ~native_enrichment_checkpoint_session();
 native_enrichment_checkpoint_session(const native_enrichment_checkpoint_session&)=delete;
 native_enrichment_checkpoint_session& operator=(const native_enrichment_checkpoint_session&)=delete;
 // Lightweight metadata capture; owned state allocates only on checkpoint.
 // CONTROL is a dedicated provider, live through reset/destruction.
 // Idempotent only for the same control provider and captured policy. A
 // mismatch refuses; it never resets or replenishes an existing owner.
 bool initialize(memory_budget& control,native_enrichment_checkpoint_policy,error&) noexcept;
 bool compatible(const native_enrichment_checkpoint_policy&) const noexcept;
 bool active() const noexcept;bool owns_provider(const memory_budget*) const noexcept;void reset() noexcept;
 uint64_t reserved_bytes() const noexcept;uint64_t owned_bytes() const noexcept;uint64_t peak_bytes() const noexcept;
 bool inspect(native_enrichment_checkpoint_session_report&,error&) const noexcept;
 // Per-call report.metered_work is DELTA work. Lifetime chart caps and
 // session_max_work/call count remain cumulative. Resource exhaustion never
 // silently retries cold; only checked unsupported/nonadditive extension may
 // use explicit fallback=cold from remaining original chart/session quotas.
 // Such a fallback closes retained reuse until explicit reset; it cannot
 // replenish the old owner. Its chart.work is the fresh cold counter, while
 // chart_work_delta includes all newly paid chart work and fallback_prefix_work
 // records the earlier refused prefix already included in metered_work.
 // Existing coherent rows are reused via the normal kernel extension API.
 // Old snapshots retire only after both chart graph borrows rebind. Failed
 // current repair never grants stale previous-generation numerical authority.
 // A hard semantic failure after actual Source adoption quarantines that owner:
 // inspect reports no readiness and later calls preserve the cause until reset.
 bool checkpoint(const graph&,uint64_t generation,graph* output,const load_options*,
   native_enrichment_checkpoint_policy,native_enrichment_checkpoint_report&,error&,ogi::stop_token={},
   const native_enrichment_response_request* response_request=nullptr) noexcept;
};
// Session owner and both snapshots coexist with output/private phase roles.
// CONTROL_LIMIT is charged explicitly. Outputs preserved on refusal.
bool native_enrichment_checkpoint_session_reservation(const native_enrichment_checkpoint_policy&,
 uint64_t control_limit,uint64_t output_limit,uint64_t& bytes,error&) noexcept;
struct native_enrichment_feedback_input {
 uint64_t candidate_generation{},source_nodes{},source_edges{},candidate_nodes{},candidate_edges{};
 uint64_t before_best{},candidate_best{},neutral_exploration_spent{},next_seed{};
 const graph* candidate_source{};
};
enum class native_enrichment_feedback_reason : uint8_t {none,off,observe,stale,unknown,measured_pressure,censored_pressure,predicted_pressure,neutral_exploration,neutral_defer,propagated_response,parent_context};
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
 // Immediate EXACT candidate graph loan, usable only after that candidate is
 // admitted. Rejected candidate coordinates never steer a later Source.
 // With no parent loan, MAX_PARENT_LEAVES reports the captured parent policy;
 // an active parent loan reports its additionally narrowed hard ceiling.
 native_context_selection_preferences preferences{};
 bool response_available{},response_preferred{};
 // Historical numeric suggestions grant no loan. Only exact-Source PREFERENCES
 // can activate them after candidate admission; selection proves eligibility.
 native_chart_part_parent_request parent_suggestions[native_chart_part_capacity]{};
 uint64_t parent_suggested{},parent_suggestions_omitted{},parent_duplicates{};
 bool parent_context_available{},parent_context_planned{};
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
