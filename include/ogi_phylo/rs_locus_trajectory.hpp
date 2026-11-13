#pragma once
#include <ogi_phylo/rs_local_spr_search.hpp>

namespace ogi_phylo {
enum class rs_locus_search_domain : uint8_t { child_slot,whole_locus };
enum class rs_locus_endpoint_storage : uint8_t { eager_whole,owned_local };
enum class rs_locus_experiment_kind : uint8_t { legacy=0,moderate=1,large=2,continued_large=3,scaffold=4 };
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
  // Fresh initialization admits moderate/large. Continued-large is installed
  // only by the single explicit closed-owner policy transition.
  rs_locus_experiment_kind experiment{rs_locus_experiment_kind::legacy};
};
struct rs_local_experiment_geometry {
  uint64_t local_nodes{},raw_moves{},per_locus_trials{},cumulative_trials{},maximum_history_members{};
};
// Exact selected moderate preset. The caller supplies budgets/initial spent
// separately; this function grants no WORK or memory and creates no owner.
bool rs_moderate_locus_policy(uint64_t max_loci,rs_context_limits,
    rs_locus_trajectory_limits&,error&) noexcept;
// Fresh 301..1300-member acquisition profile. Initial spent values and finite
// W/P limits remain explicit; neither the preset nor restoration grants work.
bool rs_large_locus_policy(uint64_t max_loci,rs_context_limits,
    rs_locus_trajectory_limits&,error&) noexcept;
enum class rs_locus_trajectory_stop : uint8_t {
  none,no_eligible,locus_limit,trial_limit,donor_limit,source_limit,work_limit,
  local_limit,cancelled,invalid,final_verification
};
} // namespace ogi_phylo
