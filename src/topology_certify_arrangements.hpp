#pragma once

#include "topology_certify_near_floor.hpp"

namespace matsen {

struct topology_arrangement_case {
  size_t offset{}, count{};
};

struct topology_arrangement_limits {
  size_t cases{256}, mask_words{1'000'000}, clone_assignments{64};
  topology_near_floor_limits connector{};
};

// Every topology attaining the assumed projection scores and obeying the
// incoming scope belongs to at least one of the case scopes. Case scopes
// deliberately leave unforced zero-cost refinements open.
struct topology_arrangement_cover {
  buffer<topology_arrangement_case> cases;
  buffer<uint64_t> masks, required, forbidden;
  size_t names{}, mask_words{}, crossed{};
  bool complete{}, relaxed{}, capped{};

  explicit topology_arrangement_cover(memory_budget& m) noexcept
      : cases{m}, masks{m}, required{m}, forbidden{m} {}

  topology_network_scope scope(size_t i) const noexcept {
    const auto& row = cases[i];
    return {row.count ? masks.data() + row.offset : nullptr, forbidden.data(),
            row.count, forbidden.size() / mask_words};
  }
};

// The floor and assumed exact score refer to this projected block on the
// request's fixed named axis. Larger clone assignment sets can be relaxed
// to their fixed positive cuts. A capped cover cannot authorize exclusion.
bool cover_topology_arrangements(const topology_counted_block&, size_t width, uint64_t checked_floor,
                                 uint64_t score, topology_network_scope, memory_budget&,
                                 topology_bound_meter&, topology_arrangement_cover&,
                                 topology_near_floor_report&, error&,
                                 topology_arrangement_limits = {}) noexcept;

// Both inputs must use the same named observations and parent scope. The
// caller keeps their checked projection and score assumptions attached.
// One surviving case is a scaffold to price, never a topology witness.
bool join_topology_arrangements(const topology_arrangement_cover&, const topology_arrangement_cover&,
                                 memory_budget&, topology_bound_meter&, topology_arrangement_cover&,
                                 error&, topology_arrangement_limits = {}) noexcept;

} // namespace matsen
