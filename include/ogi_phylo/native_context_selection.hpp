#pragma once
#include <ogi_phylo/native_chart_part.hpp>
#include <ogi_phylo/native_context_witness.hpp>

namespace ogi_phylo {
enum class native_context_selection_origin : uint8_t {coverage,exploration,semantic,parent_context};
enum class native_context_selection_rejection : uint8_t {none,unmatched,duplicate,overlap,part_cap,matching_cap};
// One optional loan for this exact immutable Source graph. ROOTS reorder the
// ordinary captured prefix. PARENTS request checked coupled parent contexts;
// they can bypass the ordinary child band under a separate finite leaf cap,
// always narrowed by captured extraction/context hard caps. No carrier IDs,
// benefit, score or membership are trusted. Inputs live through selection;
// empty root/parent requests need no graph borrow.
struct native_context_selection_preferences {
 const graph* source{};
 uint64_t roots[native_chart_part_capacity]{},count{},exploration_slots{};
 native_chart_part_parent_request parents[native_chart_part_parent_capacity]{};
 uint64_t parent_count{},max_parent_leaves{128};
};
struct native_context_selection_limits {
 native_chart_part_selection_limits candidates{.max_parts=64};
 native_chart_part_extraction_limits extraction{};
 uint64_t max_selected{2},max_attempts{64},seed{1},max_matching_work{100000000},max_work{1000000000};
 bool explore_first{false};
 native_context_selection_preferences preferences{};
};
struct native_context_selection_choice {
 native_chart_part_choice structural{};uint64_t source_root{},original_w_carrier{},candidate_rank{},attempt{};
 native_context_selection_origin origin{native_context_selection_origin::coverage};
};
struct native_context_selection_attempt {
 uint64_t source_root{},candidate_rank{},original_w_carrier{__UINT64_MAX__},extraction_work{},matching_work{},disjoint_work{};
 native_context_selection_origin origin{native_context_selection_origin::coverage};
 native_context_selection_rejection rejection{native_context_selection_rejection::none};error problem{};
 bool matched{},selected{};
 native_chart_part_kind kind{native_chart_part_kind::ordinary};uint64_t trigger_child{__UINT64_MAX__},trigger_clade{__UINT64_MAX__},trigger_slot{__UINT64_MAX__};
};
struct native_context_selection_report {
 native_chart_part_ranked_prefix_report ranking{};
 native_context_selection_choice selected[native_chart_part_capacity]{};
 native_context_selection_attempt attempts[native_chart_part_ranked_capacity]{};
 uint64_t requested{},candidate_count{},attempted_candidates{},count{},unfilled{};
 uint64_t unmatched{},duplicates{},overlaps{},part_caps{},matching_caps{},coverage_selected{},exploration_selected{};
 uint64_t semantic_requested{},semantic_in_prefix{},semantic_attempted{},semantic_selected{},semantic_outside_prefix{};
 uint64_t work{},ranking_work{},ordering_work{},extraction_work{},matching_work{},disjoint_work{};
 uint64_t observation_validation_ns{},extraction_validation_ns{},selection_ns{},total_ns{};
 bool source_observations_verified{},source_observations_reused{},source_validation_reused{};
 bool attempted{},completed{},empty{},truncated{},attempt_limited{},work_limited{},cancelled{},explore_first{};
 bool preferences_source_bound{};
 uint64_t parent_requested{},parent_eligible{},parent_in_prefix{},parent_attempted{},parent_selected{},parent_caps{},parent_unmatched{},parent_overlaps{},parent_duplicates{},parent_prefix_evictions{};
 bool parent_source_bound{},parent_focus_active{},parent_focus_inactive{},parent_focus_bypassed{};
};
// Score-free structural heuristic for one immutable captured SOURCE and one
// prepared ORIGINAL-W witness. No whole Source chart/tension or Source-witness
// membership is required. Exact reference/named-leaf/absolute-genome matching
// obtains the deepest proper original-W carrier. Internal Source labels and
// structural prices grant no score, tau, bound, natural-clade or benefit claim.
// Whole Source/W reference and original observations are compared once before
// candidate matching. This is an observation check, never whole-score proof.
//
// First try the highest-ranked structural candidate until one COVERAGE carrier
// is selected. Then try a seed-deterministic permutation of the unused prefix
// as EXPLORATION. EXPLORE_FIRST instead skips coverage and uses that one seeded
// permutation from the first slot, with no ranked fallback or retry. This is
// probabilistic exploration within the captured prefix: different seeds do
// not guarantee different carriers. Duplicate and ancestor/overlap matches do not consume a
// selected slot. Continue until MAX_SELECTED1..8, MAX_ATTEMPTS1..64 or the finite
// ranked prefix is exhausted. Seed exploration never reaches beyond that
// prefix; truncation and underfill remain explicit. An empty completed plan is
// valid and has no search/optimality meaning. A part-size/phase resource cap may
// omit that candidate, with its actual prefix/error retained. Malformed input,
// reference/name/genome contradiction or cancellation fails the joined call.
// With nonempty exact-Source preferences, try their roots in supplied order
// before coverage, still within the same ranked prefix/bands and all ordinary
// checks. For MAX_SELECTED>1, up to EXPLORATION_SLOTS (at most MAX_SELECTED-1)
// final selected slots use the ordinary seeded exploration. EXPLORE_FIRST
// bypasses preferences. Unmatched/out-of-prefix hints do not enlarge the prefix
// or trigger an extra fallback search; captured attempt/WORK limits remain.
// Parent requests run after known semantic preferences. They share one prefix
// and one rank scan, preserve at least one ordinary prefix row, and evict only
// lowest ordinary nonrequested rows. Parent focus requires MAX_SELECTED,
// MAX_PARTS and MAX_ATTEMPTS >=2; otherwise the ordinary route remains active
// and focus inactivity is reported. Focus reserves >=1 selected exploration
// slot and the final attempt for the ordinary pool. Exploration considers only
// ordinary rows. EXPLORE_FIRST bypasses parent augmentation. Parent/child W
// overlap can underfill; no retry, owner or captured allowance is added.
//
// WORK sums actual rank, ordering, extraction, matching and disjoint prefixes
// ONCE under MAX_WORK, including failed attempts. Extraction/matching have
// additional finite per-candidate caps, always narrowed by remaining MAX_WORK.
// Source semantics are actually validated once by the ranking scan and reused
// only inside this immutable joined call; each emitted part is independently
// validated. Semantic/observation checks are separately timed and graph/provider-capped.
// No allowance is refilled on refusal. MAX_WORK exhaustion returns false with
// COMPLETED false; already selected rows then remain diagnostic only.
//
// QUERY and PART_OWNER are finite, pairwise distinct and differ from SOURCE,
// original-W and shared-witness providers. PART_OWNER holds at most one bounded
// temporary graph. All inputs/providers remain immutable/alive during the call;
// no graph or preparation borrow escapes. Configuration refusal preserves the
// report; admitted failure withdraws COMPLETED. Only COMPLETED permits consuming
// selected Source-runtime and original-W-runtime IDs, in these same generations.
bool select_native_context_carriers(const graph& source,const native_context_witness& original_w,
 memory_budget& query,memory_budget& part_owner,native_context_selection_limits,
 native_context_selection_report&,error&,ogi::stop_token={}) noexcept;
} // namespace ogi_phylo
