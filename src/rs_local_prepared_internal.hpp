#pragma once
#include <larch3/rs_local_prepared_refinement.hpp>

namespace matsen::rs_local_prepared_detail {
struct state;
inline constexpr uint64_t terminal_cells=96;
void destroy(state*&) noexcept;
}
