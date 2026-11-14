#pragma once
#include <ogi_phylo/rs_local_contributors.hpp>

namespace ogi_phylo {
enum class rs_local_rich_sweep_stop : uint8_t {
  none,one_away_optimal,sweep_limit,candidate_limit,work_limit,cancelled,invalid
};
struct rs_local_rich_sweep_limits {
  rs_context_limits kernel{.tile_classes=64};
  // Each pool is the first original local selectors, including identity0.
  // A truncated pool defines a smaller explicit neighborhood, not full grammar.
  // Newly reached optional children start at identity; inactive children have
  // no latent choice in the current coherent word. Candidate count includes
  // the numerical identity once, independently of fresh whole verification.
  uint64_t pool_per_port{16},max_sweeps{16},max_candidates{100000};
};
struct rs_local_rich_sweep_metrics {
  rs_local_domain_metrics domain{};
  rs_local_query_metrics adoption{};
  rs_score_metrics seed{};
  rs_conditional_compact_metrics compact{};
  // one_away_optimal certifies only the original local-selector-prefix pools
  // of this frozen input. Adoption may rebase/reorder the resulting language;
  // no certificate for its newly ordered current pools follows automatically.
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
  // Adoption that would lose an old optional definition/context is explicitly
  // unsupported; its transaction leaves the old carrier/language unchanged.
  bool attempted{},prepared{},completed{},one_away_optimal{},adopted{},retained{},cancelled{},stale{},pools_truncated{},adoption_unsupported{};
};
} // namespace ogi_phylo
