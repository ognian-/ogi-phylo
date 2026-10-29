#pragma once
#include <ogi_phylo/rs_fold.hpp>

namespace ogi_phylo {
struct rs_context_limits {
  // Work counts compiled traversal, logical mask lookup and state operations;
  // allocation/zero-fill and mask lookup's sparse probes follow rs_limits.
  rs_limits work{};uint64_t max_classes{1000000},tile_classes{16};ogi::stop_token cancellation{};
};
struct rs_context_row {
  uint64_t class_id{},representative_site{},weight{};uint8_t reference{};
  // O excludes part/edge at the parent state; D includes edge at part state.
  uint64_t outside[4]{},incoming[4]{},identity_inside[4]{};
};
struct rs_context_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t cut{},parent{__UINT64_MAX__},part_leaves{},carrier_forms{};
  uint64_t classes{},classes_completed{},sites{},logical_leaves{};
  uint64_t work{},tiles{},max_tile_classes{},node_class_cells{},outside_steps{};
  // Scientific totals are published only on complete preparation.
  uint64_t baseline_total{},baseline_ua{},identity_total{};
  bool prepared{},cancelled{},root_cut{};
};
struct rs_context_score_metrics {
  rs_status status{rs_status::unavailable};rs_compat_metrics compatibility{};
  uint64_t candidate_cut{},part_forms{},classes{},classes_completed{},work{};
  uint64_t tiles{},max_tile_classes{},node_class_cells{},contextual_total{};
  bool completed{},cancelled{};
};
// Owned one-cut response, pinned fixed carrier and original global classes.
// Outside internal labels are free. Root-cut O is0 at reference/INF elsewhere;
// otherwise O includes UA/siblings and D(a)=min_t(O(t)+[a!=t]). Output and all
// pinned native budgets outlive this owner. Lifecycle mutation is serial;
// queries use private scratch. Cuts are fixed-fold local form IDs, including
// the real root and leaves, never the synthetic UA. Numeric rows and their
// global class/cut binding remain valid after source wrappers retire. No
// cancellation token is retained. No legacy anchor or union-carrier semantics.
// A borrowed workspace carrier remains workspace-lifetime bounded, even after
// its named slot retires. A failed owner may hold private partial allocations
// until destruction; no rows, totals or carrier pin are published by failure.
class rs_context {
  struct state;state* data_{};bool attempted_{};
 public:
  rs_context() noexcept=default;
  ~rs_context();
  rs_context(const rs_context&)=delete;rs_context& operator=(const rs_context&)=delete;
  bool initialize(const rs_fold&,uint64_t cut,memory_budget& output,memory_budget& query,
                  rs_context_limits,rs_context_metrics&,error&) noexcept;
  // Candidate whole-fold observations must exactly match the pinned domain;
  // only its selected same-logical-clade subtree contributes. Candidate
  // outside topology is ignored. All global classes/weights remain in scope.
  // contextual_total is exact for this fixed splice, with no witness-UA claim.
  bool score_fixed_candidate(const rs_fold&,uint64_t candidate_cut,memory_budget& query,
                             rs_context_limits,rs_context_score_metrics&,error&) const noexcept;
  bool usable() const noexcept;
  uint64_t row_count() const noexcept;
  const rs_context_row* row(uint64_t) const noexcept;
  const rs_fold* carrier_view(error&) const noexcept;
  bool inspect(rs_context_metrics&,error&) const noexcept;
};
} // namespace ogi_phylo
