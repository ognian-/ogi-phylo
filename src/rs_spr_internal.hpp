#pragma once
#include "rs_context_internal.hpp"
#include "rs_materialize_internal.hpp"
#include <ogi_phylo/rs_spr.hpp>
namespace ogi_phylo::rs_spr_detail {
// Both indices name nearest PROPER protected ancestors. Exact clade bindings
// are owned/remapped by the caller; these Euler arrays belong to CURRENT tree.
bool preserves_clades(uint64_t a,uint64_t b,uint64_t cut,uint64_t target,
    const uint64_t* enter,const uint64_t* leave) noexcept;
// Existing SplitMix64/rejection stream, shared by locus selection/proposals
// and bounded local multistarts. Empty is invalid; singleton draws no word.
bool draw_ordinal(uint64_t& state,uint64_t bound,uint64_t& ordinal,uint64_t& draws,
    uint64_t& final_state,rs_context_detail::meter&) noexcept;
struct cut_tree {
  rs_context_detail::fixed_tree pruned,residual;
  buffer<uint64_t> residual_index;
  uint64_t bridge{__UINT64_MAX__};
  explicit cut_tree(memory_budget& memory) noexcept
    :pruned{memory},residual{memory},residual_index{memory,true}{}
};
bool prepare_cut(const rs_context_detail::fixed_tree&,uint64_t local_cut,cut_tree&,rs_context_detail::meter&) noexcept;
bool prepare_residual(const rs_context_detail::fixed_tree&,uint64_t local_cut,
    rs_context_detail::fixed_tree&,uint64_t& bridge,rs_context_detail::meter&) noexcept;
struct sweep_rank {uint64_t score{},cut{__UINT64_MAX__},target{__UINT64_MAX__};};
// Owns every numerical buffer across completed-batch yields. It retains no
// meter/error/token, checked row descriptor or borrowed source/tree view.
struct reuse_state {
  buffer<rs_context_detail::message> frozen,patched,incoming;
  buffer<rs_context_detail::cost_row> raw;
  buffer<uint64_t> totals,cuts,patch_index,path;
  rs_context_detail::fixed_tree residual;
  buffer<uint64_t> frozen_cache,frozen_outside_cache;
  buffer<ogi::uint16_t> frozen_small_cache,frozen_outside_small;
  uint64_t capacity{},cells{},next{},completed_batches{};
  bool prepared{},complete{},failed{};
  explicit reuse_state(memory_budget&) noexcept;
};
bool reuse_prepare(reuse_state&,const rs_context_detail::fixed_tree&,const buffer<uint64_t>&,
    const buffer<uint64_t>&,const rs_spr_limits&,memory_budget&,rs_context_detail::meter&,rs_spr_metrics&) noexcept;
bool reuse_advance(reuse_state&,const rs_fold&,const rs_context_detail::fixed_tree&,const buffer<uint64_t>&,
    const buffer<uint64_t>&,const rs_spr_limits&,memory_budget&,rs_context_detail::meter&,rs_spr_metrics&,
    sweep_rank&,uint64_t max_batches,rs_spr_execution_detail::context* =nullptr) noexcept;
bool reuse_search(const rs_fold&,const rs_context_detail::fixed_tree&,const buffer<uint64_t>& source_index,
    const buffer<uint64_t>& subtree,const rs_spr_limits&,memory_budget&,rs_context_detail::meter&,
    rs_spr_metrics&,sweep_rank&) noexcept;
// Identity uses cut=target=MAX. Otherwise IDs are original frozen source IDs.
// Pseudo-UA is a scoring boundary, never an emitted logical terminal.
bool snapshot(const rs_context_detail::fixed_tree&,uint64_t cut,uint64_t target,
              rs_materialize_detail::tree&,memory_budget&,rs_context_detail::meter&) noexcept;
// The caller owns reusable queue capacity; the same checked graft leaf serves
// repeated local moves without allocating one queue for every accepted step.
bool snapshot(const rs_context_detail::fixed_tree&,uint64_t cut,uint64_t target,
              rs_materialize_detail::tree&,buffer<uint64_t>& queue,rs_context_detail::meter&) noexcept;
} // namespace ogi_phylo::rs_spr_detail
