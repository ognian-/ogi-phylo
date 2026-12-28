#pragma once

#ifdef LARCH3_RESEARCH_CONTROLS
#include "topology_certify_attribution.hpp"
#endif
#include "topology_certify_branch.hpp"
#include "topology_certify_portfolios.hpp"
#include "topology_certify_temporal.hpp"
#include "topology_certify_activation.hpp"
#include "topology_certify_paid.hpp"

namespace matsen::larch3::topology_receipt_detail {

// The CLI accepts a directory. Only its proof file is exposed to the
// projection generator. No state or asserted bound is imported.
enum class branch_bank_policy : uint8_t { adaptive, full, compact };
enum class composition_policy : uint8_t { off, unions, anchor };
enum class restore_policy : uint8_t { full, proof, rows, basis };
enum class activation_policy : uint8_t { off, none, same, frozen, refit, integer };
enum class prefix_policy : uint8_t { standard, large, compact };

struct activation_audit : activation_report {
  activation_policy mode{};
  bool triggered{}, intervention_complete{};
  uint64_t trigger_pass{}, trigger_work{}, trigger_lower{}, trigger_rows{}, trigger_columns{};
  uint64_t intervention_work{}, intervention_lower{};
};

constexpr const char* restore_name(restore_policy p) noexcept {
  return p == restore_policy::proof ? "proof" : p == restore_policy::rows ? "rows" :
         p == restore_policy::basis ? "basis" : "full";
}

struct campaign_options {
  bool paid_projections{}, stagger_widths{}, release{};
  bool dual_shapes{}, star_shapes{}, edited_partners{}, refresh_challengers{};
  bool fresh_feedback{}, cold{}, defer_joint{};
  bool compact{}, repeated{}, weighted{}, round_cuts{}, leaf_operands{}, wide_edits{};
  edit_phase edits{};
  uint64_t operand_reserve{}, mutation_cursor{UINT64_MAX}, mutation_period{}, bundle_slots{};
  uint8_t depth_sweeps{};
  bool portfolios{}, operands{}, strong{};
  bool fixed_bank{}, compare_splits{}, compare_repairs{}, cumulative_trials{}, root_only{}, resolve_children{};
  bool compare_admission{}, admission_set{};
  admission_policy admission{};
  uint64_t split_work{};
  bool completion_gate{}, completion_keep{}, root_integral{}, paired_basis{}, prefix_set{};
  uint64_t completion_target{};
  activation_policy activation{};
  prefix_policy prefix{};
  const char* donor{};
  branch_bank_policy branch_bank{branch_bank_policy::adaptive};
  bool targeted{}, attribute{}, revalidate{}, guards{};
  bool early_challenger{}, cache_leaves{}, restore_set{};
  bool profile_basis{}, reuse_basis{}, reuse_growth{};
  probe_policy probe{};
  restore_policy restore{restore_policy::full};
  // Zero preserves the exact legacy one-third share.
  uint64_t restore_percent{};
  uint64_t pilot_rounds{}, branch_scale{1};
  composition_policy composition{composition_policy::off};
  // Legacy transfer joins the first round. Zero requests adaptive batches.
  uint64_t donor_batch{UINT64_MAX};
};

struct composition_stats {
  uint64_t work{}, scanned{}, refined{}, triples{}, sixes{}, negative{}, offered{}, added{}, limited{};
};

struct campaign_report {
  paid_projection_report paid{};
  width_report widths{};
  branch_fixed_audit fixed{};
  admission_policy selected_admission{};
  split_comparison comparison{};
  bool requested_portfolios{}, requested_operands{}, requested_strong{};
  bool cumulative_trials{};
  uint64_t trial_budget{};
  portfolio_report portfolios{};
  branch_experiment experiments{};
  uint64_t parents{}, mutations{}, near_kept{}, survivor_wedges{}, integer_kept{}, edited_pairs{};
  bool kept_live{}, root_attempted{}, root_proved{}, paired_basis{};
  uint64_t startup_rows{}, startup_columns{}, startup_pivots{}, first_round_pivots{}, first_attempt_work{};
  uint64_t root_target{}, root_work{}, root_pivots{}, root_nodes{}, root_pass{};
  uint64_t checkpoint_repeats{}, checkpoint_savings{}, checkpoint_write_work{}, repeated_leaves{};
  uint64_t initial_splits{}, initial_leaves{}, survivor_work{};
  prefix_policy prefix{};
  activation_audit activation{};
  uint64_t donor_work{}, donor_supports{}, donor_proposed{}, donor_violated{}, donor_added{};
  const char* donor_status{"unused"};
  uint64_t donor_batch{}, donor_batches{}, donor_refits{}, donor_paid{}, donor_refit_work{};
  uint64_t donor_first_work{}, donor_first_lower{}, donor_last_lower{}, donor_cached{};
  uint64_t startup_work{}, snapshot_pass{}, first_round_work{}, first_round_lower{};
  uint64_t first_pack_n{}, first_pack_d{}, second_pack_n{}, second_pack_d{};
  temporal_report temporal{};
  branch_profile profile{};
  bool profile_basis{}, reuse_basis{}, reuse_growth{};
  restore_policy restore{restore_policy::full};
  uint64_t pilot_rounds{}, branch_scale{1};
  bool early_attempted{}, early_limited{}, early_proved{};
  uint64_t branch_pivots{}, replayed_leaf_work{};
  uint64_t second_round_work{}, second_round_lower{};
  uint64_t restore_percent{}, restore_remaining{}, restore_limit{}, restore_work{}, restore_ns{};
  bool restore_limited{};
  uint64_t restore_bank{}, restore_active{}, restore_selection{}, restore_keys{}, restore_restarted{}, restore_fit_work{};
  uint64_t early_pass{}, early_target{}, early_work{}, early_ns{}, early_nodes{}, early_rows{}, early_repairs{};
  uint64_t early_violations{}, early_added{}, early_point_work{}, early_point_ns{}, early_gain_work{}, early_gain_ns{}, early_gain_lower{};
  uint64_t leaf_checks{}, leaf_check_work{}, cached_leaves{}, cached_work{}, skipped_work{};
  uint64_t distinct_leaves{}, duplicate_leaves{}, duplicate_work{}, repair_leaves{};
  composition_stats composed{}, anchor{};
  uint64_t guard_work{}, guard_splits{}, guard_cores{}, guard_hits{}, guard_offered{}, guard_added{};
  uint64_t guard_states{}, guard_truncated{}, guard_points{}, guard_anchors{}, guard_pairs{};
  uint64_t revalidated_leaves{}, discarded_leaves{};
  uint64_t focus_work{}, focus_checked{}, focus_probed{}, focus_offered{}, focus_added{};
  uint64_t panel_work{}, panel_added{};
  uint64_t branch_rows{}, branch_neighbors{}, branch_dependencies{}, branch_violations{}, branch_repairs{};
  uint64_t branch_recalled{};
  uint64_t log_nodes{}, log_leaves{}, log_bytes{}, log_advanced{};
  bool log_saturated{}, log_truncated{}, log_current{}, adaptive_switch{}, compact_branch{};
  bool diagnostic{};
#ifdef LARCH3_RESEARCH_CONTROLS
  attribution_report attribution{};
#endif
};

} // namespace matsen::larch3::topology_receipt_detail
