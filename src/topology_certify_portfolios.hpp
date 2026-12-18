#pragma once

#include "topology_certify_widen.hpp"

namespace matsen::larch3::topology_receipt_detail {

// Cumulative discovery counters within a single automatic search. Offered
// rows precede merge. Payments count distinct admitted primitives ever used
// in a checked selection, directly or as ingredients of a paid cut.
struct portfolio_report {
  uint64_t rounds{}, refits{}, incidence_work{}, shape_work{}, parents{}, ingredients{};
  uint64_t groups{}, wide_groups{}, productive_groups{}, extensions{}, glues{}, doubles{}, circuits{};
  uint64_t incidence_offered{}, incidence_added{}, wide_added{}, contrasts{}, fractional_scans{};
  uint64_t challenger_scans{}, shape_offered{}, shape_added{}, triples{}, weighted{}, four{}, near{};
  uint64_t wide_paid{}, shape_paid{}, late_paid{}, limited{};
};

// Append only fresh incidence and shape recipes. Move the destination
// selection's cut ordinals past the additions. Existing basis keys live
// outside the recipe and must be adjusted separately by their owner.
// The caller still has to build and verify every new inequality.
bool extend_portfolio(wide_recipe& dst, const wide_recipe& batch, memory_budget&,
                      topology_bound_meter&, error&) noexcept;

struct portfolio_search {
  memory_budget& memory;
  widen_frontier frontier{memory};
  struct admission {
    uint64_t first{};
    bool wide{}, paid{};
  };
  buffer<admission> history{memory, true};
  buffer<double> previous{memory, true};

  explicit portfolio_search(memory_budget& m) noexcept : memory{m} {}
  // bootstrap allows a dedicated refit to start at a wider stage from
  // paid supports. The ordinary portfolio comparison always starts at four.
  bool generate(topology_bound_input, const topology_structure_bank&, const hybrid_bank&, const wide_recipe&,
                const buffer<double>& prices, const buffer<double>& point, uint64_t pass, widen_limits,
                wide_recipe&, portfolio_report&, topology_bound_meter&, error&, bool bootstrap = false) noexcept;
  bool admitted(const wide_recipe&, size_t first, portfolio_report&, topology_bound_meter&, error&) noexcept;
  bool observe(const wide_recipe&, portfolio_report&, topology_bound_meter&, error&) noexcept;
};

} // namespace matsen::larch3::topology_receipt_detail
