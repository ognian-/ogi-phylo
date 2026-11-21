#pragma once
#include <ogi_phylo/native_context_chart.hpp>
#include <ogi_phylo/larch3_native_dag_chart.hpp>

namespace ogi_phylo::larch3 {
struct native_chart_response_file_report {
  uint64_t limit_bytes{},accepted_bytes{},written_bytes{},write_calls{},endpoints{},classes{},sites{},nodes{};
  uint64_t format_work{},copy_bytes{},reserved_bytes{},owner_peak_bytes{},owner_current_bytes{};
  error problem{};
  bool requested{},opened{},sealed{},published{},completed{},refused{},owners_retired{},temporary_cleaned{};
};
// One owned ordinary WHOLE fixed-scaffold grammar, with no selected whole
// tree, optimum, TOTAL or UA receipt. PUBLISHED transfers grammar ownership
// only. Source/Witness/preparation can retire after a successful publication.
// Checked baseline scores remain baseline-only; regional Q values describe
// historical single-carrier endpoints under the original frozen witness.
// They are neither family optima nor additive composition certificates.
// All requested roots must map to distinct pairwise-disjoint proper carriers;
// duplicate/nested/overlapping requests refuse without publishing a subset.
// MODE0 retains Source+witness families only, MODE1 adds random local search,
// MODE2 warm+random. Existing chart_free performs explicit joint selection and
// independent whole verification if its separate finite policy admits it.
struct resident_native_chart_enrich_report {
  native_context_enrich_policy policy{};
  native_context_enrich_report enrichment{};
  native_dag_chart_budget output{};
  uint64_t roots[native_context_portfolio_capacity]{};size_t root_count{},requested_root_count{};
  uint32_t source_slot{__UINT32_MAX__},witness_slot{__UINT32_MAX__},output_slot{__UINT32_MAX__};
  uint64_t source_generation{},witness_generation{},output_generation{},mode{},output_nodes{},output_edges{};
  uint64_t output_allowance{},private_reserved_bytes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
  native_chart_response_file_report response_file{};
};
} // namespace ogi_phylo::larch3
