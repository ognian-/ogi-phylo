#pragma once
#include <ogi_phylo/rs_local_part_round.hpp>
#include <ogi_phylo/rs_local_repartition.hpp>
#include <ogi_phylo/rs_local_seam_round.hpp>
#include <ogi_phylo/rs_local_ordinary_enrichment.hpp>

namespace ogi_phylo {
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
  rs_local_repartition_limits repartition{.kernel={.work={600000000000ULL},.tile_classes=64},
    .enrichment={.kernel={.work={600000000000ULL},.tile_classes=64}}};
  rs_local_seam_round_limits seam{.search={.kernel={.work={600000000000ULL},.tile_classes=64}}};
  rs_local_rich_sweep_limits tuples{.kernel={.work={600000000000ULL},.tile_classes=64},.optimal_pools=true};
  rs_chart_session_limits family{.family={.kernel={.work={600000000000ULL},.tile_classes=64}}};
  uint64_t max_trials{1000000},starts{2},perturbation_depth{2};
  uint64_t max_enrichment_passes{16},max_part_rounds{4},max_quanta{64},spr_cuts{64},seed{2718};
  bool repartition_enabled{true},seams_enabled{true},joint_search{};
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
} // namespace ogi_phylo
