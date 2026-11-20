#pragma once
#include <ogi_phylo/native_context_chart.hpp>
#include <ogi_phylo/larch3_native_dag_chart.hpp>

namespace ogi_phylo::larch3 {
// One invocation-scoped portfolio on the ORIGINAL frozen witness. Shared
// preparation retires before return; no prepared handle or Source view escapes.
// BEST owns the minimum checked baseline/region checkpoint, with earlier ties.
// Regional values retain separate fixed-exterior scopes; gains are not summed.
// Root order, repeats and overlap remain explicit in the copied report.
// Shared preparation has independent per-phase shared_work_limit ceilings,
// narrowed by workspace max_node_site_work. Regional chart/search/matching/
// extraction retain chart-work ceilings. Primary context whole publication,
// one aggregate across all extra whole publications, and final graft publication
// have independent positive finite allowances narrowed by max_node_site_work.
// States/combinations remain chart-only. Metered work is an observed sum, with
// saturation flags, rather than one global work allowance.
struct resident_native_chart_portfolio_report {
  native_context_portfolio_policy policy{};
  native_context_portfolio_report portfolio{};
  native_dag_chart_budget output{};
  uint64_t roots[native_context_portfolio_capacity]{};size_t root_count{},requested_root_count{};
  uint32_t source_slot{__UINT32_MAX__},witness_slot{__UINT32_MAX__},output_slot{__UINT32_MAX__};
  uint64_t source_generation{},witness_generation{},output_generation{},mode{};
  uint64_t output_allowance{},private_reserved_bytes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
} // namespace ogi_phylo::larch3
