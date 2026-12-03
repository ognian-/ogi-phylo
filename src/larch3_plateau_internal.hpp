#pragma once

#include <stdint.h>

namespace matsen::larch3::plateau {

// Matches the established controller's deterministic private-worker seeds.
uint64_t worker_seed(uint64_t seed,uint64_t lane,uint64_t attempt) noexcept;

} // namespace matsen::larch3::plateau
