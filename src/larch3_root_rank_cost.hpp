#pragma once

#include <stdint.h>

namespace ogi::io { class json_writer; }

namespace matsen::larch3::root_detail {
struct problem;

// Structural projections before any Fitch join. Counts saturate at
// UINT64_MAX. Root bit lengths keep their scale beyond that threshold.
struct rank_cost {
  uint64_t slots{}, branching{}, marked_slots{}, max_arity{}, max_fan{}, height{};
  uint64_t local_products{}, local_wide{};
  uint64_t observed_products{}, observed_width{};
  uint64_t exchange_products{}, exchange_width{}, exchange_wide{};
  uint64_t degree2_products{}, degree2_width{};
  uint64_t wide_products{}, wide_width{};
  uint64_t observed_bits{}, exchange_bits{}, degree2_bits{}, wide_bits{}, work{};
};

bool rank_structure(problem&, rank_cost&) noexcept;
void rank_cost_fields(ogi::io::json_writer&, const rank_cost&) noexcept;
} // namespace matsen::larch3::root_detail
