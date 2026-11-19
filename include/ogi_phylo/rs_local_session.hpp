#pragma once
#include <ogi_phylo/rs_local_part_round.hpp>
#include <ogi_phylo/rs_local_repartition.hpp>
#include <ogi_phylo/rs_local_seam_round.hpp>
#include <ogi_phylo/rs_local_ordinary_enrichment.hpp>
#include <ogi_phylo/rs_local_induced_optimize.hpp>

namespace ogi_phylo {
enum class rs_local_session_profile : uint8_t {scoped_controller,full_line};
enum class rs_local_full_line_language : uint8_t {frozen_plan,induced_rich};
// One durable USED row. MEMBERS is its exact stored member count; the separate
// member getter returns canonical global logical ranks in ascending order.
struct rs_local_session_used_locus {uint64_t part_key{},revision{},members{};};
enum class rs_local_session_completion : uint8_t {
  none,scoped_schedule,full_line_schedule,full_line_neighborhood,
  full_line_rich_schedule,full_line_rich_neighborhood
};
enum class rs_local_line_probe_result : uint8_t {none,improved,uncensored_refutation,censored};
enum class rs_local_line_part_stop : uint8_t {
  none,improved,no_loci,draw_terminal,neighborhood_terminal,round_limit,
  work_limit,trial_limit,search_censored,collective_censored,fallback_censored,cancelled,invalid
};
struct rs_local_line_round_metrics {
  uint64_t part_key{},ordinal{},input_revision{},result_revision{},initial_rng{},next_rng{};
  uint64_t before_total{},before_ua{},after_total{},after_ua{},restart0_baseline{};
  uint64_t loci{},grafts{},strict_grafts{},collective_prefixes{},fallback_probes{},fallback_completed{},temporary_copy_bytes{},new_contexts{};
  rs_local_line_probe_result collective{rs_local_line_probe_result::none};
  rs_local_line_part_stop stop{rs_local_line_part_stop::none};
  bool attempted{},closed{},cash_verified{},search_censored{},collective_unresolved{},adopted{};
};
// One closed rich-lane attempt. Refutation belongs to INPUT_REVISION only;
// publication/adoption changes the family or exterior and prevents that stamp
// from certifying RESULT_REVISION. Candidate TOTAL is contextual, not a UA or
// whole verification receipt. Paid work/objectives include failed prefixes.
enum class rs_local_session_rich_stop : uint8_t {
  none,complete,no_endpoint,prefix_limit,objective_limit,work_limit,trial_limit,
  resource_limit,cancelled,unsupported,invalid,round_limit
};
struct rs_local_session_rich_metrics {
  uint64_t part_key{__UINT64_MAX__},input_revision{},result_revision{},work{},objectives{},prefixes{},new_contexts{};
  uint64_t before_total{},candidate_total{},after_total{};
  rs_local_session_rich_stop stop{rs_local_session_rich_stop::none};
  bool attempted{},finished{},completed{},optimal{},candidate_available{},published{},adopted{},refuted{},censored{};
};
// Compact logical last-split history only. Child counters name induced/import
// DAGs, never PLAN port counts. Closed child chains grant no numerical rows or
// current bracket authority; fresh result-revision gates remain separate.
struct rs_local_session_split_metrics {
  rs_local_repartition_family family{rs_local_repartition_family::current_tree};
  uint64_t parent_key{__UINT64_MAX__},input_revision{},result_revision{},work{},trials{},copy_bytes{},
           rich_child_work{},rich_child_objectives{};
  uint64_t child_members[2]{},child_restriction_nodes[2]{},child_restriction_edges[2]{},
           child_import_nodes[2]{},child_import_edges[2]{},child_import_work[2]{},child_import_copy_bytes[2]{};
  rs_local_repartition_stop stop{rs_local_repartition_stop::none};
  bool attempted{},completed{},published{},censored{},child_closed[2]{},
       child_restriction_completed[2]{},child_import_completed[2]{};
};
// Whole accumulated-language query, distinct from the part/exterior rich
// family. The candidate already belongs to L; only a strict verified adoption
// changes the carrier, with no neutral grammar publication. Logical history
// persists cold; current optimum authority also needs fresh identity/currentness.
struct rs_local_session_whole_metrics {
  uint64_t input_revision{},result_revision{},members{},nodes{},edges{},work{},objectives{},prefixes{},
           before_total{},candidate_total{},after_total{};
  rs_local_session_rich_stop stop{rs_local_session_rich_stop::none};
  bool attempted{},finished{},completed{},optimal{},candidate_available{},adopted{},censored{};
};
enum class rs_local_session_phase : uint8_t {
  none,enrichment,repartition,seams,pools,parts,family,bracket,complete,stopped
};
enum class rs_local_session_stop : uint8_t {
  none,complete,step_limit,work_limit,trial_limit,enrichment_limit,round_limit,
  neighborhood_limit,pool_limit,prefix_limit,resource_limit,cancelled,stale,invalid
};
struct rs_local_session_limits {
  rs_context_limits kernel{.work={600000000000ULL},.tile_classes=64};
  rs_local_prepared_limits local{.kernel={.work={600000000000ULL},.tile_classes=64}};
  rs_local_enrichment_limits ordinary{.kernel={.work={600000000000ULL},.tile_classes=64},
    .ordinary={.max_node_site_work=600000000000ULL,.numeric_source_removal=true,.numeric_source_work=600000000000ULL},
    .proposal_policy=rs_local_enrichment_proposal_policy::source_best};
  // Split-child family is captured separately from full_line_language.
  // Inner payloads through4 restore CURRENT_TREE; new requests default rich.
  rs_local_repartition_limits repartition{.kernel={.work={600000000000ULL},.tile_classes=64},
    .enrichment={.kernel={.work={600000000000ULL},.tile_classes=64}}};
  rs_local_seam_round_limits seam{.search={.kernel={.work={600000000000ULL},.tile_classes=64}}};
  rs_local_rich_sweep_limits tuples{.kernel={.work={600000000000ULL},.tile_classes=64},.optimal_pools=true};
  rs_chart_session_limits family{.family={.kernel={.work={600000000000ULL},.tile_classes=64}}};
  // starts1 requires depth0; starts2..8 requires depth1..64. This admission
  // rule also applies when FULL_LINE uses its separate domain search policy.
  uint64_t max_trials{1000000},starts{2},perturbation_depth{2};
  uint64_t max_enrichment_passes{16},max_part_rounds{4},max_quanta{64},spr_cuts{64},seed{2718};
  bool repartition_enabled{true},seams_enabled{true},joint_search{};
  rs_local_session_profile profile{rs_local_session_profile::scoped_controller};
  uint64_t loci_per_round{8},locus_min_leaves{13},locus_max_leaves{100};
  // New FULL_LINE begins use the rich induced family automatically. Archives
  // before inner session payload4 decode FROZEN_PLAN with their old semantics.
  rs_local_full_line_language full_line_language{rs_local_full_line_language::induced_rich};
  rs_local_induced_optimize_limits rich{.kernel={.work={600000000000ULL},.tile_classes=64}};
};
enum class rs_local_session_bound_domain : uint8_t {none,full_grammar,retained_pool};
struct rs_local_session_bracket {
  rs_local_session_bound_domain domain{rs_local_session_bound_domain::none};
  uint64_t revision{},ports{},partitions{},contexts{},lower{},upper{},ua{};
  // A retained-pool bound never authorizes pruning of the full grammar.
  bool lower_available{},upper_verified{};
};
struct rs_local_session_metrics {
  rs_local_domain_metrics domain{};
  rs_local_session_limits operation{};
  rs_local_session_phase phase{rs_local_session_phase::none};
  rs_local_session_stop stop{rs_local_session_stop::none};
  rs_local_session_bracket grammar{},pool{};
  uint64_t input_revision{},revision{},next_part{},next_start{},parts{},steps{};
  uint64_t work_limit{},work{},trial_limit{},trials{},control_work{},copy_bytes{};
  uint64_t enrichment_passes{},part_rounds{},attempts{},parts_visited{},retired_parts{};
  uint64_t new_contexts{},adoptions{},splits{},seam_rounds{},pool_sweeps{},family_queries{};
  bool attempted{},active{},completed{},retained{},cancelled{},stale{};
  bool enriched{},repartition_complete{},placement_terminal{},pool_one_away_terminal{},parts_terminal{},identity_verified{};
  rs_local_session_completion completion{rs_local_session_completion::none};
  rs_local_line_round_metrics line{};
  uint64_t loci_drawn{},grafts{},collective_probes{},collective_refutations{},collective_censors{},fallback_probes{},fallback_completed{};
  rs_local_session_rich_metrics rich{};
  uint64_t rich_queries{},rich_completed{},rich_censors{},rich_publications{},rich_adoptions{},rich_work{},rich_objectives{};
  rs_local_session_split_metrics split{};
  uint64_t split_queries{},split_completed{},split_censors{},split_publications{},split_work{},split_trials{},split_copy_bytes{};
  rs_local_session_whole_metrics whole{};
  uint64_t whole_queries{},whole_completed{},whole_censors{},whole_adoptions{},whole_work{},whole_objectives{};
};
// The cursor belongs to the existing local-domain epoch. Only closed logical
// boundaries are durable; numerical prepared owners never enter an archive.
// Advance0/inspect are pure. Fixed options and paid W/P/J survive every call
// and restore; a zero fair trial share must yield, not invoke legacy quota0.
// Completion is scoped to the recorded grammar/placement/pools/proposal domain,
// never global phylogenetic convergence. Discard drops scheduling only.
// Positive advance visits append-only exact epoch keys (all PLAN sizes), in a
// seeded rotation for each restart; synthetic whole-envelope port0 is excluded.
// Per-cycle tier shares reserve later work, unused shares carry forward, and a
// zero share yields an incomplete visit rather than a legacy unlimited quota.
// External revision changes fence advancement until explicit discard/begin.
// Stored policies contain no cancellation tokens; cancellation is per call.
// FULL_LINE locus perturbations, sweeps, keys, donors, workers and factoring
// inherit the frozen domain trajectory.search policy. Session starts overrides
// restart count; shared remaining WORK/J narrow each call. Session perturbation_depth,
// max_quanta and spr_cuts govern the prepared/enrichment/repartition tiers.
// The mask-aware prepared fallback declares one CURRENT start on restart0 and
// one PERTURBED start on later visits, using session perturbation_depth and seed
// schedule. Its operation.local policy is narrowed by the fair remaining WORK/J
// and held domain limits; prepared numerical workers are serial. Only a positive
// prepared.retained count permits publication. Completed duplicate-only visits
// close as no-change scheduling completions without inventing an endpoint;
// pre-seed WORK/J/quantum stops close as incomplete, preserving their paid prefix.
// FULL_LINE uses serial per-part closed rounds, exact member-set USED-LOCI and
// the existing contextual multistart/conditional chart engines. Best legal
// endpoints enrich the grammar even when neutral/worse; strict absorption is
// measured against each search's own unperturbed restart0 context. Cash verifies
// the represented current witness and grants no rich-grammar optimum claim. The collective
// domain is the full accumulated part grammar with current exterior topology;
// exterior labels remain free. A censored collective remains unresolved after
// a successful base-plus-single-graft fallback. Neither completion kind claims
// an unrestricted phylogenetic or exact whole-grammar optimum. FULL_LINE_SCHEDULE
// includes used-locus exhaustion and identical draws; FULL_LINE_NEIGHBORHOOD
// additionally requires every live part's current-revision collective refutation
// and completed single-graft confirmation. Used member identities survive adoption;
// no-loci never claims a fresh sweep of prior loci under a changed exterior.
// INDUCED_RICH additionally searches the exact rich restriction at the current
// proper part with one actual frozen exterior and free exterior labels. The
// declared family may enlarge the old language. Neutral/worse coherent
// endpoints may enrich it; strict verified whole TOTAL alone adopts a carrier.
// Rich schedule completion requires an unchanged, uncensored current-revision
// rich refutation for every live proper internal part. Rich neighborhood also
// requires the legacy clean neighborhood proof. Publication/adoption invalidates
// earlier revision stamps. FROZEN_PLAN completion keeps its historical scope.
} // namespace ogi_phylo
