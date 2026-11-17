#pragma once
#include <ogi_phylo/rs_local_contributors.hpp>
#include <ogi_phylo/radius_spr.hpp>

namespace ogi_phylo {
enum class rs_local_enrichment_stop : uint8_t {
  none,complete,no_addition,round_limit,objective_limit,work_limit,retention_limit,incomplete,cancelled,invalid
};
// Bound on this owner's accumulated enrichment, permanently narrowed by the
// first admitted call and carried by normal owned-domain checkpoints. Ordinary
// cells are the actual baseline/query node+edge cells, including failed work.
// source_best additionally includes numerical-removal cells and event-baseline
// capture cells when no DP baseline cells were emitted.
// Their stop is checked at complete candidate boundaries (one query can cross
// it); max_node_site_work still bounds every individual ordinary preparation.
struct rs_local_enrichment_policy {
  uint64_t max_rounds{16},max_objectives{100000},max_cells{1000000000000ULL},max_retained{128};
};
enum class rs_local_enrichment_proposal_policy : uint8_t {all_pairs,source_best};
struct rs_local_enrichment_limits {
  rs_context_limits kernel{.tile_classes=64};
  fitch_options ordinary{};
  rs_local_enrichment_policy cumulative{};
  uint64_t radius{2},pair_cap{1000},neutral{4},improving{4};
  // source_best is a bounded generator of one nonworsening TOTAL/ID winner
  // per proper part source. It is not all-pair grammar exhaustion. Unsupported
  // ordinary/ambiguous bindings retain their separate native RS route. Fast
  // use requires an owned preparation and sparse numeric source reuse; a cold
  // external call or nonnumeric configuration explicitly reports all_pairs
  // fallback. An unsupported current-carrier projection returns unsupported
  // with fast_fallback, before any graph authority is published.
  rs_local_enrichment_proposal_policy proposal_policy{rs_local_enrichment_proposal_policy::all_pairs};
};
// Ordinary objectives (baseline + completed trial queries) and part/context
// objectives are NOT RS joint J. Intake rebuilds observations/classes only;
// it does not invoke rs_tree::score. Existing whole query/adoption owns J.
// A context objective reduces every original weighted class in the selected
// part's exact whole-carrier four-state outside context. It is not a whole
// materialized witness receipt. Only the existing query can adopt a whole tree.
struct rs_local_enrichment_summary {
  bool bound{};
  rs_local_enrichment_policy policy{};
  uint64_t attempts{},finished{},failures{},work{},ordinary_objectives{},ordinary_cells{},context_objectives{};
  uint64_t captured{},admitted{},new_contexts{};
  uint64_t last_port{},input_revision{},result_revision{};
  rs_local_enrichment_stop stop{rs_local_enrichment_stop::none};
};
// True return means the complete captured prefix was admitted (or no addition
// was found), not a complete radius neighborhood/plateau. Inspect summary.stop.
// A pair cap may publish its complete-key prefix with incomplete/objective_limit;
// allocation, capture, score, merge or cancellation failure publishes nothing.
// captured is the size of the final private bounded bank, including failed
// call prefixes; admitted/new_contexts count only published structural union.
// Replacements/temporary copies are paid in work/copy metrics, not bank size.
// copy_bytes is this call's actual eight-provider copy delta. The legacy
// domain.copy_bytes field is not a complete aggregate of refinement/enrichment;
// provider counters and this call's metric remain the copy-cost observations.
struct rs_local_enrichment_metrics {
  rs_local_domain_metrics domain{};
  rs_local_enrichment_summary summary{};
  radius_spr_report ordinary{};
  spr_metrics topology{};
  uint64_t work{},bridge_work{},capture_work{},context_work{},staging_work{},compile_work{},control_work{},copy_bytes{};
  // Fast source-best only: actual native numeric_source_work, debited once
  // into the same RS acquisition W. Legal/control visits are control_work.
  // Legacy all_pairs keeps its existing cells/native Fitch work units.
  uint64_t ordinary_work{};
  uint64_t captured{},duplicates{},admitted{},new_contexts{},context_objectives{};
  // Exact structural membership before numeric evaluation; work is a subset
  // of staging_work, never an additional owner debit.
  uint64_t membership_checks{},membership_hits{},membership_work{};
  uint64_t preparation_work{},observation_work{},context_prepare_work{},preparation_copy_bytes{};
  // Current persistent support charge across its actual providers; peak is
  // the observed public-boundary high-water, not a sum of provider maxima.
  // Workspace role metrics separately retain all transient allocation peaks.
  uint64_t preparation_current_bytes{},preparation_peak_bytes{},prepared_contexts{};
  uint64_t preparation_ns{},bridge_ns{},capture_ns{},context_ns{},staging_ns{},compile_ns{};
  bool attempted{},finished{},published{},cancelled{},stale{};
  bool preparation_ready{},preparation_reused{},context_reused{};
  rs_local_enrichment_proposal_policy proposal_policy{rs_local_enrichment_proposal_policy::all_pairs};
  uint64_t source_searches{},legal_checks{},filtered_pairs{},source_prunes{};
  // fast_complete covers only the bounded source-best generator schedule.
  // ordinary.complete and its legacy improvement/tie/worse bins are unused
  // by this route; ordinary pairs/scored_pairs count admitted/exact points.
  // SEARCH exposes no trial UA; baseline UA and fresh RS F/G remain exact.
  bool fast_eligible{},fast_used{},fast_fallback{},fast_complete{};
};
} // namespace ogi_phylo
