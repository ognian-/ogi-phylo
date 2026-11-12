#pragma once
#include <ogi_phylo/rs_local_refinement.hpp>

namespace ogi_phylo {
// A declared start is always constructed from the same pinned current part.
// Only current, independent and perturbed are admitted by this interface.
struct rs_local_prepared_start {
  rs_local_refinement_seed_kind kind{rs_local_refinement_seed_kind::current};
  uint64_t generator_seed{},generator_depth{};
};
struct rs_local_prepared_limits {
  rs_context_limits kernel{.tile_classes=64};
  uint64_t max_neighborhoods{512},max_spr_escapes{128},retain{16};
};
struct rs_local_prepared_record {
  // PART names the original epoch's owned exact member key. UINT64_MAX is
  // an unresolved early failure before any start was constructed.
  uint64_t ordinal{},input_revision{},result_revision{},part{},before_work{},after_work{},work{};
  uint64_t before_total{},before_ua{},after_total{},after_ua{};
  uint64_t starts{},starts_started{},starts_completed{},candidates_scored{},seed_evaluations{},accepted_nni{},accepted_spr{},retained{};
  uint64_t new_contexts{},retired_ports{},retired_contexts{};
  uint64_t max_neighborhoods{},max_spr_escapes{},retain_limit{};
  rs_local_prepared_start declared[8]{};
  bool published{},adopted{},cancelled{},discarded{};
  errc error_code{errc::none};
};
// Completed session boundaries only. Prepared numerical planes and unfinished
// neighborhoods are process-local and are never claimed as archive resumptions.
struct rs_local_prepared_summary {
  uint64_t attempts{},finished{},failures{},discards{},adoptions{},work{};
  uint64_t candidates_scored{},seed_evaluations{},starts_started{},starts_completed{},accepted_nni{},accepted_spr{},retained{};
  rs_local_prepared_record last{};
};
struct rs_local_prepared_metrics {
  rs_local_domain_metrics domain{};rs_local_prepared_summary summary{};
  rs_context_metrics context{};rs_local_spr_preparation_metrics preparation{};
  rs_score_metrics source{},winner{},round{},final{};
  rs_local_refinement_record start[8]{};
  // Session-total actual counters since begin, including earlier quanta.
  uint64_t work{},preparation_work{},search_work{},staging_work{},verification_work{},control_work{},copy_bytes{};
  uint64_t starts{},starts_started{},starts_completed{},active_start{},candidates_scored{},seed_evaluations{},accepted_nni{},accepted_spr{},retained{};
  uint64_t node_class_cells{},edge_class_cells{},active_classes{},invariant_classes{},tiles{};
  bool open{},attempted{},completed{},published{},adopted{},cancelled{},stale{},next_spr{};
};
} // namespace ogi_phylo
