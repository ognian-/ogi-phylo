#pragma once

#include <ogi_phylo/rs_context.hpp>

namespace ogi_phylo::larch3::detail {

// Shared compiled cardinality/named-clade selector. The caller supplies the
// unavailable cut sentinel and cumulative work counters. Borrows the ready
// fixed carrier/name only for this call; publication and budgets stay local.
bool select_part_anchor(const rs_fold& carrier,uint64_t leaves,const byte_view* descendant,
    const rs_context_limits& limits,uint64_t& cut,uint64_t& work,uint64_t& selector_work,
    bool& cancelled,bool joint,error& err) noexcept;

} // namespace ogi_phylo::larch3::detail
