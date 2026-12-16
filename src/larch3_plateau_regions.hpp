#pragma once
#include <larch3/native_context_search.hpp>
#include <larch3/site_guidance.hpp>

namespace matsen {
inline constexpr size_t plateau_region_offer_capacity=8;
enum class plateau_region_status : uint8_t {
  incomplete,complete,bounded_targets,time_budget,memory_budget,basis_unverified
};
struct plateau_region_options {
  const char* prefix{};
  const char* witness_path{};
  uint64_t memory_bytes{uint64_t{8}<<30},deadline_ns{},seed{3907};
  uint64_t min_leaves{8},max_leaves{150},target_count{20};
  uint64_t scan_ns{6000000000ULL},max_trials{3000000},max_work{60000000000ULL};
  uint64_t small_starts{8},large_starts{5},full_sweeps{20},inc_phases{12},sample_destinations{40};
  uint64_t offers{8},neutrals{1},regret{1};
  bool geometry_plan{},sparse_profiles{},adaptive_profiles{};
  matsen::site_guidance guide{};
  // Optional aggregate for all preparations, target scans and publications.
  uint64_t aggregate_work{};
};
struct plateau_region_offer {
  char path[4096]{};
  uint64_t total{},actual_ua{},target{},outcome{},bytes{};
  native_context_stop stop{};
  bool complete_neighborhood{};
};
struct plateau_region_result {
  plateau_region_status status{};
  uint64_t selected{},attempted_targets{},completed_targets{},skipped_incumbent_primary{};
  uint64_t work{},trials{},elapsed_ns{},retained_bytes{},summed_role_peaks{},outcome_peak_bytes{};
  uint64_t offer_count{};
  plateau_region_offer offers[plateau_region_offer_capacity]{};
  bool registered_plan_complete{},sparse_profiles{},adaptive_profiles{};
  unsigned chart_stop{};
  uint64_t chart_work{};
  // Counts of positive burdens and changed ordinals on the complete plan,
  // then the largest sum of priorities over scored transitions on a cut.
  uint64_t guided_targets{},moved_targets{},top_priority{};
};
// Read-only Source and verified attaining TREE. Geometry mode builds its
// numerical basis from the TREE, while tension mode solves the Source and
// chooses its coherent optimum. Each selected region keeps one fixed exterior.
// The deadline is absolute CLOCK_MONOTONIC ns (0 disables). The token can also
// interrupt a long joined operation; both are independent of each cut's scan
// cap. Checked offers may survive a partial round. Only registered_plan_complete
// closes the menu.
bool plateau_search_regions(const graph& source,const graph& witness,uint64_t expected_total,
    uint64_t expected_ua,const plateau_region_options&,plateau_region_result&,error&,
    ogi::stop_token={}) noexcept;
}
