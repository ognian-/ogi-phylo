#pragma once

#include "topology_certify_growth.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct paid_projection_report {
  bool attempted{}, opened{}, limited{}, verified{}, promoted{};
  uint64_t rows{}, payments{}, references{}, supports{}, charts{}, caps{};
  uint64_t offers{}, accepted{}, rejected{};
  uint64_t before_n{}, before_d{}, before_lower{}, after_n{}, after_d{}, after_lower{};
  uint64_t decode_work{}, closure_work{}, chart_work{}, validation_work{}, verify_work{}, work{};
};

// The first stage rewards broken unit contacts, the second also
// rewards longer separations. Later searches can price the metric
// before enumerating contacts on an already separated projection.
enum class edit_phase : uint8_t { distance, unit, metric };

// Width buckets are indexed by width minus 27. Counts overlap with
// the all-width totals. Kept means admitted by complement separation.
struct width_report {
  bool staggered{};
  uint64_t calls{}, work{}, checked_all{}, offered_all{}, kept_all{};
  uint64_t checked[6]{}, offered[6]{}, kept[6]{};
  uint64_t reserve{}, cursor{UINT64_MAX}, period{};
  uint64_t reserved_parents{}, reserve_candidates{}, reserve_work{}, reserve_unpaid{};
  uint64_t bundle_slots{}, bundle_rounds{}, bundle_overfull{}, bundle_work{};
  uint64_t bundle_paid{}, bundle_paid_peak{}, bundle_kept{}, bundle_peak{}, bundle_reused{};
  uint64_t bundle_pairs{}, bundle_triples{}, bundle_singles{};
  // Partner seeds count parent pairs. Checks and kept count interactions
  // between two new operands. Refresh counts are local to this invocation.
  bool edited_partners{}, refresh_challengers{};
  bool leaf_operands{}, wide_edits{};
  edit_phase phase{};
  uint64_t leaf_rows{}, leaf_supports{}, leaf_kept{}, leaf_parents{};
  uint64_t wide_probes{}, wide_offers{}, wide_kept{};
  uint64_t partner_seeds{}, partner_checks{}, partner_kept{}, partner_prefixes{};
  uint64_t partner_charts{}, partner_raises{};
  uint64_t refresh_calls{}, refresh_limits{}, refresh_work{}, refresh_before{}, refresh_after{};
  uint64_t refresh_repairs{}, refresh_triples{};
  uint64_t opening_n{}, opening_d{}, peak_n{}, peak_d{};
  operand_history history{};
};

struct frame;
struct claim;
struct wide_job;
struct wide_recipe;

bool paid_closure(const wide_recipe&, size_t weights, memory_budget&, topology_bound_meter&,
                  wide_recipe&, error&) noexcept;

// Include the indicated rows as well as positive payments. Return the new
// one-based ordinal of each old row, or zero when it was dropped.
bool retained_closure(const wide_recipe&, size_t weights, const buffer<uint8_t>& extra,
                      memory_budget&, topology_bound_meter&, wide_recipe&, buffer<size_t>&,
                      error&) noexcept;

bool price_paid_projections(topology_bound_input, const topology_structure_bank&,
                            const topology_weighted_bank&, wide_recipe&, memory_budget&,
                            topology_bound_meter&, paid_projection_report&, hybrid_packing&,
                            error&) noexcept;

bool paid_before_search(const frame&, const claim&, topology_bound_input, const topology_structure_bank&,
                        const topology_weighted_bank&, wide_job&, memory_budget&, topology_bound_meter&,
                        error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
