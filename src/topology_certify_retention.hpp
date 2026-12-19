#pragma once

#include "topology_certify_counter.hpp"

namespace matsen::larch3::topology_receipt_detail {

#ifdef LARCH3_RESEARCH_CONTROLS
// ACTIVE1 is an advisory subset of a fully reconstructed, immutable BANK1.
// Every coordinate is a zero-based full-bank row ordinal, primitives first.
bool load_retention(wide_job&, buffer<uint8_t>& keep, topology_bound_meter&, error&) noexcept;
bool save_retention(wide_job&, const buffer<uint8_t>& keep, topology_bound_meter&, error&) noexcept;
#endif

bool close_retention(const wide_recipe&, buffer<uint8_t>& keep, wide_job&, topology_bound_meter&,
                     error&) noexcept;

// Include warm and degenerate basic rows before closing cut dependencies.
bool protect_restart(const wide_recipe&, const buffer<hybrid_basis_index>&, buffer<uint8_t>& keep,
                     wide_job&, topology_bound_meter&, error&) noexcept;

// Replace the current set with latest and incumbent supports, full basic
// decisions including degenerate ones, and all their primitive ingredients.
bool retain_rows(const wide_recipe&, const hybrid_carry&, const buffer<topology_weight_selection>& best,
                 buffer<uint8_t>& keep, wide_job&, topology_bound_meter&, error&) noexcept;

// Before filtering, restore every dormant exclusion of any live POINTS2
// challenger. With numerical prices, restore a capped set of LP violations.
bool restore_rows(const hybrid_bank&, const wide_recipe&, const counter_points&, const hybrid_repack*,
                  buffer<uint8_t>& keep, wide_job&, memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
