#pragma once
#include <ogi_phylo/rs_locus_trajectory.hpp>

namespace ogi_phylo::rs_local_contributor_detail {
inline constexpr uint64_t experiment_work_ceiling=600000000000ULL;
inline constexpr uint64_t experiment_trial_ceiling=12672320;
inline constexpr bool is_fresh_experiment(rs_locus_experiment_kind kind) noexcept {
  return kind==rs_locus_experiment_kind::moderate||kind==rs_locus_experiment_kind::large;
}
inline constexpr uint64_t experiment_cumulative_ceiling(rs_locus_experiment_kind kind) noexcept {
  return kind==rs_locus_experiment_kind::large?2000000000000ULL:
    kind==rs_locus_experiment_kind::legacy||kind==rs_locus_experiment_kind::moderate?experiment_work_ceiling:0;
}
bool policy_geometry(const rs_locus_trajectory_limits&,rs_local_experiment_geometry&,error&) noexcept;
bool trial_bound(const rs_locus_trajectory_limits&,uint64_t actual_leaves,uint64_t&,error&) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
