#pragma once
#include <ogi_phylo/rs_locus_trajectory.hpp>

namespace ogi_phylo::rs_local_contributor_detail {
inline constexpr uint64_t experiment_work_ceiling=600000000000ULL;
inline constexpr uint64_t experiment_trial_ceiling=12672320;
bool policy_geometry(const rs_locus_trajectory_limits&,rs_local_experiment_geometry&,error&) noexcept;
bool trial_bound(const rs_locus_trajectory_limits&,uint64_t actual_leaves,uint64_t&,error&) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
