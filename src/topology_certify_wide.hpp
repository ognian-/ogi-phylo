#pragma once

#include "topology_certify_verify_internal.hpp"
#include "topology_certify_campaign.hpp"
#include "topology_certify_widen.hpp"

#include <ogi/io/owned_readonly_file.hpp>

namespace matsen::larch3::topology_receipt_detail {

enum class projection_mode : uint8_t { all, violating, combined };
enum class depth_menu : uint8_t { all, first, direct };

// Keep prices and paid parents fixed for a batch. Only the separator
// frontier advances. The caller must materialize the fresh primitives,
// move any separate basis keys past them and reprice before publication.
bool extend_depth(topology_bound_input, const topology_structure_bank&, const topology_weighted_bank&,
                  const hybrid_bank&, wide_recipe&, const buffer<double>& prices, uint64_t pass,
                  uint8_t sweeps, depth_menu, portfolio_search&, portfolio_report&,
                  topology_bound_meter&, error&, wide_recipe* deferred = nullptr) noexcept;

// Consume the disjoint deferred rows of one batch. Only positive
// deficits on the checked prices of the smaller fit qualify.
bool rescan_depth(topology_bound_input, const topology_structure_bank&, const topology_weighted_bank&,
                  const hybrid_bank&, wide_recipe&, const buffer<double>& prices, wide_recipe& deferred,
                  portfolio_search&, portfolio_report&, topology_bound_meter&, error&) noexcept;

// The caller must already have checked the prefix in this exact
// opening. Preserve old cut spans while moving their logical ordinals.
bool extend_checked_primitives(topology_bound_input input, const topology_structure_bank& structure,
                               const topology_weighted_bank& weights, const wide_recipe& rows, size_t built,
                               memory_budget& memory, topology_bound_meter& work, hybrid_bank& bank,
                               error& err, buffer<uint64_t>* upgrades, buffer<uint64_t>* potential) noexcept;

struct branch_report;
// Optional production search. The caller owns the last *complete* serialized
// improvement separately from the tentative writer, so interrupting a later
// separation or refit never exposes a partially written receipt.
struct automatic_widening {
  buffer<uint8_t>& saved;
  branch_report& branch;
  // Borrowed only for independent verification of comparison receipts.
  const graph *source{}, *witness{};
  uint64_t adaptive{}, passes{}, saved_lower{};
  const char *prior_state{}, *next_state{};
  bool restored{}, checkpointed{}, skipped_state{}, compact{};
  uint64_t start_pass{}, state_rows{}, state_work{}, rounds_saved{}, rolling_starts{};
  uint64_t recovered{}, components{}, component_offers{}, dormant{}, lp_restored{}, exact_restored{};
  uint64_t complements{}, triples{}, survivors_cut{}, pair_probes{}, triple_probes{}, survivors{};
  uint64_t bank_rows{}, bank_active{}, attempts{}, branch_work{};
  uint64_t repriced{}, stronger{}, aliases{}, regrown_checked{}, regrown_probed{}, regrown_offered{};
  uint64_t branch_percent{UINT64_MAX}, reserved_ns{}, reserved_work{}, branch_ns{}, seeded{};
  bool branch_timeout{}, interrupted_round{};
  uint64_t wedges{}, wedge_checks{};
  campaign_options options{};
  campaign_report details{};
};

struct wide_job {
  automatic_widening* automatic{};
  widen_limits limits{};
  uint64_t rounds{3};
  buffer<uint8_t> candidate;
  uint64_t solves{}, iterations{}, pivots{}, converged{}, groups{}, widest{}, seeds{}, pairs{};
  uint64_t extensions{}, glues{}, doubles{}, circuits{}, duplicates{}, truncated{}, added{}, cuts{};
  uint64_t primitives{}, selected{}, prime{}, dp_attempts{}, dp_complete{};
  bool shapes{}, conflicts{}, converge{};
  size_t pivot_override{};
  size_t pivot_limit() const noexcept { return pivot_override ? pivot_override : (converge ? 16384 : 4096); }
  const char* point_path{};
  uint64_t point_bytes{}, point_count{}, point_covered{}, point_single{};
  uint64_t point_offers{}, point_hits{}, point_kept{}, point_bundles{};
  uint64_t conflict_probes{}, conflict_pairs{}, conflict_triangles{}, spread_moves{};
  uint64_t joint_work{}, joint_triples{}, joint_quartets{}, joint_mixed{}, joint_added{}, joint_stops{};
  uint64_t price_vectors{}, bundle_rows{}, complementary{}, best_lower{};
  uint64_t tips{}, panels{}, shape_panels{}, shape_candidates{}, shape_added{}, shape_widest{};
  const char* bank_in{};
  const char* bank_out{};
  ogi::io::owned_readonly_file imported{};
  buffer<uint8_t> checkpoint;
  uint64_t bank_rows{}, bank_columns{}, bank_base{}, bank_loaded{};
  uint64_t point_initial{}, point_live{}, point_stale{}, point_eliminated{};
  uint64_t pack_n{}, pack_d{}, pack_extra{}, pack_prime{};
  const char* projection_path{};
  projection_mode mode{};
  uint64_t proj_limit{}, proj_bytes{}, proj_read{}, proj_unique{}, proj_violating{}, proj_tight{};
  uint64_t proj_kept{}, proj_kept_tight{}, proj_covered{}, proj_mask{};
  uint64_t target_n{}, target_d{}, target_solved{}, target_passes{}, target_kept{};
  uint64_t target_full_n{}, target_full_d{}, target_reached{}, target_fallback{}, target_stage{};
  uint64_t target_first{}, target_second{};
  const char* round_path{};
  uint64_t round_bytes{}, round_read{}, round_terms{};
  const char* warm_path{};
  uint64_t warm_bytes{}, warm_count{}, warm_basis{}, warm_pivots{}, warm_n{}, warm_d{}, warm_used{};
  uint64_t warm_restarted{};
  uint64_t mod_passes{}, mod_limit{}, mod_attempts{}, mod_candidates{}, mod_priced{}, mod_added{}, mod_terms{};
  uint64_t separation_passes{}, separate_projections{};
  uint64_t separated_scans{}, separated_pairs{}, separated_triples{}, separated_weighted{}, separated_kept{};
  uint64_t separated_four{};
  uint64_t diversity_passes{}, diversity_width{}, diversity_starts{}, diversity_scans{}, diversity_kept{};
  uint64_t archive_work{}, growth_work{}, parity_work{};
  bool carry{}, devex{};
  uint64_t carry_restores{}, carry_fallbacks{}, carry_basics{}, carry_zero{}, carry_work{};
  const char* archive_path{};
  const char* archive_out{};
  uint64_t archive_limit{}, archive_bytes{}, archive_read{}, archive_unique{}, archive_active{};
  uint64_t archive_exact{}, archive_priced{}, archive_kept{};
  buffer<uint8_t> archive_history;
  uint64_t parity_passes{}, parity_limit{}, parity_attempts{}, parity_candidates{}, parity_priced{};
  uint64_t parity_added{}, parity_terms{};
  uint64_t exchange_passes{}, exchange_limit{}, exchange_scans{}, exchange_starts{}, exchange_patterns{};
  uint64_t exchange_offered{}, exchange_kept{}, exchange_work{};
  uint64_t growth_passes{}, growth_width{}, growth_limit{}, growth_seed{}, growth_scans{};
  uint64_t growth_patterns{}, growth_starts{}, growth_offered{}, growth_kept{};
  bool connectors{};
  bool residue_threshold{};
  uint64_t threshold_checks{}, threshold_hits{};
  uint64_t probe_connectors{}, connector_probes{};
  uint64_t regrow_limit{}, regrow_seed{}, regrow_reserve{};
  uint64_t regrow_starts{}, regrow_checks{}, regrow_offered{};
  uint64_t connector_scans{}, connector_raised{}, connector_extra{}, connector_cuts{};
  uint64_t network_width{}, network_limit{}, network_budget{}, network_eligible{}, network_probes{};
  uint64_t network_work{}, network_probe_work{}, network_stops{}, network_capped{}, network_raised{};
  uint64_t network_extra{}, network_hits{}, network_missed{}, network_mask{}, network_cuts{};
  uint64_t network_screen_limit{}, network_screened{}, network_nominated{}, network_screen_work{};
  uint64_t network_screen_skipped{}, network_screen_tight{};
  uint64_t equiv_limit{}, equiv_patterns{}, equiv_scans{}, equiv_offered{}, equiv_kept{}, equiv_work{};
  const char* compact_in{};
  const char* compact_out{};
  buffer<uint8_t> compact_index;
  uint64_t reactivate{}, compact_bytes{}, compact_loaded{}, compact_paid{}, compact_basics{};
  uint64_t compact_dependencies{}, compact_exact{}, compact_hits{}, compact_priced{}, compact_restored{};
  uint64_t compact_kept{}, active_rows{}, compact_work{}, compact_forced{};
  buffer<uint64_t> guard_counts;
  explicit wide_job(memory_budget& m) noexcept
      : candidate{m, true}, checkpoint{m, true}, archive_history{m, true}, compact_index{m, true},
        guard_counts{m, true} {}
};

// Replay the source before exposing its premise banks to discovery. Candidate
// bytes are tentative and must pass ordinary independent verification.
bool discover_from_receipt(const graph&, const graph*, const char* path, memory_budget&,
                           topology_bound_meter&, topology_receipt_verification&, wide_job&, error&) noexcept;

bool extend_verified(const frame&, const claim&, topology_bound_input, const topology_structure_bank&,
                     const topology_weighted_bank&, memory_budget&, topology_bound_meter&, wide_job&,
                     error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
