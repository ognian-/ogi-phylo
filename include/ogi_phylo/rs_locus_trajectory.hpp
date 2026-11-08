#pragma once
#include <ogi_phylo/rs_local_spr_search.hpp>

namespace ogi_phylo {
// WORK, scored trials and newly retained endpoints are shared across loci.
struct rs_locus_trajectory_limits {
  rs_local_spr_search_limits search{};
  uint64_t max_loci{1};
};
enum class rs_locus_trajectory_stop : uint8_t {
  none,no_eligible,locus_limit,trial_limit,donor_limit,source_limit,work_limit,
  local_limit,cancelled,invalid,final_verification
};
} // namespace ogi_phylo
