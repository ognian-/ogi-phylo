#pragma once
#include <ogi_phylo/rs_local_part_round.hpp>

namespace ogi_phylo {
enum class rs_local_repartition_stop : uint8_t {
  none,complete,no_candidate,enrichment_limit,quantum_limit,work_limit,trial_limit,
  resource_limit,cancelled,unsupported,invalid
};
struct rs_local_repartition_limits {
  rs_context_limits kernel{.tile_classes=64};
  rs_local_prepared_limits enrichment{};
  // One diagnostic round at one explicitly named current PLAN port. The
  // child threshold is a caller policy, never a lower bound/pruning rule.
  uint64_t minimum_child_residual{1},max_enrichment_rounds{16};
  uint64_t starts{2},perturbation_depth{2},max_quanta{64},spr_cuts{64};
  // One operation-local objective allowance shared by both children and all
  // chains, including seed and failed-prefix evaluations. Zero preserves the
  // held global J policy. An exhausted positive quota withdraws publication;
  // it never becomes a zero-valued legacy prepared-advance allowance.
  uint64_t max_trials{};
};
struct rs_local_repartition_child {
  uint64_t port{__UINT64_MAX__},epoch_key{__UINT64_MAX__},cut{},members{};
  uint64_t rounds{},completed_chains{},added_contexts{},work{},candidates_scored{},seed_evaluations{};
  uint64_t terminating_attempt{},terminating_input_revision{},terminating_result_revision{};
  rs_local_prepared_metrics last{};
  bool enriched{},zero_addition{};
};
struct rs_local_repartition_metrics {
  rs_local_domain_metrics domain{};
  // Only part[0] is populated; its port is the actual requested PLAN ordinal.
  rs_local_split_metrics diagnostic{};
  rs_score_metrics source{},final{};
  uint64_t input_generation{},input_revision{},result_revision{},parent{},parent_cut{};
  uint64_t before_ports{},after_ports{},before_contexts{},after_contexts{};
  uint64_t before_total{},before_ua{},score{},ua{},before_rng{},after_rng{};
  uint64_t work{},diagnostic_work{},staging_work{},compile_work{},enrichment_work{},verification_work{},control_work{},copy_bytes{};
  uint64_t actual_trials{},old_partitions_preserved{},old_contexts_preserved{};
  rs_local_repartition_child child[2]{};
  rs_local_repartition_stop stop{rs_local_repartition_stop::none};
  // This refines exact clades of the CURRENT fixed binary carrier. It does
  // not reconstruct a polytomic-original size-band carve. Parent alternatives
  // remain intact; a new identity partition reaches both fresh optional child
  // grammars. No response rows are retained across the split. Publication
  // requires a completed zero-addition chain for EACH child; this certifies
  // only the recorded structural chain, not terminal rows/global convergence.
  // On failed private construction, live language/carrier/history keys stay
  // unchanged; actual W and J remain paid and last child records are call-local.
  bool attempted{},completed{},published{},retained{},cancelled{},stale{},current_carrier_split{true};
  // Construction completion grants no row/bracket authority. The controller
  // recomputes its all-m composite over result_revision before trusting it.
  bool rows_require_recomputation{true},bracket_available{};
};
} // namespace ogi_phylo
