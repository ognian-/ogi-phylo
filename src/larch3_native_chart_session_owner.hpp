#pragma once

#include <ogi_phylo/larch3_workspace.hpp>

namespace ogi_phylo::larch3::native_chart_session_detail {
inline native_dag_chart_budget observed(const memory_budget& b) noexcept {
  return {b.limit(),b.current(),b.peak(),b.scratch_peak(),b.allocation_count(),b.tracked_copy_bytes()};
}
inline ogi::stop_token cancellation(const workspace_options& options) noexcept {
  return options.native_chart.limits.cancellation.stop_possible()?options.native_chart.limits.cancellation:options.cancellation;
}

} // namespace ogi_phylo::larch3::native_chart_session_detail

namespace ogi_phylo::larch3 {
struct workspace::native_chart_session_owner {
  char name[64]{};object_handle source{};native_dag_chart_policy policy{};
  dag_fitch_chart_extension_limits extension_policy{};
  memory_budget controller,scratch;
  resident_native_dag_chart_report last{};
  struct checked_publication {
    object_handle output{},source{};
    uint64_t total{},ua{};
  } checked;
  bool finish_attempted{},checkpoint_attempted{},poisoned{};
  dag_fitch_chart value;
  native_chart_session_owner(uint64_t bytes,uint64_t query) noexcept:controller{bytes},scratch{query}{}
};
} // namespace ogi_phylo::larch3
