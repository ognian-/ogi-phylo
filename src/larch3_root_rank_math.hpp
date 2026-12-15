#pragma once

#include "larch3_root_rank.hpp"

namespace matsen::larch3::root_detail {
// rank_spectrum reports numerical inertia above this fraction of the
// largest absolute eigenvalue. The modular field is the exact rank over Q.
// participation and stable rank use squared singular values. largest is
// the leading fraction of squared Frobenius energy. All three are rounded
// to the nearest millionth. These are diagnostics, never score bounds.
inline constexpr double rank_relative_tolerance = 1e-10;
} // namespace matsen::larch3::root_detail
