#pragma once
#include "rs_context_internal.hpp"

namespace ogi_phylo::rs_context_detail {
// Synchronous construction-only view. The round owns the exact immutable
// carrier pin and these helper-produced rows; no public caller supplies them.
// Language unions do not mutate this support. A carrier change retires it.
struct selected_context_view {
  const rs_fold* carrier{};
  const uint64_t* cuts{};size_t count{};
  const rs_context_row* rows{};const cost_row* free_parent{};
  uint64_t classes{};
};
}
