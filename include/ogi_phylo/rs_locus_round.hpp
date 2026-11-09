#pragma once

#include <ogi_phylo/rs_context.hpp>

namespace ogi_phylo {
// Uniform selection among proper fixed internal clades in a logical-name band.
// Legacy child mode requires both children to have at least three names; whole
// mode admits each complete binary clade with at least three names. Source form
// IDs and selected ordinals belong to this immutable invocation. This observes
// bounded metadata; later construction binds the selected exact members.
struct rs_locus_selection_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t min_leaves{},max_leaves{},classes{},sites{},logical_leaves{},eligible_loci{};
  uint64_t raw_eligible_loci{},metadata_excluded_loci{},admitted_slots{},metadata_excluded_slots{};
  // Child ceilings/slot counts apply only to legacy child mode. Whole mode
  // keeps those at their default values and publishes its own anchor ceilings.
  uint64_t max_child_leaves{__UINT64_MAX__},max_child_nodes{__UINT64_MAX__};
  uint64_t max_whole_leaves{__UINT64_MAX__},max_whole_nodes{__UINT64_MAX__};
  uint64_t remaining_loci{},excluded_used_loci{};
  uint64_t selected_ordinal{__UINT64_MAX__},selected_cut{__UINT64_MAX__};
  uint64_t part_leaves{},child_leaves[2]{};
  uint64_t initial_rng_state{},final_rng_state{},rng_draws{};
  uint64_t work{},scan_work{},draw_work{},select_work{};
  bool prepared{},completed{},no_eligible{},selected{},cancelled{};
  bool whole_locus{};
};
struct rs_locus_selection_index_metrics {
  rs_status status{rs_status::unavailable};
  // Copies include pin metadata, row writes and actual row-buffer relocation.
  uint64_t nodes{},eligible_loci{},work{},copy_bytes{};
  uint64_t raw_eligible_loci{},metadata_excluded_loci{},admitted_slots{},metadata_excluded_slots{};
  uint64_t max_whole_leaves{__UINT64_MAX__},max_whole_nodes{__UINT64_MAX__};
  uint64_t remaining_loci{},excluded_used_loci{};
  bool pinned{},completed{},cancelled{};
  bool whole_locus{};
};
// Call-borrowed exact logical-member ranks, strictly increasing and nonempty.
// The caller owns the history and binds ranks to the compatible observation
// name domain across carrier revisions. Neither selector nor index retains it.
struct rs_locus_member_view {const uint64_t* members{};size_t count{};};
// Complete ordered locus metadata for one immutable carrier and band. The
// constructor allocates nothing; initialization is attempted once. A second
// initialize fails without disturbing a completed index, while failed partial
// initialization stays unavailable. Query and source budgets outlive this owner.
// No score or whole-witness authority is retained.
class rs_locus_selection_index {
  struct state;state* data_{};memory_budget* memory_{};bool attempted_{};
  bool initialize_selected(const rs_fold&,uint64_t,uint64_t,uint64_t,uint64_t,bool,bool,
      rs_context_limits,rs_locus_selection_index_metrics&,error&) noexcept;
 public:
  explicit rs_locus_selection_index(memory_budget& query) noexcept:memory_{&query}{}
  ~rs_locus_selection_index();
  rs_locus_selection_index(const rs_locus_selection_index&)=delete;
  rs_locus_selection_index& operator=(const rs_locus_selection_index&)=delete;
  bool initialize(const rs_fold&,uint64_t min_leaves,uint64_t max_leaves,
      rs_context_limits,rs_locus_selection_index_metrics&,error&) noexcept;
  // Additive trajectory mode: canonical ordered-tree postorder, with complete
  // metadata admission for at least one child. Existing source-ID mode is held.
  bool initialize_canonical(const rs_fold&,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t max_child_leaves,uint64_t max_child_nodes,rs_context_limits,
      rs_locus_selection_index_metrics&,error&) noexcept;
  // Canonical postorder of proper fixed whole clades with at least three
  // leaves, including unbalanced 1+N children. Bounds describe the entire
  // selected anchor, never one of its children. Existing modes are unchanged.
  bool initialize_whole(const rs_fold&,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t max_whole_leaves,uint64_t max_whole_nodes,rs_context_limits,
      rs_locus_selection_index_metrics&,error&) noexcept;
  // Each call checks its own class/work/cancellation limits. Preparation must
  // complete before drawing; later failure may retain attempted RNG progress,
  // exactly as the standalone scanned selector does.
  bool select(uint64_t& rng_state,rs_context_limits,rs_locus_selection_metrics&,error&) const noexcept;
  // Whole-index only: validate the complete borrowed history before drawing,
  // exclude exact full member-set matches, then draw uniformly from remaining
  // rows. selected_ordinal is the absolute canonical index row, not the rank
  // among remaining rows. A failure publishes no selection; attempted RNG is
  // retained as in select(). No index mutation or history allocation occurs.
  bool select_unseen(uint64_t& rng_state,const rs_locus_member_view*,size_t,
      rs_context_limits,rs_locus_selection_metrics&,error&) const noexcept;
  // Uniform admitted anchor, then uniform admitted ordered child. All draws and
  // work are included in the same metrics; this is not uniform over all pairs.
  bool select_pair(uint64_t& rng_state,uint64_t& slot,rs_context_limits,
      rs_locus_selection_metrics&,error&) const noexcept;
};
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
  bool prepared{},completed{},no_eligible{},verified{},cancelled{},materialized{};
};
struct rs_locus_protection_metrics {
  rs_status status{rs_status::unavailable};
  uint64_t nodes{},protected_requested{},protected_unique{};
  uint64_t work{},topology_work{},validation_work{},euler_work{},source_copy_bytes{};
  bool pinned{},completed{},cancelled{};
};
// Call-local structural index only. Its exact immutable source is pinned;
// query/source backing budgets outlive this owner. Initialization is attempted
// once and a failed partial index stays unavailable until destruction.
class rs_locus_protection {
  struct state;state* data_{};memory_budget* memory_{};bool attempted_{};
  friend class rs_fold;
 public:
  explicit rs_locus_protection(memory_budget& query) noexcept:memory_{&query}{}
  ~rs_locus_protection();
  rs_locus_protection(const rs_locus_protection&)=delete;
  rs_locus_protection& operator=(const rs_locus_protection&)=delete;
  bool initialize(const rs_fold&,const uint64_t* current_cuts,size_t count,
      rs_context_limits,rs_locus_protection_metrics&,error&) noexcept;
};
// proposal retains UNRESTRICTED legal counts and the selected raw ordinal.
// The new ordinal is uniform within the selected preserving child domain.
// work==proposal.work; count/select/filter work are subsets, not extra phases.
// Full counts are required before either empty result or any RNG draw.
struct rs_locus_preserving_metrics {
  rs_locus_proposal_metrics proposal{};
  rs_status status{rs_status::unavailable};
  uint64_t preserving_moves[2]{},selected_preserving_ordinal{__UINT64_MAX__};
  uint64_t work{},count_work{},select_work{},filter_work{},source_copy_bytes{},tested_pairs{},accepted_pairs{};
  bool raw_counts_completed{},counts_completed{},raw_empty{},no_preserving_pair{},completed{};
};
} // namespace ogi_phylo
