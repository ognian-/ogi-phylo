#pragma once
#include <ogi_phylo/rs_local_refinement.hpp>

namespace ogi_phylo {
enum class rs_local_prepared_spr_policy : uint8_t {best_complete,first_improving_cut};
// Starts bind one pinned current part. Current/independent/perturbed use its
// immutable basis; continued-large also admits an exact saved terminal key.
struct rs_local_prepared_start {
  rs_local_refinement_seed_kind kind{rs_local_refinement_seed_kind::current};
  uint64_t generator_seed{},generator_depth{};
  uint64_t terminal_attempt{},terminal_index{};
};
struct rs_local_prepared_limits {
  rs_context_limits kernel{.tile_classes=64};
  uint64_t max_neighborhoods{512},max_spr_escapes{128},retain{16};
  rs_local_prepared_spr_policy spr_policy{rs_local_prepared_spr_policy::best_complete};
};
// Per-call soft boundaries only. Zero spr_cuts keeps the legacy unlimited-cut
// behavior; positive values1..100000 yield after complete all-pattern cuts.
// None of these fields replenishes captured session WORK, owner WORK or trials.
struct rs_local_prepared_quantum {
  uint64_t neighborhoods{1},spr_cuts{};
  // Optional complete-objective quota for this advance. Zero preserves the
  // global remaining-J behavior; callers with no fair share must not advance.
  // Exhausting a positive quota retains a finite prefix, never a plateau.
  uint64_t trials{};
};
struct rs_local_prepared_record {
  // PART names the original epoch's owned exact member key. UINT64_MAX is
  // an unresolved early failure before any start was constructed.
  uint64_t ordinal{},input_revision{},result_revision{},part{},before_work{},after_work{},work{};
  uint64_t before_total{},before_ua{},after_total{},after_ua{};
  uint64_t starts{},starts_started{},starts_completed{},candidates_scored{},seed_evaluations{},accepted_nni{},accepted_spr{},retained{};
  uint64_t new_contexts{},retired_ports{},retired_contexts{};
  uint64_t max_neighborhoods{},max_spr_escapes{},retain_limit{};
  uint64_t spr_improving_prefixes{};
  rs_local_prepared_spr_policy spr_policy{rs_local_prepared_spr_policy::best_complete};
  rs_local_prepared_start declared[8]{};
  bool published{},adopted{},cancelled{},discarded{};
  errc error_code{errc::none};
};
// Completed session boundaries only. Prepared numerical planes and unfinished
// neighborhoods are process-local and are never claimed as archive resumptions.
struct rs_local_prepared_summary {
  uint64_t attempts{},finished{},failures{},discards{},adoptions{},work{};
  uint64_t candidates_scored{},seed_evaluations{},starts_started{},starts_completed{},accepted_nni{},accepted_spr{},retained{};
  uint64_t spr_improving_prefixes{};
  rs_local_prepared_record last{};
};
// Historical local structure/provenance only. Restart binds current context
// and evaluates a new full objective; these numbers grant no score authority.
struct rs_local_prepared_terminal {
  uint64_t declaration{},seed_identity{},generator_seed{},generator_depth{},generator_next_rng{},generator_draws{},generator_edits{};
  uint64_t members{},key_words{},total{},ua{};
  rs_local_refinement_seed_kind seed_kind{rs_local_refinement_seed_kind::current};
  rs_local_refinement_stop stop{rs_local_refinement_stop::none};
};
// Live session diagnostics, never additional trial/WORK charges or restored
// historical breakdowns. Provider peak spans its external budget lifetime.
struct rs_local_prepared_spr_metrics {
  rs_local_spr_batch_metrics batch{};
  uint64_t work{},candidates_scored{},cuts_completed{},tiles{},frozen_cells{},patched_cells{},reused_rows{};
  uint64_t scratch_entry_bytes{},scratch_return_bytes{},scratch_peak_bytes{};
  // Current/last SPR ordinal within its start, next stable-order index and
  // completed cuts there. advances counts observed SPR coordinator invocations
  // across the session. pending/yielded mark a resumable complete-cut return.
  // These are process-local, never numerical archive continuation.
  // next_cut is UINT64_MAX without a retained cursor. On hard failure, cursor
  // coordinates describe the last published boundary; cuts_completed still
  // includes every actually completed cut in the failed numerical prefix.
  uint64_t neighborhood{},next_cut{},neighborhood_cuts{},advances{};
  bool attempted{},pending{},yielded{};
};
struct rs_local_prepared_metrics {
  rs_local_domain_metrics domain{};rs_local_prepared_summary summary{};
  rs_context_metrics context{};rs_local_spr_preparation_metrics preparation{};
  rs_score_metrics source{},winner{},round{},final{};
  rs_local_refinement_record start[8]{};
  // Session-total actual counters since begin, including earlier quanta.
  uint64_t work{},preparation_work{},search_work{},staging_work{},verification_work{},control_work{},copy_bytes{};
  // RETAINED counts complete exact endpoints eligible for publication. Zero is
  // normal before a seed completes, after a pre-seed cap, or when every declared
  // start completes as an exact duplicate without numerical evaluation. Such a
  // duplicate-only completion has completed=true and per-start duplicate_starts,
  // with no seed_ready/prefix_ready or objective trials. Publish requires a
  // positive retained count; discard closes a no-endpoint paid prefix.
  uint64_t starts{},starts_started{},starts_completed{},active_start{},candidates_scored{},seed_evaluations{},accepted_nni{},accepted_spr{},retained{};
  uint64_t node_class_cells{},edge_class_cells{},active_classes{},invariant_classes{},tiles{};
  uint64_t spr_improving_prefixes{},terminal_attempt{},terminal_part{},terminal_count{};
  rs_local_prepared_terminal terminal[8]{};
  rs_local_prepared_spr_metrics spr{};
  bool open{},attempted{},completed{},published{},adopted{},cancelled{},stale{},next_spr{};
};
} // namespace ogi_phylo
