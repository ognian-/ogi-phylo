#pragma once
#include <ogi_phylo/rs_chart_session.hpp>
namespace ogi_phylo {
namespace rs_chart_builder_detail {struct configuration_access;}
struct rs_chart_builder_metrics {
  uint64_t version{},donors{},ports{},partitions{},options{};
  uint64_t compiled_nodes{},compiled_partitions{},compiled_slots{},compiled_alternatives{};
  uint64_t domain_current_bytes{},domain_peak_bytes{};
  bool ready{};
};
struct rs_chart_builder_port_metrics {
  uint64_t ordinal{},carrier_cut{},parent{__UINT64_MAX__},depth{},leaves{};
  uint64_t partitions{},options{},derivations{};
  uint64_t family_revision{},compiled_revision{};
};
struct rs_chart_builder_update_metrics {
  rs_chart_builder_metrics before{},after{};
  uint64_t work{},compatibility_work{},index_work{},selection_work{},delta_work{},family_work{},compile_work{},control_work{};
  uint64_t copied_bytes{},growth_copied_bytes{};
  uint64_t changed_ports{},rebuilt_ports{},reused_ports{},rebuilt_families{},reused_families{};
  uint64_t new_source_maps{},reused_source_maps{},compiled_nodes_new{},compiled_nodes_shared{};
  bool attempted{},completed{},changed{},source_added{},whole_duplicate{},domain_grew{},root_rebuilt{},cancelled{};
};
struct rs_chart_builder_search_metrics {
  uint64_t version{},projection_work{},projection_copy_bytes{},shared_domain_bytes{};
  rs_chart_session_metrics session{};
  bool attempted{},completed{};
};
struct rs_chart_builder_persistence_metrics {
  rs_chart_builder_metrics builder{};
  uint64_t work{},io_work{},identity_work{},structure_work{},rebuild_work{};
  uint64_t bytes{},mapped_bytes{},copy_bytes{},io_peak_bytes{};
  bool attempted{},completed{},published{},restored{},integrity_checked{},snapshot_matched{},cancelled{};
};
class rs_chart_builder {
  friend struct rs_chart_builder_detail::configuration_access;
  struct state;state* state_{};memory_budget* memory_{};
  bool initialize_impl(const rs_fold&,const rs_fold* const*,size_t,const uint64_t*,rs_chart_band,
      memory_budget&,memory_budget&,rs_part_family_limits,rs_chart_builder_update_metrics&,error&) noexcept;
 public:
  rs_chart_builder() noexcept=default;
  ~rs_chart_builder();
  rs_chart_builder(const rs_chart_builder&)=delete;
  rs_chart_builder& operator=(const rs_chart_builder&)=delete;
  bool initialize(const rs_fold& carrier,const rs_fold* const* donors,size_t count,
      rs_chart_band,memory_budget& domain,memory_budget& query,rs_part_family_limits,
      rs_chart_builder_update_metrics&,error&) noexcept;
  bool add(const rs_fold& donor,memory_budget& query,rs_context_limits,
      rs_chart_builder_update_metrics&,error&) noexcept;
  bool inspect(rs_chart_builder_metrics&,error&) const noexcept;
  bool inspect_port(uint64_t,rs_chart_builder_port_metrics&,error&) const noexcept;
  bool begin_search(rs_chart_session& fresh,const load_options& primary,memory_budget& alternate,
      memory_budget& domain,memory_budget& query,rs_chart_session_limits,
      rs_chart_builder_search_metrics&,error&) const noexcept;
  bool checkpoint(const char*,memory_budget& io,rs_chart_persistence_limits,
      rs_chart_builder_persistence_metrics&,error&) const noexcept;
  bool restore(const rs_fold& carrier,const rs_fold* const* donors,size_t count,const char*,
      memory_budget& domain,memory_budget& query,memory_budget& io,
      rs_chart_persistence_limits,rs_chart_builder_persistence_metrics&,error&) noexcept;
  void reset() noexcept;
};
}
