#pragma once

#include "topology_certify_counter.hpp"

namespace matsen::larch3::topology_receipt_detail {

// Price a slice of the checked bank. Every nonzero potential is the
// absolute all-terminal floor on that support, before network search.
bool tighten_networks(topology_bound_input, hybrid_bank&, wide_recipe&, size_t first,
                      const buffer<uint64_t>& potential, const counter_points&, wide_job&,
                      memory_budget&, topology_bound_meter&, error&) noexcept;

struct network_limits {
  size_t width{16}, screens{96}, probes{24}, keep{12};
  uint64_t probe_work{2'000'000};
};
struct network_report {
  uint64_t candidates{}, screened{}, probes{}, capped{}, added{}, raised{}, hits{}, aliases{};
};

// Propose stronger rows without modifying any existing premise, rounded
// dependency or multiplier. Supplementary supports are one-based sorted
// unit labels on an is_projection primitive. Their quoted prices are hints.
// The caller shifts any old cut selections and rechecks every appended row.
bool reprice_networks(topology_bound_input, const topology_weighted_bank&, const hybrid_repack&,
                      const counter_points&, wide_recipe&, uint64_t pass, network_limits,
                      network_report&, memory_budget&, topology_bound_meter&, error&,
                      const wide_recipe* offers = nullptr) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
