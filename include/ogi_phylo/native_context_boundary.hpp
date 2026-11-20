#pragma once
#include <ogi_phylo/native_context_search.hpp>
#include <ogi_phylo/dag_fitch_chart_boundary.hpp>
#include <ogi_phylo/native_context_witness.hpp>
#include <ogi_phylo/native_context_local.hpp>

namespace ogi_phylo {
struct native_context_boundary_limits {
  uint64_t max_nodes{1000000},max_target_leaves{2048},max_classes{1000000};
  uint64_t max_work{600000000000ULL};
};
struct native_context_boundary_report {
  uint64_t target{},target_nodes{},target_leaves{},columns{},classes{};
  uint64_t outside_constant{},identity_total{},work{},copy_bytes{},prepare_ns{};
  bool attempted{},prepared{},cancelled{};
};
struct native_context_graft_report {
  uint64_t local_nodes{},local_leaves{},mapping_work{},publication_work{},copy_bytes{};
  uint64_t total{},ua{},publication_ns{};
  fitch_metrics assignment{};fitch_validation_metrics verification{};
  bool attempted{},published{},whole_verified{},cancelled{};
};
struct native_context_boundary_batch_report {
  uint64_t requested{},prepared{},work{},shared_dp_work{},prepare_ns{};
  bool attempted{},completed{},cancelled{};
};
// Exact reusable response for a fixed proper inner carrier of one ordinary
// whole witness. This uses the existing context-search preparation, without
// starts, SPR, local search planes or retained outcomes. Original observations
// must already be established by the caller; chosen internal labels are never
// observations. Current support is singly named uncondensed singleton leaves.
//
// The WITNESS provider, OWNER and SCRATCH are pairwise distinct and remain
// alive until reset/destruction. The witness is borrowed and immutable; all response masks and
// preparation tables are owned under the finite caller budgets. No graph,
// budget or callback may be externally mutated/reentered during a joined call.
// response() borrows this owner until reset/destruction; chart initialization
// consumes that view during its call. Cancellation tokens are call borrows.
// Failed initialization retires partial preparation and permits a fresh retry;
// initializing an already prepared owner requires an explicit reset first.
// All original reference columns occur exactly once; response().outside_constant
// is only the frozen exterior minima, with no local invariant/attachment term.
// Whole and part pattern IDs need not agree. The chart consumes original-column
// outside-mask multiplicities, including locally invariant columns.
class native_context_boundary {
  struct implementation;
  implementation* state_{};memory_budget* memory_{};
 public:
  native_context_boundary() noexcept=default;
  ~native_context_boundary();
  native_context_boundary(const native_context_boundary&)=delete;
  native_context_boundary& operator=(const native_context_boundary&)=delete;
  void reset() noexcept;
  bool initialize(const graph& witness,uint64_t carrier,memory_budget& owner,
      memory_budget& scratch,native_context_boundary_limits,
      native_context_boundary_report&,error&,ogi::stop_token={}) noexcept;
  // SHARED and its immutable original whole graph outlive this boundary.
  // This single-carrier report includes its performed shared-DP work once.
  bool initialize(const native_context_witness& shared,uint64_t carrier,memory_budget& owner,
      memory_budget& scratch,native_context_boundary_limits,
      native_context_boundary_report&,error&,ogi::stop_token={}) noexcept;
  // One bounded whole-DP stream per original pattern feeds all carriers.
  // Outputs are distinct unused owners, count1..8, and carriers are distinct.
  // All preparation is charged to OWNER; no per-region search frontier remains.
  // WORK is cumulative across the batch, excluding SHARED's earlier work.
  // batch.work includes shared_dp_work once plus carrier-local report.work;
  // individual reports exclude shared DP, and their prepare_ns stays zero.
  // Failure resets every newly prepared output, retaining reports only.
  static bool initialize_batch(const native_context_witness& shared,const uint64_t* carriers,
      native_context_boundary* const* outputs,size_t count,memory_budget& owner,
      memory_budget& scratch,native_context_boundary_limits,native_context_boundary_report* reports,
      native_context_boundary_batch_report&,error&,ogi::stop_token={}) noexcept;
  // New call-local mutable search state borrows this fixed prepared response.
  // Its own finite OWNER/SCRATCH own all planes, ranked seeds and caches, which
  // are pairwise distinct from each other, boundary/shared owners, whole input
  // and every warm candidate provider. Output differs from all those providers.
  // retire before return. Newly performed work is counted once; earlier shared
  // witness/outside work is excluded and explicitly marked reused. All starts
  // share supplied work/trial/accept allowances; rounds remain per start.
  // Failed/capped attempts do not alter this boundary or refill another call's
  // limits. Old whole-verified checkpoint/publication semantics apply.
  bool search(memory_budget& owner,memory_budget& scratch,graph& output,
      const load_options&,native_context_limits,native_context_warm_starts,
      native_context_report&,error&,ogi::stop_token={}) const noexcept;
  // Same strict search, warm admission and independent per-call OWNER/SCRATCH
  // as search(), with NO whole graph or whole publication per outcome. A local
  // sink is mandatory; limits.outcome_sink must be absent. Retention's finite
  // existing byte/work/count bounds govern selected extras; primary survives
  // optional resource retention/capture refusal. Invalid/malformed topology or
  // a score contradiction refuses local delivery. Neutral capture has separate
  // finite count/work/regret diagnostics and never accepts a neutral move or
  // suppresses any proposal's later eligibility. Capture-specific allowance
  // refusal only stops capture and preserves previous rows. The separate
  // overall retention allowance may still refuse its optional bank later.
  // True means the sink accepted a complete exact primary local topology and
  // any offered extras, possibly after a resource cap. Malformed input,
  // cancellation or sink refusal returns false; there is no whole authority.
  // Search/retention allocations and all leases retire before return. Earlier shared
  // witness/outside work is excluded. Provider/callback non-reentry rules of
  // search() apply; owned consumer storage uses separately charged providers.
  bool search_local(memory_budget& owner,memory_budget& scratch,native_context_limits,
      native_context_warm_starts,native_context_local_policy,native_context_local_report&,
      error&,ogi::stop_token={}) const noexcept;
  // Encode only the leased local topology, original target names/absolute leaf
  // observations and reference under a fresh reference UA. Internal labels are
  // reference and are not a scored witness. No Fitch/whole score or UA receipt
  // is produced. SCOPE must be this boundary; exact shape/leaf set is validated.
  // A consumer-owned immutable copy may be supplied while this same boundary,
  // shared witness and all original providers remain alive and unchanged.
  // Output is fresh; its provider and QUERY differ from each other, original
  // whole, boundary/shared owners and leased-node storage. Numeric WORK is one
  // finite call allowance. Leased-node storage separation is a caller
  // precondition: a raw topology borrow does not identify its provider.
  // Graph allocation/validation have separate byte and
  // graph caps. Failure leaves output destroy-only and no materialization flag.
  bool materialize_local_topology(const native_context_local_topology&,graph& output,
      const load_options&,memory_budget& query,uint64_t max_work,
      native_context_local_materialization_report&,error&,ogi::stop_token={}) const noexcept;
  // Deferred single-choice whole publication. Exact scope/leaf set is checked,
  // followed by the existing fresh whole assignment and independent verify.
  // CONTEXTUAL_TOTAL must agree; only published&&whole_verified grants a whole
  // endpoint, with its newly measured actual UA. No additive-gain promise.
  bool publish_local_topology(const native_context_local_topology&,graph& output,
      const load_options&,uint64_t max_work,native_context_graft_report&,
      error&,ogi::stop_token={}) noexcept;
  bool usable() const noexcept;
  dag_fitch_chart_boundary response() const noexcept;
  uint64_t target_leaf_count() const noexcept;
  // Original whole-witness runtime leaf ID, or native_context_none.
  uint64_t target_leaf(uint64_t ordinal) const noexcept;
  // LOCAL is a complete ordinary reference-UA TREE. Its UA is discarded;
  // every local terminal must bijectively match the carrier's original named
  // leaves and absolute genomes, with byte-exact reference identity/sequence.
  // Only topology is consumed; local internal labels/scores have no authority.
  // Exterior topology/observations and original attachment are preserved;
  // ancestral Fitch labels may change. A fresh
  // complete whole assignment and independent verification must both equal
  // EXPECTED_TOTAL (the exact fixed-exterior chart objective), including UA.
  // Mapping plus shared whole publication consume one finite MAX_WORK. The
  // existing graph-validation/allocation work is outside this numerical meter;
  // finite graph and provider limits bound those operations separately. The
  // immutable prepared response is reusable after a failed attempt. Output
  // requires a fresh provider distinct from every input/preparation provider.
  // False leaves output destroy-only, and grants no endpoint authority.
  bool publish_local_tree(const graph& local,uint64_t expected_total,
      graph& output,const load_options& output_options,uint64_t max_work,
      native_context_graft_report&,error&,ogi::stop_token={}) noexcept;
};
} // namespace ogi_phylo
