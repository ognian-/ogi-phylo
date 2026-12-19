#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {
struct regrowth_options {
  uint64_t checks{}, seed{}, reserve{};
  const topology_weighted_bank* weights{};
  bool components{};
  // Optional off-catalogue network search. The total work grant includes
  // discovery, the full contact screens and all exact network decisions.
  uint64_t network_checks{}, network_probes{}, network_work{};
  // Follow intersections of paid projections at widths four, six and
  // nine. Zero in any budget disables the search. In isolation mode,
  // issue only this group's offers so callers can reprice at fixed duals.
  uint64_t focus_checks{}, focus_probes{}, focus_work{};
  bool focus_only{};
  // Reserve part of the same candidate pool for second-hop donors.
  bool focus_two_hops{};
};
struct growth_report {
  uint64_t regrow_starts{}, regrow_checks{}, regrow_offered{};
  uint64_t patterns{}, starts{}, offered{}, connector_probes{};
  uint64_t recovered{}, component_checks{}, component_offered{};
  uint64_t network_checked{}, network_probed{}, network_offered{}, network_work{};
  uint64_t focus_checked{}, focus_probed{}, focus_offered{}, focus_work{};
};

// Equal partitions on the reference and all named tips, up to renaming
// the four states. Class IDs start at one. Zero marks constant columns.
bool canonical_projection_classes(topology_bound_input, memory_budget&, topology_bound_meter&,
                                  buffer<size_t>& classes, error&) noexcept;

// Read the original one-based sites of an already verified unit projection.
// The caller supplies space for topology_projected_block::capacity entries.
// A valid but ineligible row returns success with n = debit = 0.
bool projection_anchor(const topology_weighted_bank&, size_t row, uint64_t* sites, size_t& n,
                       uint64_t& debit, topology_bound_meter&, error&) noexcept;

#ifdef LARCH3_RESEARCH_CONTROLS
struct counter_points;
struct wide_job;
// Move a projection to the cheapest distinct representatives of the same
// full site patterns. Only violations of live POINTS2 vectors are offered.
bool substitute_equivalent(topology_bound_input, const wide_recipe&, const counter_points&, wide_job&,
                           memory_budget&, topology_bound_meter&, wide_recipe&, error&) noexcept;
#endif

// Propose full-terminal genotype diversity rows. Prices are advisory only.
// Rolling mode covers successive pattern batches and retains one violation
// per width range. Legacy mode keeps one winner for seed zero and extra
// prefixes for other seeds. Bank intake reconstructs every proposed debit.
bool discover_growth(topology_bound_input, const double* prices, size_t columns, uint64_t pass,
                     uint64_t width, uint64_t starts, uint64_t seed, memory_budget&, topology_bound_meter&,
                     wide_recipe&, growth_report&, error&, bool rolling = false) noexcept;

// Substitute one cheapest pattern into a paid support, with and without a
// deletion. The cap counts distinct new rows, before any caller-side merge.
bool exchange_growth(topology_bound_input, const double* prices, size_t columns, const wide_recipe& rows,
                     uint64_t pass, uint64_t limit, memory_budget&, topology_bound_meter&, wide_recipe&,
                     growth_report&, error&, size_t probe_limit = 0,
                     regrowth_options regrow = {}) noexcept;

// Extend or substitute one site in each checked projection, then keep
// refining the partition even across a losing edit. The optional target
// has one excess per original site. Its prices affect nomination only.
struct width_report;
// Search-only observations of the append-only operand bank. Each boundary
// separates two complement calls. Keep the latest 31 and pool older rows
// (including a restored bank) into a single cohort.
struct operand_history {
  static constexpr size_t capacity = 31;
  size_t end[capacity]{}, count{};
  void observe(size_t rows) noexcept;
};

// Lower rank is better. Compare historical participation against the same
// single-operand slack on the same eligible unpaid interaction endpoints.
double operand_priority(double slack, unsigned degree, unsigned cohorts, bool historical) noexcept;
uint64_t mutation_pass(uint64_t pass, const width_report*) noexcept;
constexpr bool mutation_probe(size_t width, size_t start, size_t parent, size_t trial,
                              uint64_t pass, bool staggered) noexcept {
  if (width == start + 1 || width == 32) return true;
  if (!staggered || width < 24) return width % 8 == 0;
  // Rotate one late intermediate census across adjacent parents and
  // rounds. Avoid spending this slot twice at the mandatory first edit.
  const size_t first = start < 26 ? 27 : start + 2;
  return first < 32 && width == first + (parent + trial + pass) % (32 - first);
}
bool mutate_operands(topology_bound_input, const double* prices, const uint32_t* target,
                     const wide_recipe& parents, uint64_t pass, size_t limit, memory_budget&,
                     topology_bound_meter&, wide_recipe& candidates, uint64_t& mutations,
                     error&, width_report* = nullptr, size_t partner_pairs = 0) noexcept;
} // namespace matsen::larch3::topology_receipt_detail
