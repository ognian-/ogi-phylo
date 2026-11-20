#pragma once
#include <ogi_phylo/native_context_chart.hpp>
#include <ogi_phylo/larch3_native_dag_chart.hpp>

namespace ogi_phylo::larch3 {
// One joined fixed-exterior graft-family query. Native publication and
// workspace ownership transfer are separate receipts. Only PUBLISHED keeps
// an independently owned complete whole tree after this call. It may be a
// charted graft or a verified witness/context checkpoint, and may be worse
// than the freshly checked WITNESS. The caller retains/adopts its baseline
// explicitly. A scoped exact chart VALUE can survive a finite emission/graft
// refusal; a fallback output does not automatically attest that value.
// POLICY.enrich and POLICY.max_source_variants capture the effective command
// controls (defaults true/eight), reported as enrichment_enabled and
// max_source_variants in the command response.
// --chart-work supplies independent per-phase ceilings for chart work,
// extraction, matching, boundary preparation, optional enrichment/publication,
// and whole graft publication. A refusal may precede chart initialization;
// these ceilings are separate allowances, not one shared work budget.
// Each extraction attempt receives the extraction ceiling; reported extraction
// work sums those attempts across variants and context inputs.
// --chart-states and --chart-combinations apply only to the chart.
struct resident_native_chart_context_report {
  native_context_chart_policy policy{};
  native_context_chart_report context{};
  native_dag_chart_budget output{};
  uint32_t source_slot{__UINT32_MAX__},witness_slot{__UINT32_MAX__},output_slot{__UINT32_MAX__};
  uint64_t source_generation{},witness_generation{},output_generation{},source_root{__UINT64_MAX__};
  uint64_t output_allowance{},private_reserved_bytes{},reserved_bytes{},total_ns{};
  bool attempted{},published{},cancelled{};
};
} // namespace ogi_phylo::larch3
