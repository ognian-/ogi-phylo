#pragma once
#include "rs_context_internal.hpp"
#include "rs_materialize_internal.hpp"

namespace ogi_phylo::rs_local_endpoint_detail {
bool graft(const rs_context_detail::fixed_tree&,const rs_materialize_detail::tree&,uint64_t,
    rs_materialize_detail::tree&,memory_budget&,rs_context_limits,uint64_t&,bool&,error&) noexcept;
}
