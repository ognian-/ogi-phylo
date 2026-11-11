#pragma once
#include "rs_context_internal.hpp"
#include "rs_materialize_internal.hpp"
#include <ogi_phylo/rs_local_refinement.hpp>
#include <ogi/interval.hpp>

namespace ogi_phylo::rs_local_start_detail {
struct metrics {
  uint64_t work{},next_rng{},draws{},edits{},required_groups{},copy_bytes{};
  bool completed{},cancelled{},duplicate_basis{};
};
// Borrowed exact local geometry only. Marks identify complete required clades;
// root is always a construction group. OUT uses SCRATCH; every bank is local-size.
bool construct(const rs_context_detail::fixed_tree&,ogi::span<const uint8_t> marks,
    rs_local_refinement_seed_kind,uint64_t seed,uint64_t depth,
    rs_materialize_detail::tree& out,memory_budget& scratch,rs_context_limits,metrics&,error&) noexcept;
}
