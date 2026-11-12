#pragma once
#include <ogi_phylo/rs_local_contributors.hpp>

namespace ogi_phylo {
enum class rs_local_refinement_outcome : uint8_t {unavailable,complete,retained_incomplete};
enum class rs_local_refinement_stop : uint8_t {
  none,nni_plateau,spr_plateau,no_eligible,neighborhood_limit,spr_limit,trial_limit,work_limit,key_limit,cancelled,invalid
};
enum class rs_local_refinement_seed_kind : uint8_t {current,root_selector,complete_word,last,independent,perturbed,prepared_terminal};
struct rs_local_refinement_seed {
  rs_local_refinement_seed_kind kind{rs_local_refinement_seed_kind::current};
  uint64_t root_selector{};
  const rs_conditional_chart_choice* word{};size_t word_count{};
  uint64_t generator_seed{},generator_depth{};
};
struct rs_local_refinement_limits {
  rs_context_limits kernel{.tile_classes=64};
  uint64_t max_neighborhoods{64},max_spr_escapes{3},max_trials{12672320},retain{2};
};
struct rs_local_fork_request {uint64_t added_work{},inherited_actual_trials{},extra_work{};};
struct rs_local_fork_record {
  uint64_t parent_archive_bytes{},parent_archive_checksum64{},parent_work_limit{},parent_work_spent{},parent_persistence_limit{},parent_persistence_spent{};
  uint64_t parent_revision{},parent_rng{},parent_loci{},parent_entries{},extra_parent_work{},added_work{},import_work{},parent_actual_trials{};
};
// Durable aggregate + LAST only. Choice coordinates are historical unless
// freshly rebound by refine_part against the current owner and exact key.
struct rs_local_refinement_record {
  uint64_t ordinal{},input_revision{},result_revision{},part{},before_work{},after_work{},work{};
  uint64_t before_total{},before_ua{},seed_total{},seed_ua{},endpoint_total{},endpoint_ua{},after_total{},after_ua{};
  uint64_t nni_attempted{},nni_completed{},spr_attempted{},spr_completed{},candidates_scored{},accepted_nni{},accepted_spr{},selected_endpoints{};
  // Prepared first-improving-cut scans finish a cut, not a whole neighborhood.
  uint64_t spr_improving_prefixes{};
  uint64_t new_contexts{},retired_ports{},retired_contexts{};
  rs_local_refinement_stop stop{rs_local_refinement_stop::none};
  rs_local_refinement_outcome outcome{rs_local_refinement_outcome::unavailable};
  errc error_code{errc::none};rs_local_refinement_seed_kind seed_kind{rs_local_refinement_seed_kind::current};
  uint64_t seed_identity{};
  bool finished{},adopted{},cancelled{},nni_plateau{},spr_plateau{},seed_ready{},prefix_ready{},prefix_completed{};
  uint64_t member_count{},choice_count{},endpoint_choice_count{},seed_key_words{},endpoint_key_words{};
  uint64_t generator_seed{},generator_next_rng{},generator_depth{},generator_draws{},generator_edits{};
  uint64_t constructions{},duplicate_starts{},seed_evaluations{},required_groups{};
  bool structural_retention{};
};
struct rs_local_refinement_summary {
  uint64_t attempts{},finished{},failures{},adoptions{},work{},nni_attempted{},nni_completed{},spr_attempted{},spr_completed{};
  uint64_t candidates_scored{},accepted_steps{},new_contexts{},retired_ports{},retired_contexts{};
  uint64_t generator_attempts{},constructions{},duplicate_starts{},generator_draws{},generator_edits{},seed_evaluations{};
  rs_local_refinement_record last{};
};
struct rs_local_refinement_metrics {
  rs_local_domain_metrics domain{};rs_local_refinement_summary summary{};
  rs_context_metrics context{};rs_local_spr_preparation_metrics preparation{};
  rs_score_metrics source{},winner{},round{},final{};
  uint64_t work{},copy_bytes{},preparation_work{},search_work{},staging_work{},verification_work{},control_work{};
  uint64_t node_class_cells{},edge_class_cells{},active_classes{},invariant_classes{},tiles{};
  bool attempted{},finished{},adopted{},retained{},published{},cancelled{},stale{};
};
struct rs_local_fork_metrics {
  rs_local_domain_persistence_metrics persistence{};rs_local_fork_record lineage{};
  uint64_t inherited_actual_trials{};bool published{};
};
} // namespace ogi_phylo
