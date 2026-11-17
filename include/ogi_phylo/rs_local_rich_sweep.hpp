#pragma once
#include <ogi_phylo/rs_local_contributors.hpp>
#include <ogi_phylo/rs_local_optimal_pool.hpp>

namespace ogi_phylo {
enum class rs_local_rich_sweep_stop : uint8_t {
  none,one_away_optimal,sweep_limit,candidate_limit,work_limit,cancelled,invalid
};
struct rs_local_rich_sweep_limits {
  rs_context_limits kernel{.tile_classes=64};
  // With optimal_pools=false, each pool is the first original local selectors,
  // including identity0. pool_per_port controls only this legacy mode.
  // A truncated pool defines a smaller explicit neighborhood, not full grammar.
  // Newly reached optional children start at identity; inactive children have
  // no latent choice in the current coherent word. Candidate count includes
  // the numerical identity once, independently of fresh whole verification.
  uint64_t pool_per_port{16},max_sweeps{16},max_candidates{100000};
  // Opt-in complete subtree displays built by full weighted inside scoring.
  // A capped enumeration retains best-in-prefix displays; metrics.pools.all_ports_optimal
  // distinguishes exhaustive finite-grammar inside optima. Diversity retention
  // is a separate cap. Envelopes bound only the retained-pool domain and are
  // never used as a coherent family objective or a full-grammar bound.
  bool optimal_pools{};
  // In this mode max_candidates covers pool-build plus coherent-tuple
  // complete objectives; pool.max_displays is an additional finite ceiling.
  rs_local_optimal_pool_limits pool{};
};
struct rs_local_rich_sweep_metrics {
  rs_local_domain_metrics domain{};
  rs_local_query_metrics adoption{};
  rs_score_metrics seed{};
  rs_conditional_compact_metrics compact{};
  rs_local_optimal_pool_metrics pools{};
  // one_away_optimal certifies no improving single reached-port substitution
  // from this frozen input's retained pools. In optimal_pool_mode a member
  // replaces the full reached subtree. The incumbent need not belong to its
  // inside-optimal pools; no pool-envelope <= incumbent assertion follows.
  // Adoption may reorder the language; newly enumerated current pools have
  // no automatic certificate. This is never global tuple optimality.
  uint64_t input_generation{},input_revision{},pool_per_port{};
  uint64_t work{},prepare_work{},selection_work{},score_work{},verification_work{},adoption_work{},control_work{},copy_bytes{};
  // Monotonic call-local phase observations, including failed prefixes.
  // Adoption contains its nested whole gates; do not add those a second time.
  uint64_t prepare_ns{},selection_ns{},score_ns{},verification_ns{},adoption_ns{};
  uint64_t ports{},pool_choices{},pool_truncated_ports{},sweeps_attempted{},sweeps_completed{},port_visits{};
  // Improvements are verified substitutions in this invocation's private
  // word. Only adopted/domain.score report publication to the live family.
  uint64_t candidates_scored{},strict_candidates{},strict_verified{},improvements{};
  uint64_t classes{},sites{},logical_leaves{},before_total{},before_ua{},score{},ua{};
  rs_local_rich_sweep_stop stop{rs_local_rich_sweep_stop::none};
  // Exact reification/adoption can refuse a representation or finite cap;
  // failed transactions retain the old carrier and accumulated language.
  bool attempted{},prepared{},completed{},one_away_optimal{},adopted{},retained{},cancelled{},stale{},pools_truncated{},adoption_unsupported{};
  // Completion in this mode is no improving retained-pool replacement around
  // the incumbent; it does not certify the full enriched grammar.
  bool optimal_pool_mode{};
};
} // namespace ogi_phylo
