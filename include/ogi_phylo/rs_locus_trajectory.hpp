#pragma once
#include <ogi_phylo/rs_local_spr_search.hpp>

namespace ogi_phylo {
enum class rs_locus_search_domain : uint8_t { child_slot,whole_locus };
enum class rs_locus_endpoint_storage : uint8_t { eager_whole,owned_local };
struct rs_whole_locus_policy {
  uint64_t min_leaves{13},max_leaves{100},retain_per_locus{2};
};
// WORK, scored trials and newly retained endpoints are shared across loci.
// Whole-locus mode instead keeps a bounded temporary endpoint set per locus,
// selecting retain_per_locus verified endpoints for the persistent paired
// grammar. Its exact member history prevents repeated loci across adoption.
struct rs_locus_trajectory_limits {
  rs_local_spr_search_limits search{};
  uint64_t max_loci{1};
  rs_locus_search_domain domain{rs_locus_search_domain::child_slot};
  rs_whole_locus_policy whole{};
  // Existing native/default/session callers remain eager. The authored WHOLE
  // trajectory explicitly selects owned_local; child-slot mode rejects it.
  rs_locus_endpoint_storage endpoint_storage{rs_locus_endpoint_storage::eager_whole};
};
enum class rs_locus_trajectory_stop : uint8_t {
  none,no_eligible,locus_limit,trial_limit,donor_limit,source_limit,work_limit,
  local_limit,cancelled,invalid,final_verification
};
} // namespace ogi_phylo
