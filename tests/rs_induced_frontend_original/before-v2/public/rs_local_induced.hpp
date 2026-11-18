#pragma once
#include <ogi_phylo/rs_local_contributors.hpp>
#include <ogi_phylo/rs_induced_grammar.hpp>

namespace ogi_phylo {
// Optional synchronous read-only inspection. GRAMMAR and ROWS are borrowed
// only during INSPECT; no pointer may escape, and the domain must not be
// reentered/reset/mutated. Only accessors and inspect are permitted, not
// envelopes/first_display or construction. Client inspection/output is
// outside kernel WORK.
// Returning false withdraws the response's completion and aggregate bounds.
struct rs_local_induced_observer {
  void* context{};
  bool (*inspect)(void*,const rs_induced_grammar&,ogi::span<const rs_induced_row>,error&) noexcept{};
};
struct rs_local_induced_metrics {
  rs_local_domain_metrics domain{};
  rs_induced_metrics restriction{};
  rs_induced_response_metrics response{};
  // Narrowed admission limits. The induced kernel is serial: tile_classes is
  // a captured admission guard; WORK/max_classes/cancellation govern its DP.
  rs_context_limits effective{};
  rs_status status{rs_status::unavailable};
  uint64_t input_generation{},input_revision{},members{},work_limit{},work{},parse_work{},
           restriction_work{},response_work{},observer_work{},copy_bytes{};
  bool attempted{},completed{},lower_bound_available{},observed{},cancelled{},stale{};
};
// rs_local_domain::induced_response consumes sorted unique original GLOBAL
// ranks. induced_response_csv accepts a dequoted digits/comma payload (empty
// means epsilon), with no whitespace, signs or escapes. Parsing and both
// kernel phases share the same operation and retained epoch W allowance.
// The response is exactly the induced language R_S(L_input_revision), with
// original full observations/classes/weights/reference. Its classwise inside
// minima and separate one-edge reference closures are relaxations, not a
// coherent optimum, whole witness score, exterior/graft product, UA or cash
// assertion.
// No J/P, language, carrier, RNG, USED or history changes. A retained session's
// original remaining W also bounds the diagnostic, including stopped/complete
// cursors; its paid work/copies are updated without changing schedule or
// completion. Open numerical prepared/ordinary owners must first be closed.
// Every temporary owner/row/parser allocation retires before return. RESPONSE
// rows_retained is therefore false on return; use OBSERVER for exact rows and
// structure. Failed/cancelled prefixes retain costs but clear bound totals.
} // namespace ogi_phylo
