#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen {

struct topology_attachment_result {
  uint64_t lower{};
  size_t components{}, visits{};
  bool capped{};
};

// Sorted unique packed terminal words, including the reference. Reconstruct
// components from unit distances. The absolute floor includes distinct-1.
// At most 512 words and eight components enter the chart. The hidden count
// saturates at eleven. A local visit cap weakens the unfinished case to one
// hidden word. A work or memory stop returns false and publishes nothing.
bool topology_attachment_floor(const uint64_t* rows, size_t count, size_t width,
                               memory_budget&, topology_bound_meter&, topology_attachment_result&,
                               error&, size_t visits = 30000) noexcept;

} // namespace matsen
