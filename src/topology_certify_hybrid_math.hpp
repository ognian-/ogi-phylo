#pragma once

#include "topology_certify_weighted.hpp"

namespace matsen {

// A row denotes (a z)/divisor >= rhs/divisor. The primitive producer must
// establish its validity. Variables are nonnegative integers. Site excess
// occupies [0, sites), then observed genotype occurrences [sites, columns).
struct hybrid_coefficient {
  size_t column{};
  int64_t value{};
};

struct hybrid_inequality {
  size_t first{}, count{};
  uint64_t rhs{}, divisor{1};
};

struct hybrid_bank {
  size_t sites{}, columns{};
  uint64_t base{};
  buffer<hybrid_coefficient> coefficients;
  buffer<hybrid_inequality> rows;
  explicit hybrid_bank(memory_budget& m) noexcept : coefficients{m, true}, rows{m, true} {}
};

struct hybrid_multiplier {
  size_t row{};
  uint64_t multiplier{};
};

// Combine integer numerators, then round upwards after division. This appends
// one row; column order within each ingredient is immaterial. On long
// restores, check for increasing row IDs before allocating a duplicate mask.
bool append_hybrid_cut(hybrid_bank&, const hybrid_multiplier*, size_t count, uint64_t divisor,
                       memory_budget&, topology_bound_meter&, error&, bool try_ordered = false) noexcept;

struct hybrid_range {
  uint64_t low{}, high{};
};

// Sum the integer-scaled rows at positive masses. Prove that the
// minimum possible residual in this box strictly exceeds the budget.
bool exclude_hybrid_box(const hybrid_bank&, const hybrid_multiplier*, size_t count,
                        uint64_t denominator, const buffer<hybrid_range>&, uint64_t budget,
                        memory_budget&, topology_bound_meter&, error&) noexcept;

struct hybrid_packing {
  uint64_t numerator{}, denominator{}, lower{};
  // Integer numerators with the same denominator as the objective, ordered
  // by bank column and then one slack per selected row, in selection order.
  buffer<uint64_t> prices;
  explicit hybrid_packing(memory_budget& m) noexcept : prices{m, true} {}
};

// A selection weights its original row, including the row divisor. The
// arithmetic result is valid only on success. Exhaustion grants no bound.
bool check_hybrid_packing(const hybrid_bank&, topology_weight_slate_view, memory_budget&,
                          topology_bound_meter&, hybrid_packing&, error&) noexcept;

} // namespace matsen
