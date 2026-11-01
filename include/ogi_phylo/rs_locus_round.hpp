#pragma once

#include <ogi_phylo/rs_context.hpp>

namespace ogi_phylo {
// One sampled nonidentity move within one of a pinned proper anchor's two
// ordered child clades. Counts describe this restricted proposal domain,
// never a complete SPR sweep or a whole-grammar optimum.
struct rs_locus_proposal_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t anchor_cut{},slot_roots[2]{},eligible_moves[2]{};
  uint64_t selected_slot{__UINT64_MAX__},selected_ordinal{__UINT64_MAX__};
  uint64_t selected_cut{__UINT64_MAX__},selected_target{__UINT64_MAX__};
  uint64_t classes{},sites{},logical_leaves{};
  uint64_t work{},prepare_work{},draw_work{},emit_work{},score_work{};
  uint64_t initial_rng_state{},final_rng_state{},rng_draws{};
  uint64_t materialized_nodes{},materialized_clade_members{},topology_copy_bytes{};
  uint64_t score{},ua_score{};
  rs_score_metrics verification{};
  bool prepared{},completed{},no_eligible{},verified{},cancelled{};
};
} // namespace ogi_phylo
