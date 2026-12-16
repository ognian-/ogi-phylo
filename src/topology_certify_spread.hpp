#pragma once

#include "topology_certify_wide_recipe.hpp"

namespace matsen::larch3::topology_receipt_detail {

// An advisory game over the last three passes. Only original site coordinates
// circulate here. Occurrence prices have no role in a shared shape.
struct spread_bank {
  static constexpr size_t capacity = 6;
  struct margins {
    double gap[capacity]{};
    bool used{};
  };
  buffer<double> points, reply;
  buffer<margins> proposals;
  size_t count{}, cursor{}, sites{};
  uint64_t transfers{}, votes{}, complementary{};
  explicit spread_bank(memory_budget& m) noexcept : points{m, true}, reply{m, true}, proposals{m, true} {}

  // Bank rows and columns come from the already reconstructed hybrid model.
  // A pair of new vectors replaces the oldest pair, retaining previous turns.
  bool begin(topology_bound_input, const hybrid_bank&, const buffer<double>& prices, uint64_t turn,
             memory_budget&, topology_bound_meter&, error&) noexcept;
  const double* spread() const noexcept { return points.data() + ((cursor + capacity - 1) % capacity) * sites; }
  bool observe(const wide_recipe&, const buffer<unsigned>& debits, topology_bound_meter&,
               error&) noexcept;
  bool respond(topology_bound_meter&, error&) noexcept;
};

} // namespace matsen::larch3::topology_receipt_detail
