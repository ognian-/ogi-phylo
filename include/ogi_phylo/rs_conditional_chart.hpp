// Retained conditional chart ownership and active coherent search.
#pragma once
#include <ogi_phylo/rs_chart_builder.hpp>

namespace ogi_phylo {
namespace rs_conditional_chart_detail {struct configuration_access;}
enum class rs_conditional_port_role : uint8_t { mandatory, optional };
struct rs_conditional_port_spec {
  uint64_t carrier_cut{};
  rs_conditional_port_role role{rs_conditional_port_role::mandatory};
};
struct rs_conditional_chart_choice {
  uint64_t port{},partition{},left{},right{};
};
enum class rs_conditional_annotation_kind : uint8_t {
  logical_leaf,binary,selected_reference,
  // An owned compact expression root. Its alternatives retain their original
  // correlations; this is not a selector for an independent PLAN port.
  rich_reference
};
struct rs_conditional_annotation {
  rs_conditional_annotation_kind kind{};
  uint64_t value{},left{},right{};
};
struct rs_conditional_chart_metrics {
  rs_chart_builder_metrics owner{};
  uint64_t mandatory_ports{},optional_ports{},active_words{};
  bool active_words_available{};
};
struct rs_conditional_port_metrics {
  uint64_t ordinal{},carrier_preorder{},carrier_cut{},parent{__UINT64_MAX__},depth{},leaves{};
  rs_conditional_port_role role{};
  uint64_t partitions{},local_selectors{},active_words{},family_revision{},compiled_revision{};
  bool active_words_available{};
};
struct rs_conditional_partition_metrics {
  uint64_t ordinal{},slot_leaves[2]{},slot_contexts[2]{},active_words{};
  bool active_words_available{};
};
struct rs_conditional_context_metrics {
  uint64_t ordinal{},first_source{},source_preorder{},nodes{},child_references{},active_words{};
  bool active_words_available{};
};
struct rs_conditional_prefix_interval {
  uint64_t depth{},first{},words{},lower_bound{};
  bool present{},first_available{},words_available{};
  // A sufficient pruning bound need not be the completed prefix relaxation.
  // Existing exact/query/parallel paths retain true.
  bool bound_exact{true};
};
enum class rs_conditional_assignment_state : uint8_t { unresolved,inactive,fixed };
enum class rs_conditional_assignment_set : uint8_t { cursor,last_prefix,incumbent };
struct rs_conditional_chart_assignment {
  rs_conditional_assignment_state state{};
  rs_conditional_chart_choice choice{};
};
struct rs_conditional_chart_update_metrics {
  rs_chart_builder_update_metrics update{};
  uint64_t mandatory_ports{},optional_ports{},normalization_work{},candidate_contexts{},canonical_contexts{};
  uint64_t before_active_words{},after_active_words{};
  bool before_active_words_available{},after_active_words_available{};
};
struct rs_conditional_chart_initial_metrics {
  uint64_t work{},compatibility_work{},plan_work{},projection_work{},seed_work{},root_bound_work{},control_work{};
};
struct rs_conditional_pruning_metrics {
  uint64_t capture_work{},lookup_work{},capacity_bytes{},charge_bytes{},copy_bytes{},baseline_classes{},lookups{},sufficient_prunes{};
  uint64_t last_classes{},last_lower_bound{};
  bool requested{},baseline_ready{},fallback{},last_valid{},last_exact{},last_sufficient{};
};
// One synchronous owned-serial preparation. Counts describe actual compact
// cells/reads, not a relabelling of the legacy flat evaluator's node cells.
// Capacities/charges are the live preparation's observations, never saved
// numerical authority or return-current provider occupancy.
struct rs_conditional_compact_metrics {
  uint64_t fixed_roots{},transfer_paths{},fixed_nodes{},unary_nodes{},live_nodes{},live_arcs{},classes{};
  uint64_t compile_work{},prepare_work{},selection_work{},evaluation_work{};
  uint64_t fixed_node_class_cells{},basis_node_class_cells{},live_node_class_cells{};
  uint64_t encoding_work{},application_work{},encodes{},applications{},response_reads{};
  uint64_t cache_payload_bytes{},cache_capacity_bytes{},cache_charge_bytes{},geometry_capacity_bytes{};
  uint64_t preparation_scratch_peak_bytes{},live_plane_capacity_bytes{},copy_bytes{};
  uint64_t reuse_dependency_arcs{},reuse_cached_operations{},reuse_classes{},reuse_capacity_bytes{},reuse_charge_bytes{};
  uint64_t reuse_dirty_operations{},reuse_dirty_arcs{},reuse_reads{},reuse_writes{},reuse_miss_tiles{},reuse_committed_tiles{};
  bool requested{},plan_ready{},responses_ready{};
  bool reuse_requested{},reuse_ready{},reuse_fallback{},reuse_withdrawn{};
};
// Common search quantities retain the old mathematical meanings. There is no
// old automatic-common-port initial record in this separately named type.
struct rs_conditional_chart_search_progress {
  rs_status status{rs_status::unavailable};
  rs_scaffold_outcome outcome{rs_scaffold_outcome::unavailable};
  rs_chart_optimize_stop stop{rs_chart_optimize_stop::none};
  error stop_error{};
  uint64_t max_prefixes{},max_extra_witnesses{},work{},setup_work{},control_work{},restore_work{},bound_work{},witness_work{};
  uint64_t prefix_transactions{},dp_attempts{},bounds_completed{},pruned_prefixes{},exact_leaves_completed{},identity_skipped{},max_prefix_depth{};
  uint64_t bound_tiles{},bound_classes_completed{},bound_node_class_cells{};
  uint64_t provisional_gains{},witness_attempts{},emission_attempts{},emissions_completed{},whole_score_attempts{},whole_scores_completed{},improvements{};
  uint64_t seed_emission_attempts{},seed_emissions_completed{},seed_score_attempts{},seed_scores_completed{},verification_work{};
  uint64_t lower_bound{},upper_bound{},selected_derivation{};
  uint64_t materialized_nodes{},materialized_clade_members{},topology_copy_bytes{},source_copy_bytes{},extra_copy_bytes{};
  uint64_t prefix_trace_rows{},trace_copy_bytes{},trace_capacity_bytes{},trace_charge_bytes{};
  rs_score_metrics verification{};
  // Live owned-serial query diagnostics. Never serialized as paused coverage.
  rs_conditional_pruning_metrics pruning{};
  rs_conditional_compact_metrics compact{};
  bool selected_derivation_available{},lower_bound_available{},returned_identity{},witness_verified{},completed{},optimal{},improved{},cancelled{};
};
struct rs_conditional_chart_session_metrics {
  rs_chart_session_phase phase{rs_chart_session_phase::unavailable};
  rs_conditional_chart_initial_metrics initial{};
  rs_conditional_chart_search_progress search{};
  rs_conditional_prefix_interval last_prefix{};
  uint64_t version{},work{},admission_work{},advances{},prefixes_completed{};
  uint64_t next_port{__UINT64_MAX__},next_local_selector{},next_rank{},active_words{},retained_budget{};
  bool next_rank_available{},active_words_available{};
};
struct rs_conditional_chart_search_metrics {
  uint64_t version{},projection_work{},projection_copy_bytes{},shared_domain_bytes{};
  rs_conditional_chart_session_metrics session{};
  bool attempted{},completed{};
};
struct rs_conditional_chart_query_metrics {
  rs_conditional_prefix_interval prefix{};
  uint64_t work{},projection_work{},projection_copy_bytes{},bound_work{},materialization_work{},verification_work{},copied_bytes{};
  uint64_t total{},ua{},rank{};
  bool rank_available{},attempted{},completed{},verified{},cancelled{};
};
struct rs_conditional_chart_persistence_metrics {
  rs_conditional_chart_metrics builder{};
  rs_conditional_chart_session_metrics session{};
  uint64_t work{},io_work{},identity_work{},structure_work{},rebuild_work{},verification_work{};
  uint64_t bytes{},mapped_bytes{},copy_bytes{},io_peak_bytes{},domain_peak_bytes{},query_peak_bytes{};
  bool attempted{},completed{},published{},restored{},cancelled{},integrity_checked{},snapshot_matched{};
  bool temporary_created{},temporary_cleaned{};
};

class rs_conditional_chart_builder;
class rs_conditional_chart_session {
  friend class rs_conditional_chart_builder;
  friend struct rs_conditional_chart_detail::configuration_access;
  struct state;state* state_{};memory_budget* memory_{};
 public:
  rs_conditional_chart_session() noexcept;
  ~rs_conditional_chart_session();
  rs_conditional_chart_session(const rs_conditional_chart_session&)=delete;
  rs_conditional_chart_session& operator=(const rs_conditional_chart_session&)=delete;
  bool advance(uint64_t,rs_conditional_chart_session_metrics&,error&,ogi::stop_token={}) noexcept;
  bool advance_parallel(uint64_t,sampling_executor&,rs_chart_execution_limits,
      rs_conditional_chart_session_metrics&,rs_chart_execution_metrics&,error&,ogi::stop_token={}) noexcept;
  bool inspect(rs_conditional_chart_session_metrics&,error&) const noexcept;
  bool inspect_assignment(rs_conditional_assignment_set,uint64_t port,
      rs_conditional_chart_assignment&,error&) const noexcept;
  bool finish(rs_fold&,rs_conditional_chart_session_metrics&,error&,ogi::stop_token={}) noexcept;
  bool checkpoint(const char*,memory_budget& io,rs_chart_persistence_limits,
      rs_conditional_chart_persistence_metrics&,error&) const noexcept;
  // Donor count0 represents the exact carrier-only language; the donor span
  // may be nullptr only in that case. Appends retain this zero-origin lineage.
  bool restore(const rs_fold& carrier,const rs_fold* const* donors,size_t donor_count,
      const rs_conditional_port_spec*,size_t plan_count,rs_chart_band,const char*,
      const load_options& primary,memory_budget& alternate,memory_budget& domain,memory_budget& query,
      memory_budget& io,rs_chart_persistence_limits,rs_conditional_chart_persistence_metrics&,error&) noexcept;
  void reset() noexcept;
};
class rs_conditional_chart_builder {
  friend struct rs_conditional_chart_detail::configuration_access;
  struct state;state* state_{};memory_budget* memory_{};
 public:
  rs_conditional_chart_builder() noexcept=default;
  ~rs_conditional_chart_builder();
  rs_conditional_chart_builder(const rs_conditional_chart_builder&)=delete;
  rs_conditional_chart_builder& operator=(const rs_conditional_chart_builder&)=delete;
  // Zero donors compile the exact carrier-only language and pin its one
  // source. The donor span may be nullptr only when donor_count is zero.
  bool initialize(const rs_fold& carrier,const rs_fold* const* donors,size_t donor_count,
      const rs_conditional_port_spec*,size_t plan_count,rs_chart_band,memory_budget& domain,
      memory_budget& query,rs_part_family_limits,rs_conditional_chart_update_metrics&,error&) noexcept;
  bool add(const rs_fold&,memory_budget& query,rs_context_limits,rs_conditional_chart_update_metrics&,error&) noexcept;
  bool inspect(rs_conditional_chart_metrics&,error&) const noexcept;
  bool inspect_port(uint64_t,rs_conditional_port_metrics&,error&) const noexcept;
  bool inspect_member(uint64_t port,uint64_t member,uint64_t& logical_rank,error&) const noexcept;
  bool inspect_partition(uint64_t port,uint64_t partition,rs_conditional_partition_metrics&,error&) const noexcept;
  bool inspect_partition_member(uint64_t port,uint64_t partition,uint64_t side,uint64_t ordinal,
      uint64_t& logical_rank,error&) const noexcept;
  bool inspect_context(uint64_t port,uint64_t partition,uint64_t side,uint64_t context,
      rs_conditional_context_metrics&,error&) const noexcept;
  bool inspect_context_node(uint64_t port,uint64_t partition,uint64_t side,uint64_t context,uint64_t node,
      rs_conditional_annotation&,error&) const noexcept;
  bool bound_prefix(const rs_conditional_chart_choice*,size_t,memory_budget& query,rs_context_limits,
      rs_conditional_chart_query_metrics&,error&) const noexcept;
  bool display(const rs_conditional_chart_choice*,size_t,rs_fold& destination,const load_options&,
      memory_budget& query,rs_context_limits,rs_conditional_chart_query_metrics&,error&) const noexcept;
  bool begin_search(rs_conditional_chart_session& fresh,const load_options& primary,memory_budget& alternate,
      memory_budget& domain,memory_budget& query,rs_chart_session_limits,
      rs_conditional_chart_search_metrics&,error&) const noexcept;
  bool checkpoint(const char*,memory_budget& io,rs_chart_persistence_limits,
      rs_conditional_chart_persistence_metrics&,error&) const noexcept;
  // Zero-origin donor lineage remains valid before and after real appends.
  bool restore(const rs_fold& carrier,const rs_fold* const* donors,size_t donor_count,
      const rs_conditional_port_spec*,size_t plan_count,rs_chart_band,const char*,memory_budget& domain,
      memory_budget& query,memory_budget& io,rs_chart_persistence_limits,
      rs_conditional_chart_persistence_metrics&,error&) noexcept;
  void reset() noexcept;
};
} // namespace ogi_phylo
