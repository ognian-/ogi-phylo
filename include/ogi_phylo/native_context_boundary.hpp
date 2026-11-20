#pragma once
#include <ogi_phylo/native_context_search.hpp>
#include <ogi_phylo/dag_fitch_chart_boundary.hpp>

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
