#pragma once

#include "topology_certify_network.hpp"
#include "topology_certify_reprice.hpp"

namespace matsen::topology_certify_detail {

struct topology_pivot_limits {
  size_t checks{96};
  uint64_t rule_work{20'000'000};
  topology_network_limits connector{};
};

struct topology_pivot_result {
  topology_counted_block counted;
  buffer<uint64_t> required, forbidden;
  topology_network_scope_report network{};
  size_t block{SIZE_MAX}, words{}, checks{};
  uint64_t intrinsic{}, minimum{}, maximum{}, parent_lower{};
  bool available{}, rule{}, capped{}, parent_excluded{};

  explicit topology_pivot_result(memory_budget& m) noexcept
      : counted{m}, required{m, true}, forbidden{m, true} {}

  topology_reprice_scope scope() const noexcept {
    return {required.data(), words ? required.size() / words : 0,
            forbidden.data(), words ? forbidden.size() / words : 0};
  }
};

// Current and prior receipts use the same checked named axis and original
// block partition. The earlier floor exclusion only nominates a block and
// premise pool. Reprice the current score interval and independently check
// the pivot's exact intrinsic floor under each proposed core. A proved rule
// applies only when its required and forbidden literals are all satisfied.
bool discover_topology_pivot(const topology_reprice_input&, const topology_reprice_result& current,
                             const topology_reprice_result& prior, memory_budget&, topology_bound_meter&,
                             topology_pivot_result&, error&, topology_pivot_limits = {}) noexcept;

} // namespace matsen::topology_certify_detail
