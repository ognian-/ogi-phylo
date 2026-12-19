#pragma once

#include "topology_certify_widen.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct counter_points;

// Cumulative discovery counters within a single automatic search. Offered
// rows precede merge. Payments count distinct admitted primitives ever used
// in a checked selection, directly or as ingredients of a paid cut.
struct portfolio_report {
  uint64_t compact_groups{}, compact_added{};
  uint64_t dual_candidates{}, dual_guards{}, dual_scans{};
  uint64_t five{}, six{};
  uint64_t release_calls{}, release_work{}, release_pairs{}, release_zero{}, release_neutral{};
  uint64_t release_gains{}, release_added{}, release_paid{}, release_limited{}, release_saved{};
  uint64_t depth_pool{}, depth_batches{}, depth_empty{}, depth_nomination_work{};
  uint64_t rounds{}, refits{}, incidence_work{}, shape_work{}, parents{}, ingredients{};
  uint64_t groups{}, wide_groups{}, productive_groups{}, extensions{}, glues{}, doubles{}, circuits{};
  uint64_t incidence_offered{}, incidence_added{}, wide_added{}, contrasts{}, fractional_scans{};
  uint64_t challenger_scans{}, shape_offered{}, shape_added{}, triples{}, weighted{}, four{}, near{};
  uint64_t wide_paid{}, shape_paid{}, late_paid{}, limited{};
  // The optional projection sweep is included in shape totals. Novel
  // counts distinct site/factor supports absent from the ordinary menu
  // in the same round. Paid counts credited primitives on such supports.
  uint64_t hint_vectors{}, hint_work{}, hint_scans{}, hint_offered{}, hint_triples{}, hint_weighted{};
  uint64_t hint_pairs{}, hint_novel{}, hint_limited{}, hint_paid{};
  uint64_t contact_edges{}, contact_rare{}, contact_anchors{}, contact_wedges{}, contact_facets{};
  uint64_t contact_alternate{}, contact_consensus{}, contact_finalists{}, contact_emitted{}, contact_work{};
  uint64_t mixed_pair_slots{}, mixed_triple_slots{}, mixed_pool{}, mixed_vectors{}, mixed_selected{}, mixed_work{};
  uint64_t mixed_moves{}, mixed_repairs{}, mixed_changed{}, mixed_cover_n{}, mixed_cover_d{};
  uint64_t portable_tested{}, portable_offered{}, portable_width{}, portable_work{}, portable_limited{};
  uint64_t portable_violations{}, portable_paid{};
};

// Append only fresh incidence, shape and connector recipes. Move the destination
// selection's cut ordinals past the additions. Existing basis keys live
// outside the recipe and must be adjusted separately by their owner.
// The caller still has to build and verify every new inequality.
bool extend_portfolio(wide_recipe& dst, const wide_recipe& batch, memory_budget&,
                      topology_bound_meter&, error&) noexcept;

// Rank new incidence rows by a deficit at a repaired, checked finite-bank
// cover. Keep at most 64 indices, in input order after breaking score ties
// in favor of the earlier proposal. A subsequent violations-only scan
// keeps every strict violation of the new cover. Neither confers a proof.
bool direct_incidence(const hybrid_bank&, const buffer<double>& prices, const hybrid_bank& proposals,
                      buffer<uint8_t>& keep, memory_budget&, topology_bound_meter&, error&,
                      bool violations_only = false) noexcept;

struct portfolio_search {
  memory_budget& memory;
  widen_frontier frontier{memory};
  struct admission {
    uint64_t first{};
    bool wide{}, paid{}, hint{};
  };
  buffer<admission> history{memory, true};
  buffer<double> previous{memory, true};
  buffer<uint32_t> inherited{memory, true};
  size_t inherited_count{};
  bool portable{}, dual_shapes{}, star_shapes{};
  bool compact{}, repeated{}, weighted{};
  uint64_t release_n{}, release_d{}, release_lower{};
  unsigned release_quiet{};
  // Use only after the caller has elected to switch away from repeated
  // incidence batches. A successful switch revises the payment slate.
  // Rebuild its appended pair and check the whole packing before credit.
  bool release_due(const hybrid_packing&) noexcept;
  bool release(topology_bound_input, const hybrid_bank&, wide_recipe&, const buffer<double>& prices,
               portfolio_report&, topology_bound_meter&, error&) noexcept;
  // Current pass only. A site/factor vector absent from the ordinary
  // menu is attributable to the extra sweep, independently of tip ranks.
  struct support {
    uint64_t a{}, b{}, c{}, doubled{};
    bool hint{};
  };
  buffer<support> nominees{memory, true};

  explicit portfolio_search(memory_budget& m) noexcept : memory{m} {}
  // bootstrap allows a dedicated refit to start at a wider stage from
  // paid supports. The ordinary portfolio comparison always starts at four.
  // A non-null hints pointer enables the independent projection sweep.
  // The first nonempty input is cached across refits of this bank.
  bool generate(topology_bound_input, const topology_structure_bank&, const hybrid_bank&, const wide_recipe&,
                const buffer<double>& prices, const buffer<double>& point, uint64_t pass, widen_limits,
                wide_recipe&, portfolio_report&, topology_bound_meter&, error&, bool bootstrap = false,
                const counter_points* hints = nullptr, bool contacts = false,
                bool mixed = false, bool complements = false, bool incidence_only = false) noexcept;
  bool admitted(const wide_recipe&, size_t first, portfolio_report&, topology_bound_meter&, error&) noexcept;
  bool observe(const wide_recipe&, portfolio_report&, topology_bound_meter&, error&) noexcept;
};

} // namespace matsen::larch3::topology_receipt_detail
