#pragma once

#include "rs_envelope_internal.hpp"

namespace ogi_phylo::rs_conditional_chart_detail::compact {
using rs_envelope_detail::message;
using rs_envelope_detail::meter;

// Both unit-edge boundaries are included. Each two-bit entry is relative to
// minimum; only offsets0..2 are valid, and the high32 bits remain zero.
struct transfer {uint64_t minimum{},offsets{};};
static_assert(sizeof(transfer)==16,"conditional transfer layout changed");

struct response_metrics {
  uint64_t fixed_node_class_cells{},basis_node_class_cells{};
  uint64_t encoding_work{},application_work{},encodes{},applications{};
};

// All outputs are staged, including when destination aliases a message input.
// Counter/WORK prefixes remain observable on failure; destination is unchanged.
bool leaf(const rs_fold&,uint64_t logical_leaf,uint64_t one_based_site,
    message&,meter&,uint64_t& cell_counter) noexcept;
bool binary(const message&,const message&,message&,meter&,uint64_t& cell_counter) noexcept;

// Four raw-top encodings, indexed by the forced hole-root state. Encoding adds
// the outgoing boundary edge exactly once and validates both boundary ranges.
bool encode(const message* four_forced_raw_top,transfer&,meter&,response_metrics&) noexcept;

// The transfer already includes the hole incoming and top outgoing edges.
// Only raw_child's minimizing states are needed by the checked unit ranges.
bool apply(const transfer&,const message& raw_child,message&,meter&,response_metrics&) noexcept;
} // namespace ogi_phylo::rs_conditional_chart_detail::compact
