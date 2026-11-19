#pragma once
#include <ogi_phylo/rs_local_part_round.hpp>
#include <ogi_phylo/rs_local_induced_optimize.hpp>

namespace ogi_phylo {
// Independent from FULL_LINE's part-search language policy. Old session
// payloads through4 retain CURRENT_TREE even when part search is induced-rich.
enum class rs_local_repartition_family : uint8_t {current_tree,rich_children};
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
  rs_local_repartition_family family{rs_local_repartition_family::rich_children};
  // Per-call construction/search ceilings, shared under the operation's
  // TOTAL kernel WORK and J allowance; neither child receives a refill.
  rs_local_induced_optimize_limits rich_child{.kernel={.work={600000000000ULL},.tile_classes=64}};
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
  rs_local_repartition_family family{rs_local_repartition_family::current_tree};
  // Only part[0] is populated; its port is the actual requested PLAN ordinal.
  rs_local_split_metrics diagnostic{};
  rs_score_metrics source{},final{};
  uint64_t input_generation{},input_revision{},result_revision{},parent{},parent_cut{};
  uint64_t before_ports{},after_ports{},before_contexts{},after_contexts{};
  uint64_t before_total{},before_ua{},score{},ua{},before_rng{},after_rng{};
  uint64_t work{},diagnostic_work{},staging_work{},compile_work{},enrichment_work{},verification_work{},control_work{},copy_bytes{};
  uint64_t actual_trials{},old_partitions_preserved{},old_contexts_preserved{};
  // Rich-child counters are separate from PLAN ports/partitions/contexts.
  // Each completed restriction is exact R_S(L_input_revision); combining the
  // two independently selectable children declares a new product family.
  rs_induced_metrics child_restriction[2]{};
  uint64_t child_import_nodes[2]{},child_import_edges[2]{},child_import_copy_bytes[2]{},child_import_work[2]{};
  uint64_t rich_child_work{},rich_child_objectives{};
  bool child_import_completed[2]{},child_import_cancelled[2]{};
  rs_local_repartition_child child[2]{};
  rs_local_repartition_stop stop{rs_local_repartition_stop::none};
  // Split geometry refines exact clades of the CURRENT fixed binary carrier. It does
  // not reconstruct a polytomic-original size-band carve. Parent alternatives
  // remain intact; a new identity partition reaches both fresh optional child
  // grammars. No response rows are retained across the split. Publication
  // requires a completed zero-addition chain for EACH child; this certifies
  // only the recorded structural chain, not terminal rows/global convergence.
  // On failed private construction, live language/carrier/history keys stay
  // unchanged; actual W and J remain paid and last child records are call-local.
  // RICH_CHILDREN preserves correlations inside each exact induced child.
  // Its new independent product can enlarge the old language; it does not
  // reconstruct old cross-child correlations. All old alternatives survive.
  bool attempted{},completed{},published{},retained{},cancelled{},stale{},current_carrier_split{true};
  // Construction completion grants no row/bracket authority. The controller
  // recomputes its all-m composite over result_revision before trusting it.
  bool rows_require_recomputation{true},bracket_available{};
};
} // namespace ogi_phylo
