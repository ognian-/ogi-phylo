#pragma once
#include <ogi_phylo/rs_local_prepared_refinement.hpp>

namespace ogi_phylo::rs_local_prepared_detail {
struct state;
inline constexpr uint64_t terminal_cells=96;
void destroy(state*&) noexcept;
}
