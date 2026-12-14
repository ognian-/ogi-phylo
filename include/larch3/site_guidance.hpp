#pragma once

#include <larch3/base.hpp>

namespace matsen {

// A borrowed ranking hint on original, one-based reference coordinates.
// This view never changes admissibility, scores or proof obligations.
struct site_guidance {
  const uint32_t* values{};
  size_t sites{};

  bool active() const noexcept { return values && sites; }

  uint32_t priority(uint64_t site) const noexcept {
    return values && site && site <= sites ? values[site-1] : 0;
  }
};

} // namespace matsen
