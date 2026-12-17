#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {
struct regrowth_options {
  uint64_t checks{}, seed{}, reserve{};
};
struct growth_report {
  uint64_t regrow_starts{}, regrow_checks{}, regrow_offered{};
  uint64_t patterns{}, starts{}, offered{}, connector_probes{};
};

struct counter_points;
struct wide_job;
// Move a projection to the cheapest distinct representatives of the same
// full site patterns. Only violations of live POINTS2 vectors are offered.
bool substitute_equivalent(topology_bound_input, const wide_recipe&, const counter_points&, wide_job&,
                           memory_budget&, topology_bound_meter&, wide_recipe&, error&) noexcept;

// Propose full-terminal genotype diversity rows. Prices are advisory only.
// Seed zero retains one strongest prefix. Other seeds rotate the starts and
// also keep shorter prefixes. All debits are reconstructed on bank intake.
bool discover_growth(topology_bound_input, const double* prices, size_t columns, uint64_t pass,
                     uint64_t width, uint64_t starts, uint64_t seed, memory_budget&, topology_bound_meter&,
                     wide_recipe&, growth_report&, error&) noexcept;

// Substitute one cheapest pattern into a paid support, with and without a
// deletion. The cap counts distinct new rows, before any caller-side merge.
bool exchange_growth(topology_bound_input, const double* prices, size_t columns, const wide_recipe& rows,
                     uint64_t pass, uint64_t limit, memory_budget&, topology_bound_meter&, wide_recipe&,
                     growth_report&, error&, size_t probe_limit = 0,
                     regrowth_options regrow = {}) noexcept;
} // namespace matsen::larch3::topology_receipt_detail
