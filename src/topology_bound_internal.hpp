#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::topology_bound_detail {

// The active original column with consecutive nonempty state bitsets.
// Bitsets have the same supplied word width, including one reference-UA bit.
struct partition {
  uint64_t site{};
  const uint64_t* states{};
  uint64_t smallest_state{};
  uint8_t count{};
};

bool incompatible(const partition&, const partition&, size_t words,
                  topology_bound_meter&, bool& answer) noexcept;
bool cover(const partition*, size_t count, size_t words, memory_budget&, topology_bound_meter&,
           topology_bound_certificate&, topology_bound_report&, error&) noexcept;

} // namespace matsen::topology_bound_detail
