#pragma once
#include "rs_local_scaffold_internal.hpp"

namespace ogi_phylo::rs_local_scaffold_detail {
bool attached(const rs_context_detail::cost_row&,unsigned,uint64_t&,rs_context_detail::meter&) noexcept;
bool joined(const rs_context_detail::cost_row&,const rs_context_detail::cost_row&,
    rs_context_detail::cost_row&,rs_context_detail::meter&) noexcept;
bool weighted(uint64_t fixed,uint64_t open,uint64_t baseline,uint64_t weight,
    score&,rs_context_detail::meter&) noexcept;
}
