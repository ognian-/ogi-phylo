#pragma once
#include <ogi_phylo/base.hpp>

namespace ogi_phylo::rs_sort_detail {
using compare_ids=bool(*)(void*,uint64_t,uint64_t,int&,error&) noexcept;
// Allocation-free in-place ID ordering. Records stay fixed; the caller owns
// the comparator's work/error policy and any partially reordered snapshot.
bool sort_ids(uint64_t*,size_t,compare_ids,void*,error&) noexcept;
} // namespace ogi_phylo::rs_sort_detail
