#pragma once
#include <ogi_phylo/rs_context.hpp>
#include <ogi_phylo/rs_spr_execution.hpp>

namespace ogi_phylo {
namespace rs_local_spr_session_detail {struct engine;struct access;}
namespace rs_local_refinement_detail {struct access;}
namespace rs_context_detail {struct fixed_tree;}
namespace rs_materialize_detail {struct tree;}
struct rs_local_spr_search_limits;
struct rs_local_spr_search_metrics;
class rs_local_spr_collection;
class rs_local_spr;
enum class rs_local_spr_outcome : uint8_t;
rs_local_spr_outcome rs_local_spr_multistart(rs_local_spr&,uint64_t,
    memory_budget&,const load_options&,rs_local_spr_search_limits,
    rs_local_spr_collection&,rs_local_spr_search_metrics&,error&) noexcept;
struct rs_local_spr_limits {
  rs_context_limits kernel{.tile_classes=64};
  uint64_t max_nodes{100000},max_moves{100000000},max_trials{100000000};
  // Workers1..64. One serially scores the prepared profile; larger requests
  // are bounded by actual columns, byte admission and the same WORK allowance.
  uint32_t workers{1};
  // Exact local response factoring. False is the full-class matched control.
  bool factor_invariant_patterns{true};
  // One keeps the legacy cut-major route and durable v1 WORK. Opt-in1..8
  // batches share one frozen inside tile; no partial batch score publishes.
  uint32_t cut_batch{1};
};
struct rs_local_spr_batch_metrics {
  // Payload capacities only. Provider observations include real allocation
  // headers and overlap; target_rows counts complete target/class leases,
  // not full-class candidates or committed scored trials.
  uint64_t requested{},max_cuts_used{},batches_started{},batches_completed{};
  uint64_t freezes{},cut_replays{},target_rows{},copy_bytes{},metadata_capacity_bytes{},subtotal_capacity_bytes{};
  // Live logical outside-plane capacity, not a restored historical bill.
  uint64_t outside_capacity_bytes{};
};
struct rs_local_spr_pattern_metrics {
  uint64_t classes{},active_classes{},invariant_classes{},constant_total{};
  uint64_t classification_work{},mask_reads{},copy_bytes{},capacity_bytes{},numeric_tile_classes{};
  bool enabled{},prepared{},reused{},cancelled{};
};
struct rs_local_spr_invariant_pattern {
  uint64_t class_id{};
  uint64_t attached[4]{};
  uint64_t weighted_contribution{};
};
struct rs_local_spr_pair {uint64_t cut{__UINT64_MAX__},target{__UINT64_MAX__};};
struct rs_local_spr_protection_metrics {
  uint64_t requested{},unique{},relevant{},trivial{};
  uint64_t initial_raw_moves{},initial_eligible_moves{},current_raw_moves{},current_eligible_moves{};
  uint64_t rebuilds{},pair_tests{},excluded_pairs{};
  uint64_t work{},binding_work{},index_work{},count_work{},copy_bytes{},capacity_bytes{};
  bool enabled{},bound{},counts_complete{},raw_empty{},no_eligible{},cancelled{};
};
struct rs_local_spr_preparation_metrics {
  rs_local_spr_pattern_metrics patterns{};
  rs_status status{rs_status::unavailable};
  uint64_t anchor_cut{},nodes{},leaves{},classes{},sites{},cuts{},moves{};
  // Logical compiled topology/index snapshots plus observed buffer growth;
  // derived numerical stores are not input/topology copies.
  uint64_t work{},copy_bytes{},tile_classes{},scratch_bytes{};
  bool prepared{},cancelled{};
  rs_local_spr_protection_metrics protection{};
};
struct rs_local_spr_score_metrics {
  rs_local_spr_batch_metrics batch{};
  rs_local_spr_pattern_metrics patterns{};
  uint64_t active_classes_completed{};
  rs_status status{rs_status::unavailable};rs_local_spr_pair pair{};
  // All retained invariant rows plus completed active columns. An indexed
  // active prefix need not be a prefix of the original global class IDs.
  uint64_t work{},tiles{},classes_completed{},frozen_cells{},patched_cells{},reused_rows{},contextual_total{};
  bool completed{},cancelled{};
};
enum class rs_local_spr_outcome : uint8_t {unavailable,retained_incomplete,complete};
struct rs_local_spr_metrics {
  rs_local_spr_batch_metrics batch{};
  rs_local_spr_pattern_metrics patterns{};
  rs_local_spr_outcome outcome{rs_local_spr_outcome::unavailable};
  error stop_error{};rs_local_spr_pair selected{};
  rs_score_metrics seed_verification{},verification{};
  uint64_t work{},seed_work{},search_work{},emit_work{},verification_work{};
  uint64_t cuts_completed{},moves_scored{},tiles{},frozen_cells{},patched_cells{},reused_rows{};
  uint64_t materialized_nodes{},topology_copy_bytes{},score{},ua_score{};
  bool prepared{},retained{},retained_is_seed{},completed{},improved{},no_eligible{},cancelled{};
  rs_local_spr_protection_metrics protection{};
  rs_spr_execution_metrics execution{};
};
// One exact immutable context/local topology with reusable serial scratch.
// Requested numerical workers borrow it only inside joined call-local leases;
// topology/protection/adoption control and source retention remain serial.
// The supplied budgets and source/observation allocator/provider domains
// outlive this owner. Original source AND context wrappers may retire: the
// problem pins its own immutable context/backing, never either wrapper address.
// No whole candidate or mutable
// shared context is created by pair scoring. The owner retains full invariant
// responses and original active IDs; a whole-carrier context stays dense.
// All global weighted classes stay in scope; contextual TOTAL alone grants
// no witness-UA authority.
class rs_local_spr {
  friend struct rs_local_spr_session_detail::engine;
  friend struct rs_local_spr_session_detail::access;
  friend struct rs_locus_trajectory_detail::access;
  friend struct rs_local_refinement_detail::access;
  struct state;state* data_{};memory_budget* memory_{};bool attempted_{};
  friend rs_local_spr_outcome rs_local_spr_multistart(rs_local_spr&,uint64_t,
      memory_budget&,const load_options&,rs_local_spr_search_limits,
      rs_local_spr_collection&,rs_local_spr_search_metrics&,error&) noexcept;
  static bool valid_output(const state&,const load_options&,error&) noexcept;
  static bool emit_state(const state&,rs_local_spr_pair,rs_fold&,const load_options&,
      rs_context_limits,uint64_t& work,bool& cancelled,rs_joint_metrics&,error&) noexcept;
  static bool emit_local(const state&,const rs_context_detail::fixed_tree&,const rs_materialize_detail::tree&,
      rs_fold&,const load_options&,rs_context_limits,uint64_t& work,bool& cancelled,rs_joint_metrics&,error&) noexcept;
  bool initialize_selected(const rs_context&,const uint64_t*,size_t,bool,memory_budget&,memory_budget&,
      rs_local_spr_limits,rs_local_spr_preparation_metrics&,error&,const state* patterns=nullptr,
      bool nni=false,const rs_materialize_detail::tree* seed=nullptr) noexcept;
 public:
  rs_local_spr() noexcept=default;
  ~rs_local_spr();
  rs_local_spr(const rs_local_spr&)=delete;
  rs_local_spr& operator=(const rs_local_spr&)=delete;
  bool initialize(const rs_context&,memory_budget& owner,memory_budget& scratch,
      rs_local_spr_limits,rs_local_spr_preparation_metrics&,error&) noexcept;
  bool initialize_protected(const rs_context&,const uint64_t* current_carrier_cuts,size_t count,
      memory_budget& owner,memory_budget& scratch,rs_local_spr_limits,
      rs_local_spr_preparation_metrics&,error&) noexcept;
  bool usable() const noexcept;
  bool inspect(rs_local_spr_preparation_metrics&,error&) const noexcept;
  // Failed ordinals preserve the caller's value. The full-class control
  // enumerates every original class as active and has no invariant rows.
  bool active_class_at(uint64_t ordinal,uint64_t& global_class,error&) const noexcept;
  bool invariant_pattern_at(uint64_t ordinal,rs_local_spr_invariant_pattern&,error&) const noexcept;
  // Stable original source cut/target ID order. Identity is not a legal pair.
  bool pair_at(uint64_t ordinal,rs_local_spr_pair&,error&) const noexcept;
  bool score_pair(rs_local_spr_pair,rs_context_limits,rs_local_spr_score_metrics&,error&) noexcept;
  // Strict TOTAL ties retain identity, then original cut/target order. Only a
  // complete local neighborhood grants complete; no whole-SPR plateau follows.
  // On a resource/cancel stop after seed verification, retain that verified
  // seed, not an unverified provisional candidate. One cap includes search and
  // final emission/verification. Output and scratch budgets must be distinct.
  rs_local_spr_outcome sweep(rs_fold&,const load_options&,rs_local_spr_limits,
      rs_local_spr_metrics&,error&) noexcept;
};
} // namespace ogi_phylo
