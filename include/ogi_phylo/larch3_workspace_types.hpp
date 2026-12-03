#pragma once

#include <stdint.h>

namespace ogi_phylo::larch3 {
class workspace;

// Application owners are independent of the command source/refinement graph.
// A handle never extends borrowed graph-view lifetimes and is workspace-local.
struct object_handle { uint32_t slot{__UINT32_MAX__}; uint64_t generation{}; const workspace* owner{}; };

struct resident_sample_budget {
  uint64_t limit_bytes{}, current_bytes{}, peak_bytes{}, scratch_peak_bytes{};
  uint64_t allocations{}, tracked_copy_bytes{};
};

}  // namespace ogi_phylo::larch3
