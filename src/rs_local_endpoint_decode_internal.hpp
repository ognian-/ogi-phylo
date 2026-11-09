#pragma once
#include "rs_context_internal.hpp"
#include "rs_materialize_internal.hpp"

namespace ogi_phylo::rs_local_endpoint_detail {
// Exact ordered binary key decoder. Members are sorted canonical leaf ranks;
// words are preorder (0,rank) leaves or (1,0) internal nodes. Child0 precedes
// child1. No source/form IDs or borrowed key pointers enter the output.
// The caller constructs OUT with MEMORY and keeps all output private until
// true; false may leave a destructible partial tree. Inputs borrow this call.
bool decode_key(ogi::span<const uint64_t> words,ogi::span<const uint64_t> members,
    rs_materialize_detail::tree& out,memory_budget& memory,rs_context_limits,
    uint64_t& work,bool& cancelled,error&) noexcept;
// Frozen conservative bound, not actual WORK: 16n+8(n-1)+
// m*(ceil_log2(max(m,2))+4)+32. Rejects nonbinary dimensions/overflow.
bool decode_work_bound(uint64_t nodes,uint64_t leaves,uint64_t& bound,error&) noexcept;
} // namespace ogi_phylo::rs_local_endpoint_detail
