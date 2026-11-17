#pragma once
#include <ogi_phylo/rs_context.hpp>

namespace ogi_phylo {
class rs_scaffold_spr;struct rs_scaffold_spr_counters;struct rs_scaffold_spr_observer;
// Source form IDs. The disjoint fixed atom clades must exactly cover the
// envelope. Required source clades remain exact; atoms are never split.
struct rs_scaffold_nni_spec {
  uint64_t envelope{};
  const uint64_t* atoms{};size_t atom_count{};
  const uint64_t* required{};size_t required_count{};
  // Explicit full-universe route. The default retains the proper-envelope
  // contract. True requires envelope==source.root(); the fixed reference-UA
  // boundary is closed exactly once outside the root response.
  bool whole_envelope{};
};
struct rs_scaffold_nni_limits {
  rs_context_limits kernel{.tile_classes=64};
  // max_atoms is an explicit caller ceiling >=2; 64 is the default, not a
  // representation limit. The actual exact cover also fits the proper
  // envelope, checked 2*A-1 and A*C sizes, providers, WORK and objective bound.
  // Neighborhoods 1..64, complete objectives 1..1,000,000, retained expanded
  // keys 1..8. WORK is positive and at most 600 billion.
  uint64_t max_atoms{64},max_neighborhoods{64},max_candidates{1000000},retain{2};
};
// Distinct external providers and every source-backing provider outlive this
// owner. The source wrapper may retire: initialization pins its real backing.
struct rs_scaffold_nni_budgets {
  memory_budget* owner{};memory_budget* responses{};memory_budget* scratch{};
};
struct rs_scaffold_nni_metrics {
  // neighborhoods counts attempted scans; candidates counts completed full-
  // pattern objectives, including identity checks, even after a later failure.
  uint64_t atoms{},logical_leaves{},classes{},neighborhoods{},candidates{},accepted{},retained{};
  // response_bytes is the logical atom-response payload; provider observations
  // additionally include context/free-boundary rows, headers and overlap.
  uint64_t work{},response_work{},search_work{},copy_bytes{},response_bytes{},score{},ua{};
  // Source-map root lookups, compact keys considered, exact duplicate compact
  // keys, and completed expanded biological keys (including identity).
  // These diagnostics are not additional objective evaluations or J debits.
  uint64_t source_bindings{},descriptor_candidates{},descriptor_duplicates{},expanded_keys{};
  bool prepared{},completed{},plateau{},cancelled{};error stop_error{};
};
// A borrowed expanded LOCAL binary key: preorder (0,global logical rank) leaf
// or (1,0) internal tokens, canonical child order, with exact sorted members.
// TOTAL/UA are contextual exact values; publication still needs fresh whole
// verification. Views expire on reset/destruction, not source-wrapper retirement.
struct rs_scaffold_nni_endpoint {
  const uint64_t* words{};size_t word_count{};
  const uint64_t* members{};size_t member_count{};
  uint64_t total{},ua{};
};
// Synchronous bounded contracted-scaffold NNI descent. Complete atom response
// vectors retain all four normalized costs and their scalar baseline for every
// weighted pattern. Mutable numerical planes are bounded by scaffold nodes.
// candidates counts ALL complete objective evaluations: initial identity,
// neighborhood identity checks, NNI candidates and accepted-identity checks.
// The caller debits that actual J and WORK exactly once, even on failure.
// Retained keys are exact identity, neutral arrivals and strict improvements;
// the strict best is index zero. A plateau is scoped to eligible NNI moves of
// this fixed atom cover, including a cover with no unprotected internal edge.
// Exact owned source binding and protected central-edge tags replace scalar
// atom-set masks. Distinct bounded skeleton descriptors are retained before
// their expanded biological keys are constructed; atom IDs stay local.
// A noncancelled resource/bound stop can return true with a usable retained
// prefix and stop_error; it proves no plateau. Cancellation/invalidity return
// false and expose no endpoint. No numerical state is a persistence artifact.
class rs_scaffold_nni {
  struct state;state* data_{};memory_budget* memory_{};bool attempted_{};
  friend class rs_scaffold_spr;
  bool initialize_selected(const rs_fold&,rs_scaffold_nni_spec,rs_scaffold_nni_budgets,
      rs_scaffold_nni_limits,bool rooted_spr,rs_scaffold_nni_metrics&,rs_scaffold_spr_counters*,error&,
      const rs_scaffold_spr_observer* =nullptr) noexcept;
 public:
  rs_scaffold_nni() noexcept=default;
  ~rs_scaffold_nni();
  rs_scaffold_nni(const rs_scaffold_nni&)=delete;
  rs_scaffold_nni& operator=(const rs_scaffold_nni&)=delete;
  bool initialize(const rs_fold&,rs_scaffold_nni_spec,rs_scaffold_nni_budgets,
      rs_scaffold_nni_limits,rs_scaffold_nni_metrics&,error&) noexcept;
  bool endpoint(uint64_t,rs_scaffold_nni_endpoint&,error&) const noexcept;
  bool inspect(rs_scaffold_nni_metrics&,error&) const noexcept;
  void reset() noexcept;
};
} // namespace ogi_phylo
