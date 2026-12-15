#pragma once

#include "larch3_plateau_exchange.hpp"
#include "larch3_plateau_pairs.hpp"

// The marked and unrestricted exchange solvers have the same physical
// input requirements and must pass the same whole-tree publication checks.
namespace matsen::larch3::plateau::exchange_io {
using plateau_detail::meter;
bool read(const char*, graph&, memory_budget&, meter&) noexcept;
bool ranked(const graph&, buffer<uint64_t>& leaves, meter&) noexcept;
bool matching(const graph&, const buffer<uint64_t>& leaves, const graph&,
              buffer<uint64_t>& ids, memory_budget&, meter&) noexcept;
bool save(const plateau_detail::tree&, const buffer<uint64_t>& leaves,
          const buffer<plateau_detail::layout_node>&, const buffer<uint64_t>& children,
          const char* output, uint64_t expected, uint64_t expected_ua, exchange_result&,
          meter&, memory_budget& scratch, memory_budget& staging, memory_budget& destination) noexcept;
} // namespace matsen::larch3::plateau::exchange_io
