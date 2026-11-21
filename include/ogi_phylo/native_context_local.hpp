#pragma once
#include <ogi_phylo/native_context_search.hpp>
#include <ogi_phylo/native_context_response.hpp>

namespace ogi_phylo {
class native_context_boundary;
enum class native_context_local_origin : uint8_t {primary,accepted,finished,neutral_proposal};
// Immediate immutable topology lease, bound to one exact prepared boundary and
// its original whole witness/runtime leaf IDs. Internal slots have no Source
// identity. CONTEXTUAL_TOTAL is exact Q under that fixed original exterior; it
// is not a canonical whole-witness/TOTAL+UA publication or a grammar bound.
// No whole UA is available. Borrowed node/row leases expire after the joined
// sink returns; SCOPE remains caller-owned and copied topology may be reused
// while that same immutable boundary and its original providers remain alive.
struct native_context_local_topology {
  const native_context_boundary* scope{};
  const native_context_node* nodes{};size_t node_count{};
  uint64_t root{},contextual_total{},start{native_context_none},step{},generator_seed{},separation{};
  native_context_local_origin origin{native_context_local_origin::primary};
  native_context_stop stop{native_context_stop::none};
  bool completed{},complete_neighborhood{},sampled_no_gain{};
};
struct native_context_local_batch {
  const native_context_local_topology* rows{};size_t count{};
};
// One synchronous call, primary at index0 followed by selected extras, with
// count1..native_context_max_outcomes.
// Consumer may copy into separately budgeted immutable topology storage or
// materialize/normal-union LOCAL graphs before returning. It must not retain
// leases, mutate inputs/providers, reenter search, or publish a whole claim.
using native_context_local_sink=bool(*)(void*,const native_context_local_batch&,error&) noexcept;
struct native_context_local_capture_limits {
  // Zero disables proposal capture. Eligible neutral proposals have exact
  // Q==this restart's CURRENT Q and lie within MAX_REGRET of the best Q so far.
  // Existing outcome regret/byte/work limits also apply and are rechecked at
  // final selection. Only max_candidates attempts may enter the selector.
  uint64_t max_candidates{32},max_work{1000000},max_regret{8};
};
struct native_context_local_policy {
  native_context_local_sink sink{};void* context{};
  native_context_local_capture_limits capture{};
  // Independent delivery-only capture; no effect on search/retention ranking.
  native_context_response_capture response_capture{};
};
struct native_context_local_capture_report {
  // WORK is a subset of search.outcomes.work, never an additional debit.
  uint64_t examined{},neutral{},regret_rejected{},attempted{},admitted{},work{};
  error problem{};
  bool enabled{},count_limited{},work_limited{},refused{};
};
struct native_context_local_report {
  // Search counters retain full/sampled/capped distinctions. Published and
  // whole_verified stay false, UA/assignment/verification remain unavailable.
  // outcomes.published/sink_calls remain whole-publication counters (zero).
  native_context_report search{};
  native_context_local_capture_report capture{};
  native_context_response_report response_capture{};
  uint64_t primary_q{},offered{},delivered{},delivery_ns{};error sink_error{};
  bool attempted{},local_ready{},sink_called{},sink_succeeded{},cancelled{};
};
struct native_context_local_materialization_report {
  uint64_t nodes{},edges{},leaves{},work{},copy_bytes{},total_ns{};
  bool attempted{},materialized{},observations_verified{},cancelled{};
};
} // namespace ogi_phylo
