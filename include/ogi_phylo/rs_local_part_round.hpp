#pragma once
#include <ogi_phylo/rs_local_prepared_refinement.hpp>
#include <ogi_phylo/rs_local_rich_sweep.hpp>

namespace ogi_phylo {
inline constexpr uint64_t rs_local_part_round_capacity=16;
enum class rs_local_part_round_stop : uint8_t {
  none,complete,part_limit,quantum_limit,trial_limit,work_limit,cancelled,unsupported,invalid,
  neighborhood_limit,spr_limit,key_limit,closure_limit,resource_limit
};
struct rs_local_split_record {
  uint64_t port{},cut{},members{},inside{},floor{},residual{};
  uint64_t child_cut[2]{__UINT64_MAX__,__UINT64_MAX__},child_members[2]{};
  uint64_t child_inside[2]{},child_floor[2]{},child_residual[2]{};
  bool reached{},completed{};
};
struct rs_local_split_metrics {
  rs_local_domain_metrics domain{};
  uint64_t input_generation{},input_revision{},ports{},parts_completed{};
  uint64_t work{},preparation_work{},diagnostic_work{},copy_bytes{};
  uint64_t selected_cuts{},rows{},tiles{},node_class_cells{},edge_class_cells{};
  rs_local_split_record part[rs_local_part_round_capacity]{};
  bool attempted{},completed{},part_limited{},cancelled{},stale{};
};
struct rs_local_part_round_limits {
  rs_context_limits kernel{.tile_classes=64};
  // These are operation-local finite prefixes, not new owner allowances.
  uint64_t max_parts{rs_local_part_round_capacity},starts{2},perturbation_depth{2};
  uint64_t max_quanta{64},spr_cuts{64},pool_per_port{8};
  rs_local_prepared_limits part{};
  rs_local_rich_sweep_limits sweep{};
};
struct rs_local_part_round_record {
  uint64_t input_port{},current_port{},members{},input_revision{},result_revision{};
  uint64_t prepared_attempt{};
  uint64_t work{},candidates_scored{},seed_evaluations{},quanta{},cuts_completed{};
  uint64_t starts_started{},starts_completed{},duplicate_starts{},generator_draws{},generator_edits{};
  uint64_t accepted_nni{},accepted_spr{},retained{},new_contexts{};
  uint64_t before_total{},after_total{},before_ua{},after_ua{},first_perturbed_seed{};
  rs_local_refinement_stop stop{rs_local_refinement_stop::none};
  // Exact actual per-start provenance, including paid duplicate/failed starts.
  // Unreached declarations stay empty. These are measurements, not score pins.
  rs_local_refinement_record start[8]{};
  // A retired OPTIONAL input definition is discharged without execution:
  // current_port==UINT64_MAX, completed/reached remain false, starts/cuts/
  // objectives stay zero and stop is no_eligible.
  bool reached{},completed{},published{},adopted{},cancelled{},quantum_limited{},retired{};
};
struct rs_local_part_round_metrics {
  rs_local_domain_metrics domain{};rs_local_split_metrics split{};
  rs_local_rich_sweep_metrics closure{};rs_local_prepared_metrics last{};
  uint64_t input_generation{},input_revision{},ports{},parts_attempted{},parts_published{},parts_completed{},parts_retired{};
  uint64_t work{},preparation_work{},diagnostic_work{},part_work{},closure_work{},control_work{},copy_bytes{};
  uint64_t context_builds{},context_rebuilds{},candidates_scored{},seed_evaluations{},quanta{},cuts_completed{};
  uint64_t starts_started{},starts_completed{},duplicate_starts{},accepted_nni{},accepted_spr{},new_contexts{},adoptions{};
  // The existing durable prepared-attempt ordinal scopes explicit generator
  // seeds. Sampler RNG is not silently advanced or replaced by this operation.
  uint64_t sampler_rng{},prepared_attempt_before{},prepared_attempt_after{};
  rs_local_part_round_record part[rs_local_part_round_capacity]{};
  rs_local_part_round_stop stop{rs_local_part_round_stop::none};
  // Completion covers this fixed proper-PLAN visit schedule, including
  // explicit retired OPTIONAL entries (parts_retired, not parts_completed).
  // Each local result uses its recorded input revision; a later adoption can
  // change earlier context. The grammar-only whole envelope is not a visit.
  // Closure certifies its own frozen input-prefix pools, not newly rebased
  // current pools. Neither flag certifies a global or final-carrier plateau.
  bool attempted{},completed{},retained{},cancelled{},stale{},part_limited{};
};
} // namespace ogi_phylo
