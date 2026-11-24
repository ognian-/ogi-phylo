#pragma once
#include <ogi_phylo/fitch.hpp>

namespace ogi_phylo {
enum class native_context_engine : uint8_t {automatic,full,incremental};
enum class native_context_stop : uint8_t {none,plateau,sampled_no_gain,round_limit,work_limit,trial_limit,accept_limit,time_limit,cancelled,memory_limit,publication_failure,invalid};
enum class native_context_event_kind : uint8_t {start,accepted,finished};
inline constexpr uint64_t native_context_none=__UINT64_MAX__,native_context_max_starts=8;
inline constexpr uint64_t native_context_max_warm_candidates=16,native_context_max_warm_starts=3;
enum class native_context_start_kind : uint8_t {identity,warm,random};
// Call-only immutable local ordinary TREE leases. Local internal labels/scores
// have no authority. Every candidate is mapped by exact reference/named leaves/
// absolute genomes and repriced under the fixed exterior. Malformed candidates
// refuse the request. Exact rooted duplicates (including identity) and candidates
// above the best identity/candidate Q plus MAX_REGRET are omitted before ranking
// by score/input ordinal. At most MAX_ADMITTED (0..3) consume starts; random trees
// fill the remainder of limits.starts TOTAL (zero retains the engine default).
// Identity is always0. Omissions consume work/diagnostics, never start slots.
// A complete exact pool best may publish before descent after a later resource
// cap; a malformed later candidate still refuses the request with no output.
// No proposal-topology score cache is introduced; proposals remain eligible.
struct native_context_warm_starts {
  const graph* const* candidates{};uint64_t count{},max_admitted{3},max_regret{8};
};
struct native_context_warm_candidate_report {
  uint64_t score{},start{native_context_none};
  bool mapped{},scored{},duplicate{},regret_rejected{},admitted{};
};
// Immediate read-only callback topology lease. witness_leaf is the original
// witness node ID for a terminal, none otherwise. Internal IDs are local to
// this invocation/start; no graph SOURCE identity is implied.
struct native_context_node {
  uint64_t parent{native_context_none},first{native_context_none},last{native_context_none};
  uint64_t previous{native_context_none},next{native_context_none},children{},witness_leaf{native_context_none};
  bool active{};
};
struct native_context_event {
  // Start is zero based. Every score is exact WHOLE contextual TOTAL including
  // the fixed exterior/UA; previous_score is this restart's own previous Q.
  // Accepted cut/target name pre-edit local IDs; nodes is the post-edit lease.
  // Leaf IDs are stable. A suppressed binary parent slot can be reused for
  // the new graft, so internal node IDs carry no cross-topology identity.
  native_context_event_kind kind{};uint64_t start{},step{},generator_seed{},root{},score{},previous_score{},best_score{};
  uint64_t cut{native_context_none},target{native_context_none};
  const native_context_node* nodes{};size_t node_count{};
  bool root_changed{};
};
using native_context_observer=void(*)(void*,const native_context_event&) noexcept;
inline constexpr uint64_t native_context_max_outcomes=16;
struct native_context_outcome_limits {
  // Count includes the mandatory primary output. Zero/one disables extras.
  // Regret is checked again against the FINAL exact primary score.
  uint64_t max_count{4},max_regret{8},max_bytes{uint64_t{32}<<20},max_work{10000000};
  // Aggregate allowance for all EXTRA whole publications; the primary keeps
  // its existing independent max_publication_work allowance.
  uint64_t max_publication_work{600000000000ULL};
  // Optional retention preference in this one immutable context/pattern basis:
  // exact already-evaluated root argmin masks plus weighted inside minimum.
  // Prefer response-distinct extras, then structural diversity. This is not
  // topology identity, scientific pruning or an equivalence/bound receipt.
  // All storage/work consumes the existing outcome limits; default is unchanged.
  bool response_diversity{};
};
struct native_context_outcome {
  // Additional outcomes are numbered from one; primary is ordinary output.
  // Origin is an accepted arrival or a restart's finished state. Completion
  // flags retain the full/sampled/capped distinction from that restart.
  uint64_t index{},start{},step{},generator_seed{},score{},ua_score{},separation{};
  native_context_event_kind origin{};native_context_stop stop{native_context_stop::none};
  bool completed{},complete_neighborhood{},sampled_no_gain{};
  uint64_t publication_work{},publication_ns{},copy_bytes{};
  fitch_metrics assignment{};fitch_validation_metrics verification{};
};
// Each additional graph is freshly whole-Fitch assigned and verified. This is
// a synchronous read-only lease, destroyed after return. It shares the primary
// output provider, so it must not be moved, retained, or used to mutate any
// invocation provider/input. Saving or cloning into a distinct caller-owned
// provider is permitted. False stops extras and records SINK_ERROR; primary
// success and its published/whole_verified authority are preserved.
using native_context_outcome_sink=bool(*)(void*,const graph&,const native_context_outcome&,error&) noexcept;
struct native_context_outcome_report {
  uint64_t candidates{},admitted{},duplicates{},regret_rejected{},capacity_rejected{},retired{};
  uint64_t retained{},published{},sink_calls{},work{},copy_bytes{},peak_bytes{},retired_bytes{},retention_ns{},publication_work{},publication_ns{},sink_ns{};
  // Actual private retention-provider footprint, including allocation headers.
  // Samples follow retention operations and explicit release. Final store
  // destruction samples again after its buffers die and before its budget does;
  // disabled/no-allocation and actually drained stores therefore report zero.
  uint64_t current_bytes{};
  // Candidate response novelty is relative to the then-retained bank and primary;
  // selected_distinct counts extras novel against primary/earlier selected extras.
  // Response work/copies are subsets of the existing retention counters/limits.
  // response_refused makes selected response distinctness unavailable (zero).
  uint64_t response_candidates{},response_distinct{},response_redundant{},response_selected_distinct{},response_work{},response_copy_bytes{};
  error response_error{};bool response_enabled{},response_refused{};
  error retention_error{},publication_error{},sink_error{};
  bool enabled{},refused{};
};
struct native_context_limits {
  native_context_engine engine{native_context_engine::automatic};
  // Zero selects8/20 for <=50 leaves or5/12 above. Counts include identity.
  uint64_t starts{},rounds{},seed{1},sampled_targets{40};
  uint64_t max_target_leaves{512},max_nodes{1000000},max_classes{1000000};
  uint64_t max_work{600000000000ULL},max_trials{10000000},max_accepts{100000};
  uint64_t max_nni_steps{100000},max_scan_ns{};
  // Existing complete whole-Fitch publication has its own declared finite
  // numerical cap; it never refills the local search allowance.
  uint64_t max_publication_work{600000000000ULL};
  native_context_observer observer{};void* observer_context{};
  native_context_outcome_limits outcomes{};
  native_context_outcome_sink outcome_sink{};void* outcome_context{};
  // Strict steepest descent from the identity over adjacent child exchanges
  // with at least one multifurcating endpoint. Child counts stay fixed.
  // Accepts starts 0/1 and engine automatic/full, with no warm candidates.
  bool multifurcation_exchange{};
};
struct native_context_start_report {
  native_context_start_kind kind{native_context_start_kind::identity};uint64_t input{native_context_none};
  uint64_t seed{},initial_score{},final_score{},rounds{},trials{},accepted{},nni_accepted{},spr_accepted{};
  native_context_stop stop{native_context_stop::none};
  bool started{},duplicate{},completed{},complete_neighborhood{},sampled_no_gain{};
  uint64_t exchange_accepted{};
};
struct native_context_report {
  native_context_engine engine{native_context_engine::automatic};native_context_stop stop{native_context_stop::none};
  error stop_error{};
  native_context_start_report starts[native_context_max_starts]{};
  native_context_warm_candidate_report warm[native_context_max_warm_candidates]{};
  // random_starts is the scheduled fill count; starts[].kind/started expose
  // actual execution, while starts[].duplicate distinguishes skipped descent.
  uint64_t warm_candidates{},warm_scored{},warm_duplicates{},warm_regret_rejected{},warm_admitted{},random_starts{};
  uint64_t target{},target_leaves{},target_nodes{},classes{},active_patterns{},pattern_words{};
  uint64_t requested_starts{},started{},distinct_starts{},completed_starts{},initial_score{},score{},ua_score{};
  uint64_t trials{},accepted{},nni_accepted{},spr_accepted{},root_changes{},work{},preparation_work{},search_work{};
  uint64_t baseline_constant{},copy_bytes{},cache_hits{},publication_work{},prepare_ns{},search_ns{},publication_ns{},total_ns{};
  fitch_metrics assignment{};fitch_validation_metrics verification{};
  native_context_outcome_report outcomes{};
  bool attempted{},prepared{},completed{},published{},improved{},cancelled{},whole_verified{},reused_whole_observations{},reused_outside{};
  uint64_t exchange_accepted{};
  bool multifurcation_exchange{};
};
// One native ordinary TREE, exact immutable exterior and original terminal
// observations. Caller establishes original-observation provenance (including
// after a checked chart witness reassign); no selected internal label is an
// observation. Proper inner TARGET is a witness runtime node, not payload ID.
// OWNER/SCRATCH/output providers are distinct from each other and WITNESS.
// All inputs, providers and observer context outlive this synchronous call.
//
// Identity retains literal n-ary topology. Other starts are independent random
// binary trees on exactly target's leaves and may start above the global best.
// Strict descent uses each start's own CURRENT score. Full searches complete
// rSPR sweeps including the edge above the local root, retaining the same
// exterior attachment; incremental NNI->sampledSPR excludes that root slot.
// Multifurcation exchange mode completes a different neighborhood. It swaps
// one of a connector's children with a sibling of that connector, requiring
// both parents to have at least two children and one to have at least three.
// Root states remain free under the exact original outside response.
// Unary identity/exterior nodes are retained. A prune requires a parent with
// at least two children; deleting a sole child is not a legal local move.
// Current admission requires concrete singleton original observations and
// singly named uncondensed leaves, matching the ordinary native chart.
// No full whole tree is copied/materialized per candidate. Observer receives
// a joined call-local lease only; it must not mutate inputs, budgets or state.
//
// Search counters span all starts. Interrupted search can publish its best
// complete exact candidate under the separate finite publication allowance;
// a partial numerical result never authorizes an endpoint. Full/sampled/capped
// stops remain separate. No global tree-space optimum is claimed. Optional
// memoization may rescore freely; cached hits must remain eligible moves.
// True means a published whole-verified output, possibly after a search cap;
// false gives no publication authority. COMPLETED requires every requested
// nonduplicate start to reach its full/sampled no-gain, rather than a round cap.
// Failed output may own partial allocations and must be destroyed; only
// published && whole_verified grants endpoint authority. WORK covers local
// preparation/search across starts; graph validation/allocation and the
// independently bounded whole publication are outside that numerical counter.
// Fresh output is independently whole-Fitch assigned and verified, preserving
// exact leaf/reference observations and collapsed exterior topology.
// Optional bounded retention samples accepted arrivals and finished states,
// using a separate capped local provider/work allowance, never whole trees per
// move. Exact unordered rooted keys preserve unary/n-ary shape and stable leaf
// identities. A rooted-clade multiset distance ranks structural diversity (a
// heuristic, not a score bound). Primary best is always represented separately.
// No sink, or max_count<=1, has the old best-only behavior. Optional invalid
// limits, exhausted retention, extra publication, or sink errors are reported
// under OUTCOMES without changing descent, primary error, or the return value.
// SEARCH_NS excludes retention; primary PUBLICATION_NS excludes extras. The
// outcome report times retention, extra publication and sink calls separately.
// Retention refusal discards optional snapshots; RETAINED includes primary on
// primary success, PUBLISHED counts only successful extra whole publications,
// and SINK_CALLS counts callback invocations (including a refused callback).
bool search_native_context(const graph& witness,uint64_t target,memory_budget& owner,memory_budget& scratch,
    graph& output,const load_options& output_options,native_context_limits,
    native_context_report&,error&,ogi::stop_token={}) noexcept;
}
