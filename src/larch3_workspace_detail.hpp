#pragma once

#include <ogi/type_traits.hpp>
#include <stdint.h>

namespace ogi_phylo::larch3::detail {

// A slot reaching the terminal generation is quarantined rather than wrapping
// and resurrecting an old graph handle. Shared with focused private tests.
constexpr uint64_t next_graph_generation(uint64_t generation) noexcept {
  return generation == __UINT64_MAX__ ? generation : generation + 1;
}
constexpr bool graph_generation_reusable(uint64_t generation) noexcept {
  return generation != __UINT64_MAX__;
}

}  // namespace ogi_phylo::larch3::detail
