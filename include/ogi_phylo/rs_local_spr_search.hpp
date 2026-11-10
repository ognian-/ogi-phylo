#pragma once
#include <ogi_phylo/rs_local_spr.hpp>

namespace ogi_phylo {
struct rs_local_spr_search_limits {
  rs_local_spr_limits local{};
  uint64_t starts{4},max_sweeps{3},perturbations{1},max_keys{128},max_donors{8};
};
enum class rs_local_spr_search_stop : uint8_t {
  none,sweep_limit,trial_limit,key_limit,donor_limit,resource_limit,cancelled,invalid
};
enum class rs_local_spr_objective_status : uint8_t {unavailable,contextual_exact,whole_verified};
struct rs_local_spr_start_metrics {
  uint64_t ordinal{},duplicate_of{__UINT64_MAX__};
  uint64_t initial_rng_state{},attempted_rng_state{},next_rng_state{},rng_draws{};
  uint64_t perturbations{},sweeps{},moves_scored{},strict_steps{};
  uint64_t contextual_total{},score{},ua_score{},donor{__UINT64_MAX__};
  rs_local_spr_search_stop stop{rs_local_spr_search_stop::none};
  bool attempted{},start_duplicate{},endpoint_duplicate{},verified{},completed{},plateau{},no_eligible{};
  rs_local_spr_objective_status objective_status{rs_local_spr_objective_status::unavailable};
  // donor is temporary on the compact route; this is its verified returned
  // collection coordinate, or MAX for discarded/seed endpoints.
  uint64_t selected_donor{__UINT64_MAX__};
};
struct rs_local_spr_search_metrics {
  rs_local_spr_batch_metrics batch{};
  rs_local_spr_pattern_metrics patterns{};
  rs_local_spr_outcome outcome{rs_local_spr_outcome::unavailable};
  rs_local_spr_search_stop stop{rs_local_spr_search_stop::none};error stop_error{};
  rs_score_metrics seed_verification{};
  uint64_t initial_rng_state{},attempted_rng_state{},next_rng_state{},rng_draws{};
  uint64_t starts_attempted{},starts_finished{},start_duplicates{},endpoint_duplicates{};
  uint64_t sweeps_attempted{},sweeps_completed{},strict_steps{},plateaus{},moves_scored{};
  uint64_t keys{},key_bytes{},key_peak_bytes{},visited_duplicates{},donors{},best_donor{__UINT64_MAX__};
  uint64_t work{},seed_work{},start_work{},sweep_work{},key_work{},publication_work{};
  uint64_t topology_rebuilds{},topology_work{},copy_bytes{},tiles{},frozen_cells{},patched_cells{},reused_rows{};
  uint64_t endpoint_materializations{},endpoint_verifications{},score{},ua_score{};
  // The compact WHOLE route owns exact local endpoints before selecting its
  // whole donors. Start.donor remains the temporary endpoint ordinal.
  uint64_t local_endpoints{},selected_endpoints{},finish_reserved_work{},finish_work{},round_verification_reserve{};
  bool owned_local_endpoints{};
  rs_local_spr_start_metrics start[16]{};
  bool prepared{},retained{},retained_is_seed{},completed{},improved{},no_eligible{},cancelled{};
  rs_local_spr_protection_metrics protection{};
  rs_spr_execution_metrics execution{};
};
class rs_local_spr_collection {
  friend class rs_local_spr_session;
  friend struct rs_local_spr_session_detail::engine;
  friend struct rs_local_spr_session_detail::access;
  friend struct rs_locus_trajectory_detail::access;
  struct state;state* data_{};memory_budget* memory_{};bool attempted_{};
  friend rs_local_spr_outcome rs_local_spr_multistart(rs_local_spr&,uint64_t,
      memory_budget&,const load_options&,rs_local_spr_search_limits,
      rs_local_spr_collection&,rs_local_spr_search_metrics&,error&) noexcept;
 public:
  rs_local_spr_collection() noexcept;
  ~rs_local_spr_collection();
  rs_local_spr_collection(const rs_local_spr_collection&)=delete;
  rs_local_spr_collection& operator=(const rs_local_spr_collection&)=delete;
  bool usable() const noexcept;
  uint64_t donor_count() const noexcept;
  const rs_fold* donor_at(uint64_t,error&) const noexcept;
  const rs_fold* best_view(error&) const noexcept;
};
// One temporary multistart call, not a durable session. Starts/RNG/keys remain
// serial; optional joined numerical columns use one existing executor. The prepared
// problem remains unchanged. Control/output and original source/observation
// allocator/provider domains outlive retained backings; the original source
// and context wrappers may retire. Returned views borrow the collection.
// Only verified start endpoints become donors. Failure within a start retains
// the preceding verified endpoint/seed and its completed RNG prefix.
// Parallel planning/reduction add actual WORK; complete runs preserve serial
// endpoints/ties/RNG, while tight-cap verified prefixes may differ.
// The requested factor policy must match preparation. False skips profile
// classification; the default exact factoring changes numerical WORK.
rs_local_spr_outcome rs_local_spr_multistart(rs_local_spr&,uint64_t seed,
    memory_budget& control,const load_options& output,rs_local_spr_search_limits,
    rs_local_spr_collection&,rs_local_spr_search_metrics&,error&) noexcept;
} // namespace ogi_phylo
