#pragma once
#include <ogi_phylo/rs_locus_trajectory.hpp>

namespace ogi_phylo::rs_local_contributor_detail {
inline constexpr uint64_t experiment_work_ceiling=600000000000ULL;
inline constexpr uint64_t experiment_trial_ceiling=12672320;
inline constexpr uint64_t continued_trial_ceiling=50689280;
inline constexpr uint64_t continuation_control_cells=13;
struct experiment_profile_limits {
  uint64_t cumulative_work{},trial_ceiling{};
  bool known{},modern{},large{},fresh{};
  uint64_t archive_tag{},epoch_version{};
};
// One compiled policy classification shared by admission, geometry and codecs.
// A restorable continued profile deliberately cannot initialize a new owner.
experiment_profile_limits experiment_profile(rs_locus_experiment_kind) noexcept;
bool is_fresh_experiment(rs_locus_experiment_kind) noexcept;
uint64_t experiment_cumulative_ceiling(rs_locus_experiment_kind) noexcept;
// Old one-shot/metadata callers use false to retain their historical hard
// joint limit despite a narrowed acquisition ceiling. Continued owners always
// respect the single explicitly installed saved target.
uint64_t experiment_joint_ceiling(const rs_locus_trajectory_limits&,bool narrow_saved=true) noexcept;
bool policy_geometry(const rs_locus_trajectory_limits&,rs_local_experiment_geometry&,error&) noexcept;
bool trial_bound(const rs_locus_trajectory_limits&,uint64_t actual_leaves,uint64_t&,error&) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
