#pragma once

#include "rs_context_internal.hpp"

namespace ogi_phylo::rs_context_detail {

struct selected_context_metrics {
  uint64_t work{},tiles{},node_class_cells{},edge_class_cells{},rows_completed{},copy_bytes{};
  bool cancelled{},prepared{};
};

// Construction only: caller pins one immutable fixed carrier and supplies
// initially empty, controller-funded output buffers and private scratch.
// Proper reachable cuts are unique fixed-form IDs; leaves are permitted.
// Rows/palettes are cut-major: cut ordinal * all global classes + class ID.
// Free parent outside excludes ONLY the original UA reference edge and is O,
// before transforming the selected incoming edge. Palettes OR mask-type bits
// 1<<(mask-1), not allowed-state bits. No scientific total or owner is published.
//
// Scratch is O(nodes*tile + nodes + cuts); retained output is O(cuts*classes).
// Allocations/zero-fill follow existing buffer/rs_limits policy; setup attempts,
// explicit loops/state operations and transfers consume this one work cap.
// tiles and inside/edge cells retain admitted failed prefixes. rows_completed
// counts completed captures, not a dense valid prefix on failure; use NO output
// unless prepared. Partial output allocation/storage may remain on refusal.
// copy_bytes counts completed explicit output captures only; caller records it
// on the controller once, including failure. Buffer-growth copies are separate
// existing budget observations, and no reported subset is an extra work debit.
bool prepare_selected_contexts(const rs_fold& immutable_carrier,
    const uint64_t* fixed_cuts,size_t cut_count,memory_budget& scratch,
    rs_context_limits,buffer<rs_context_row>& cut_major_rows,
    buffer<cost_row>& free_parent_outside,buffer<uint16_t>& observed_mask_palettes,
    selected_context_metrics&,error&) noexcept;

} // namespace ogi_phylo::rs_context_detail
