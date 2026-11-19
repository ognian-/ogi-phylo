#pragma once
#include <ogi_phylo/fitch.hpp>

namespace ogi_phylo {
enum class native_context_engine : uint8_t {automatic,full,incremental};
enum class native_context_stop : uint8_t {none,plateau,sampled_no_gain,round_limit,work_limit,trial_limit,accept_limit,time_limit,cancelled,memory_limit,publication_failure,invalid};
enum class native_context_event_kind : uint8_t {start,accepted,finished};
inline constexpr uint64_t native_context_none=__UINT64_MAX__,native_context_max_starts=8;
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
};
struct native_context_start_report {
  uint64_t seed{},initial_score{},final_score{},rounds{},trials{},accepted{},nni_accepted{},spr_accepted{};
  native_context_stop stop{native_context_stop::none};
  bool started{},duplicate{},completed{},complete_neighborhood{},sampled_no_gain{};
};
struct native_context_report {
  native_context_engine engine{native_context_engine::automatic};native_context_stop stop{native_context_stop::none};
  error stop_error{};
  native_context_start_report starts[native_context_max_starts]{};
  uint64_t target{},target_leaves{},target_nodes{},classes{},active_patterns{},pattern_words{};
  uint64_t requested_starts{},started{},distinct_starts{},completed_starts{},initial_score{},score{},ua_score{};
  uint64_t trials{},accepted{},nni_accepted{},spr_accepted{},root_changes{},work{},preparation_work{},search_work{};
  uint64_t baseline_constant{},copy_bytes{},cache_hits{},publication_work{},prepare_ns{},search_ns{},publication_ns{},total_ns{};
  fitch_metrics assignment{};fitch_validation_metrics verification{};
  bool attempted{},prepared{},completed{},published{},improved{},cancelled{},whole_verified{};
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
bool search_native_context(const graph& witness,uint64_t target,memory_budget& owner,memory_budget& scratch,
    graph& output,const load_options& output_options,native_context_limits,
    native_context_report&,error&,ogi::stop_token={}) noexcept;
}
