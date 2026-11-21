#pragma once
#include <ogi_phylo/native_enrichment_round.hpp>
namespace ogi_phylo {
inline constexpr uint64_t native_enrichment_max_rounds=8;
enum class native_enrichment_admission_stop : uint8_t {none,round_limit,no_growth,neutral_limit,growth_limit,work_limit,incomplete,failed,cancelled};
struct native_enrichment_admission_policy {
  native_enrichment_round_policy round{};
  // Neutral allowance is cumulative across this call, never reset by a gain.
  // Neutral/growth caps may be zero; max_rounds must be1..8.
  uint64_t max_rounds{3},max_neutral_rounds{1};
  uint64_t max_added_nodes{4096},max_added_edges{16384};
  // Payload = N*sizeof(node)+E*sizeof(edge)+M*sizeof(mutation)+A*sizeof(int32_t)
  // +strings + (samples+annotations)*sizeof(text_ref)
  // +(outgoing+incoming+topological)*sizeof(uint64_t). Capacities, allocator
  // headers and genome/index stores are excluded; providers cap real memory.
  // Original retained SOURCE can exceed this candidate-admission cap.
  uint64_t max_family_payload_bytes{uint64_t{256}<<20};
  // Eager: chart(including emission),tension,planner,map,context publication.
  // Retained: once-shared preparation, structural selection, local preparation/
  // search/retention/emission, composition, joint profile/chart/expansion WORK.
  // Capture/response subsets are counted once inside retention. Whole validation/assignment,
  // merge and copy costs have separate finite graph/provider/Fitch caps/timers.
  uint64_t max_total_metered_work{100000000000000ULL};
  uint64_t candidate_family_bytes{uint64_t{128}<<20},candidate_best_bytes{uint64_t{128}<<20};
  uint64_t aggregate_bytes{uint64_t{12}<<30};
};
struct native_enrichment_admission_trial {
  uint64_t ordinal{},seed{},before_best{},candidate_best{},actual_ua{};
  uint64_t source_nodes{},source_edges{},candidate_nodes{},candidate_edges{},candidate_payload_bytes{};
  uint64_t reserved_work{},metered_work{};error problem{};
  native_enrichment_admission_stop stop{native_enrichment_admission_stop::none};
  bool attempted{},checkpoint_available{},union_complete{},round_complete{};
  bool strict_gain{},neutral_admitted{},family_admitted{},best_retained{};
};
struct native_enrichment_admission_report {
  native_enrichment_admission_stop stop{native_enrichment_admission_stop::none};error deferred_error{};
  native_enrichment_admission_trial trials[native_enrichment_max_rounds]{};
  // LAST attempted candidate scope, even when rejected; not output bounds.
  native_enrichment_round_report last_round{};
  fitch_metrics initial_assignment{};fitch_validation_metrics initial_verification{},best_verification{};
  uint64_t initial_fresh_checks{};
  uint64_t rounds_attempted{},rounds_admitted{},gain_admissions{},neutral_admissions{};
  uint64_t initial_best{},best_total{},best_ua{},source_nodes{},source_edges{},family_nodes{},family_edges{},family_payload_bytes{};
  uint64_t family_from_trial{__UINT64_MAX__},best_from_trial{__UINT64_MAX__};
  uint64_t work_bound_per_round{},metered_work{},reserved_bytes{},total_ns{};
  bool attempted{},family_available{},checkpoint_available{},completed{},cancelled{};
  bool source_span_preserved{},best_member_verified{},retained_next_steering_ready{};
};
// Pure validation/reservation: two candidate pairs, core private roles and both
// final output LIMITS. Retained reuses its first baseline session inside the
// core reservation, retiring it before later rounds; eager adds keeper/query.
// Caller holds inputs/producer owners.
// BYTES/WORK_BOUND preserved onfalse, including aggregate refusal. A total WORK
// budget below one work_bound is valid: it starts no round and stops cleanly.
bool native_enrichment_admission_reservation(const native_enrichment_admission_policy&,
    uint64_t family_output_limit,uint64_t best_output_limit,uint64_t& bytes,uint64_t& work_bound,error&) noexcept;
// Joined finite post-producer handoff. Immutable Source + required carried whole
// incumbent (freshly whole-Fitch reassigned/verified against original observations,
// not required alreadyoptimallabeled). INITIAL_BEST is this checked incumbent,
// never the round Source-basis witness. Each round uses last admitted
// family/globalbest. Reserve full captured-work bound before starting; debit
// actual work once. Retained admission checks the initial baseline once, lazily
// prepares shared data only after the first round is admitted, and reuses that
// genuine original-W session. Zero-round refusal performs no shared work.
// Never retry failed/incomplete/unstarted work. Strict WHOLE
// gain admits within growth/cost caps; equal-score growth spends finite neutral
// allowance. With no strict score gain, candidate N<=current N and E<=current E
// causes NO_GROWTH: a count-based heuristic stop, not proof of span equality.
// Strict WHOLE gain remains eligible even without counted growth. Growth caps
// are cumulative positive-part count growth from the initial SOURCE.
// Refused grammar never erases a better checked global tree. Best membership is
// unproved until union/admission establishes it; no bound transfers to outsiders.
// True gives finalized owned FAMILY + whole-verified BEST <= incumbent. Outputs
// and providers fresh/distinct from inputs/eachother. Providers outlive graphs.
// COMPLETE means clean finite stop (round/count/neutral/growth/WORK policy),
// never exhausted/global optimum. Failed/incomplete/cancelled core rounds give
// false COMPLETE, even if a verified useful checkpoint pair survives. A late
// refusal can return useful pair with false COMPLETE +explicit stop/defer. LAST
// round rows apply to outputs only if RETAINED_NEXT_STEERING_READY. False gives
// no output authority; partial outputs safely destructible; inputs unchanged.
bool run_admitted_native_enrichment(const graph& source,const graph& incumbent,
    graph& family,const load_options& family_options,graph& best,const load_options& best_options,
    native_enrichment_admission_policy,native_enrichment_admission_report&,error&,ogi::stop_token={}) noexcept;
} // namespace ogi_phylo
