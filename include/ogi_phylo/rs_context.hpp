#pragma once
#include <ogi_phylo/rs_fold.hpp>
#include <ogi/intrusive_owner.hpp>

namespace ogi_phylo {
namespace rs_local_spr_session_detail {struct access;}
namespace rs_local_endpoint_detail {class context_profile;}
namespace rs_context_detail {struct selected_context_view;}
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
// Value-only progress of private unchanged-inside/current-outside construction.
// Source forms and reused classes sum full source-subtree forms and boundary-
// class injections across the fixed primary/optional auxiliary roles. Evaluated
// forms describe the physical skeleton; full geometry stays in context metrics.
struct rs_context_inside_reuse_metrics {
  uint64_t binding_work{},source_forms{},evaluated_forms{},classes_reused{};
  bool completed{};
};
struct rs_context_score_metrics {
  rs_status status{rs_status::unavailable};rs_compat_metrics compatibility{};
  uint64_t candidate_cut{},part_forms{},classes{},classes_completed{},work{};
  uint64_t tiles{},max_tile_classes{},node_class_cells{},contextual_total{};
  bool completed{},cancelled{};
};
struct rs_context_envelope_row {
  uint64_t class_id{},representative_site{},weight{};uint8_t reference{};
  // Pointwise minima across the selected part language. contextual_cost joins
  // raw inside with frozen D; message is the separate unit-edge transform.
  uint64_t inside[4]{},message[4]{},contextual_cost{};
};
struct rs_context_envelope_metrics {
  rs_status status{rs_status::unavailable};rs_compat_metrics compatibility{};
  uint64_t root_partition{},root_slot{},listed_alternatives{},part_leaves{};
  uint64_t classes{},classes_completed{},sites{},logical_leaves{};
  uint64_t reachable_forms{},partitions{},slots{},alternatives{},memo_hits{},memo_probes{};
  uint64_t work{},tiles{},max_tile_classes{},node_class_cells{};
  // Weighted per-class lower bound, weighted min_a I, and their difference.
  // The adjustment includes the frozen outside and is not witness UA.
  uint64_t contextual_relaxation{},inside_relaxation{},context_adjustment{};
  bool completed{},cancelled{},rows_retained{};
};
struct rs_context_joint_metrics {
  rs_status status{rs_status::unavailable};rs_compat_metrics compatibility{};
  uint64_t root_partition{},root_slot{},listed_alternatives{},candidates{},candidates_scored{};
  uint64_t selected_candidate{__UINT64_MAX__},part_leaves{};
  uint64_t classes{},classes_completed{},sites{},logical_leaves{};
  uint64_t reachable_forms{},partitions{},slots{},alternatives{},memo_hits{},memo_probes{};
  uint64_t work{},tiles{},max_tile_classes{},node_class_cells{},class_candidate_cells{};
  // Scored includes identity once. Complete scored+rejected=candidates;
  // actual listed cells=C*(scored-1)+rejected cells, and rejected cells plus
  // skipped classes=C*rejected. No rejected subtotal is a scientific score.
  // Completion tiles count successful kernel loads per active listed entry,
  // including later cost-loop failure; checks count successful proper-prefix
  // assessments. classes_completed is max consumed candidate class prefix.
  uint64_t candidates_rejected{},batches{},batch_capacity{},batch_capacity_bytes{};
  uint64_t candidate_completion_tiles{},candidate_checks{},candidate_rejected_class_cells{},
           candidate_skipped_classes{},candidate_skipped_tiles{};
  // Fixed verifiers are not tiled. Node/class cells count only their completed
  // full sweeps; score_work also retains failed prefixes. Identity is checked
  // before pruning; each strict improving full candidate is independently
  // spliced/scored before UB/UA changes. Temporary topology costs exclude final.
  uint64_t identity_verifications{},identity_work{},identity_score_work{},identity_node_class_cells{};
  uint64_t incumbent_attempts{},incumbents_verified{},incumbent_work{},incumbent_score_work{},incumbent_node_class_cells{};
  uint64_t incumbent_materialized_nodes{},incumbent_topology_copy_bytes{};
  uint64_t materialized_nodes{},materialized_partitions{},materialized_slots{},materialized_alternatives{};
  uint64_t materialized_clade_members{},topology_copy_bytes{},baseline_total{},score{},ua_score{};
  rs_score_metrics verification{};
  bool prepared{},completed{},optimal{},verified{},cancelled{},selected_identity{},improved{};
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
class rs_part_family;
class rs_local_spr;
class rs_context {
  friend struct rs_local_spr_session_detail::access;
  friend class rs_local_endpoint_detail::context_profile;
  struct state;
  struct state_policy {
    static bool try_retain(state*) noexcept;
    static void release(state*) noexcept;
  };
  ogi::intrusive_owner<state,state_policy> data_{};bool attempted_{};
  friend class rs_part_family;
  friend class rs_local_spr;
  // Family append and the private endpoint profile retain complete contexts.
  bool share_ready_from(const rs_context&,error&) noexcept;
  enum class profile_role : uint8_t {none,capture,replay};
  struct profile_binding {
    const rs_part_family* family{};const rs_fold* original{};const rs_fold* sources[2]{};
    uint64_t cut{},nodes[2]{},group{},partition{},choices[2]{};
  };
  struct active_profile {
    struct state;state* data_{};memory_budget* memory_{};uint64_t charge_{};
    uint64_t fills{},hits{},capture_classes{},replay_classes{},work{},peak_payload_bytes{},peak_charge_bytes{},retirements{};
    explicit active_profile(memory_budget& memory) noexcept:memory_{&memory}{}
    ~active_profile();
    active_profile(const active_profile&)=delete;active_profile& operator=(const active_profile&)=delete;
    bool ready() const noexcept;bool populated() const noexcept{return data_!=nullptr;}
    bool retire(error&) noexcept;bool commit(profile_role,error&) noexcept;
    void release() noexcept;
  };
  bool initialize_selected(const rs_fold&,uint64_t,memory_budget&,memory_budget&,rs_context_limits,
      rs_context_metrics&,error&,const rs_context*,rs_context_inside_reuse_metrics*,
      const rs_context* =nullptr,active_profile* =nullptr,const profile_binding* =nullptr,
      profile_role =profile_role::none,rs_local_endpoint_detail::context_profile* =nullptr) noexcept;
  bool initialize_pair_selected(rs_context&,const rs_fold&,uint64_t,uint64_t,
      memory_budget&,memory_budget&,rs_context_limits,rs_context_metrics&,rs_context_metrics&,error&,
      rs_local_endpoint_detail::context_profile* =nullptr,
      rs_local_endpoint_detail::context_profile* =nullptr) noexcept;
  bool adopt_pair_context(rs_context&,const rs_fold&,uint64_t,memory_budget&,error&) noexcept;
  bool initialize_cached(const rs_fold&,uint64_t,const rs_context_detail::selected_context_view&,
      memory_budget&,memory_budget&,rs_context_limits,rs_context_metrics&,error&,
      rs_local_endpoint_detail::context_profile&) noexcept;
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
  // Compatibility is work-bounded; cancellation is observed around that pass.
  bool score_fixed_candidate(const rs_fold&,uint64_t candidate_cut,memory_budget& query,
                             rs_context_limits,rs_context_score_metrics&,error&) const noexcept;
  // Only the listed alternatives of this candidate ROOT partition/slot form
  // the part language. Their descendants preserve OR partitions/AND slots/OR
  // listed alternatives. Exact compatible observations and the same logical
  // clade are required. Per-class minima joined with frozen D are a relaxation,
  // never a joint optimum or witness UA. Failure preserves caller rows and
  // clears totals; success copies self-contained rows when retain_rows=true.
  // All phases share one work cap; compatibility observes cancellation at
  // its synchronous boundaries. Returned rows borrow no candidate backing.
  bool envelopes_candidate_slot(const rs_fold&,uint64_t root_partition,uint64_t root_slot,
      memory_budget& query,rs_envelope_limits,buffer<rs_context_envelope_row>&,
      rs_context_envelope_metrics&,error&) const noexcept;
  // Exact domain: identity carrier part at ordinal0, then every LISTED fixed
  // alternative of this candidate ROOT slot (duplicates retained). Ties use
  // TOTAL only and retain the first ordinal. Identity and every strict improving
  // candidate are independently verified before their bound can prune later
  // candidates. Batches keep <=64 records; a processed nonnegative subtotal
  // may prove nonimprovement only with a positive remaining class tail.
  // Pin CARRIER observations and obtain UA only from full fixed rescores.
  // All phases share the work cap. Every censor leaves destination unavailable
  // and all scientific totals and completion flags withdrawn.
  bool optimize_candidate_slot(const rs_fold&,uint64_t root_partition,uint64_t root_slot,
      rs_fold& destination,const load_options& output,memory_budget& query,rs_joint_limits,
      rs_context_joint_metrics&,error&) const noexcept;
  bool usable() const noexcept;
  uint64_t row_count() const noexcept;
  const rs_context_row* row(uint64_t) const noexcept;
  const rs_fold* carrier_view(error&) const noexcept;
  bool inspect(rs_context_metrics&,error&) const noexcept;
};
} // namespace ogi_phylo
