#pragma once
#include <ogi_phylo/rs_context.hpp>
namespace ogi_phylo::rs_context_detail {
// Exact logical members across carrier reindexing. No match is MAX; ambiguous
// matches fail. The caller decides whether a root/missing match is admissible.
bool remap_clade(const rs_fold& before,uint64_t cut,const rs_fold& after,uint64_t& mapped,
    rs_context_limits,uint64_t& work,bool& cancelled,error&) noexcept;
}
