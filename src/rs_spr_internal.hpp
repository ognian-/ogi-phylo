#pragma once
#include "rs_context_internal.hpp"
#include "rs_materialize_internal.hpp"
namespace ogi_phylo::rs_spr_detail {
struct cut_tree {
  rs_context_detail::fixed_tree pruned,residual;
  buffer<uint64_t> residual_index;
  uint64_t bridge{__UINT64_MAX__};
  explicit cut_tree(memory_budget& memory) noexcept
    :pruned{memory},residual{memory},residual_index{memory,true}{}
};
bool prepare_cut(const rs_context_detail::fixed_tree&,uint64_t local_cut,cut_tree&,rs_context_detail::meter&) noexcept;
// Identity uses cut=target=MAX. Otherwise IDs are original frozen source IDs.
// Pseudo-UA is a scoring boundary, never an emitted logical terminal.
bool snapshot(const rs_context_detail::fixed_tree&,uint64_t cut,uint64_t target,
              rs_materialize_detail::tree&,memory_budget&,rs_context_detail::meter&) noexcept;
} // namespace ogi_phylo::rs_spr_detail
