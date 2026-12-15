#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::larch3 {

// Original coordinates are one-based and strictly increasing inside a
// block. Unused slots are zero. Blocks are disjoint, ordered by first site.
struct shape_block {
  uint64_t sites[3]{}, count{}, cells[3]{};
};

// The three anchors a<b<c are zero-based bytewise named tip ranks.
// Shape indices 0,1,2 denote ab|c, ac|b, bc|a respectively. Keep the
// anchors individually, then add the first named rank of each uncovered
// projected genotype in rank order, up to seven named tips in total.
// The reference UA is always a separate fixed ancestor.
struct shape_panel {
  static constexpr size_t capacity = 64;
  uint64_t anchors[3]{}, count{}, singleton{}, independent{}, totals[3]{}, lower{}, preferred{};
  shape_block blocks[capacity]{};
};

// Discovery is advisory. A successful empty panel means no proposal.
// On failure the output is cleared. Costs include the fixed UA once.
bool propose_shape_panel(topology_bound_input, memory_budget&, topology_bound_meter&,
                         shape_panel&, error&) noexcept;
bool propose_shape_panel(const char* founder, memory_budget&, topology_bound_meter&,
                         shape_panel&, error&, ogi::sha256_digest* observations = nullptr,
                         ogi::sha256_digest* reference = nullptr) noexcept;

// Price an explicitly selected panel, replacing all quoted costs. Cells
// include at least the singleton sum for their original columns. Totals
// and independent include the singleton floors on all unused columns.
bool price_shape_panel(topology_bound_input, memory_budget&, topology_bound_meter&,
                       shape_panel&, error&) noexcept;

bool verify_shape_panel(topology_bound_input, const shape_panel&, memory_budget&,
                        topology_bound_meter&, error&) noexcept;
bool verify_shape_founder(const char* founder, const ogi::sha256_digest& observations,
                          const ogi::sha256_digest& reference, const shape_panel&,
                          memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3
