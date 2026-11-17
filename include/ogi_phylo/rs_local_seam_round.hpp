#pragma once
#include <ogi_phylo/rs_local_contributors.hpp>
#include <ogi_phylo/rs_local_scaffold_spr.hpp>

namespace ogi_phylo {
enum class rs_local_seam_round_stop : uint8_t {
  none,placement_terminal,neighborhood_limit,candidate_limit,work_limit,cancelled,invalid
};
struct rs_local_seam_round_limits {
  rs_scaffold_spr_limits search{};
  bool rooted_spr{true};
};
struct rs_local_seam_round_metrics {
  rs_local_domain_metrics domain{};
  rs_scaffold_nni_metrics scaffold{};rs_scaffold_spr_counters spr{};
  rs_score_metrics seed{},winner{},round{},final{};
  uint64_t input_generation{},input_revision{},work{},preparation_work{},search_work{};
  uint64_t staging_work{},verification_work{},control_work{},copy_bytes{};
  uint64_t new_contexts{},retired_ports{},retired_contexts{},before_total{},before_ua{};
  uint64_t envelope{},envelope_leaves{},outside_leaves{};
  rs_local_seam_round_stop stop{rs_local_seam_round_stop::none};
  // placement_terminal is scoped to this fixed complete atom cover on the
  // freshly verified resulting carrier. It is no global topology optimum.
  bool attempted{},completed{},placement_terminal{},adopted{},published{},retained{},cancelled{},stale{},rooted_spr{},whole_envelope{};
};
} // namespace ogi_phylo
