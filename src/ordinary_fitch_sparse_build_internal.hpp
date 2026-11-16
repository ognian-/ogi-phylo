#pragma once

#include "working_fitch_sparse_internal.hpp"
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo {
class working_tree;
struct working_fitch_metrics;
struct working_fitch_index_metrics;
namespace working_fitch_detail {

// Private event-only construction for an already validated, restored concrete
// ordinary-Fitch tree. ORDER is exact parent-before-child order, UA at row0;
// DENSE[id] is its row+1, or zero outside that order. SITES contains the complete
// increasing original leaf/UA event coordinates. All borrows remain immutable
// for the call. Raw ambiguous-observation admission belongs to the caller;
// concrete genome projection must not be represented as ambiguous-leaf support.
//
// SUPPORT is fresh and uses MEMORY, distinct from WORK and SOURCE. ROW_COSTS
// already has at least ORDER.size() live objects in that private provider. Its
// first ORDER.size() values become exact sums of LOCAL increments; row0 is UA.
// The supplied row capacity includes the caller's existing virtual/growth plan.
// No owner or capacity policy is introduced here.
//
// Scratch is one O(SITES.size()) stamped accumulator and a touched-site list,
// never a node/site plane. Only leaf genome events and nonreference child output
// masks cause numerical reductions. Hidden support deviations remain retained
// even when a row's output mask is reference. Cell counters report this actual
// sparse work. Failure resets this private support, retaining paid counters and
// provider history; row-cost prefixes are then unconsumable. No index epoch or
// ready/publication flag is acquired. Caller owns those final gates.
// RETAINED_LEAVES is only the zero-rebase path: caller has freshly initialized
// current row metadata and transferred complete immutable leaf buffers under
// the exact same site/reference basis. Internal/UA rows remain empty and use
// the identical recurrence below; no original genome cursor is replayed.
bool build_sparse_event_baseline(sparse_support&,const working_tree&,
    ogi::span<const uint64_t> parent_before_child_order,
    ogi::span<const uint64_t> stable_id_to_row_plus_one,
    ogi::span<const int32_t> sorted_active_sites,size_t row_capacity,
    memory_budget&,buffer<uint64_t>& row_costs,working_fitch_metrics&,
    working_fitch_index_metrics&,error&,ogi::stop_token={},bool retained_leaves=false) noexcept;

} // namespace working_fitch_detail
} // namespace ogi_phylo
