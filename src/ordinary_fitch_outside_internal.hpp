#pragma once

#include "working_fitch_sparse_internal.hpp"
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo {
struct working_fitch_index_metrics;
namespace working_fitch_detail {

// Lane-private masks for ONE immutable baseline binding. No Source-specific
// removal forest or cost allowance is owned here. The caller MUST invalidate
// on every bind/rebind/retirement, including identical pointers/epoch values.
// Parent entries are NODE IDs; DENSE[node] is row+1 or0. Row0 is the fixed UA.
// The provider outlives this owner; support/maps remain immutable during a bind.
class baseline_outside_cache {
  struct slot {uint64_t generation{},row{},site{};uint8_t mask{};};
  static constexpr size_t slot_limit=16384;
  memory_budget* memory_{};
  buffer<slot> slots_{};
  buffer<uint64_t> path_{};
  uint64_t generation_{1},workspace_{};
  const sparse_support* basis_{};
  const uint64_t* parents_{};
  const uint64_t* dense_{};
  size_t parent_count_{},dense_count_{};
 public:
  baseline_outside_cache() noexcept=default;
  explicit baseline_outside_cache(memory_budget& memory) noexcept
    :memory_{&memory},slots_{memory,true},path_{memory,true}{}
  baseline_outside_cache(baseline_outside_cache&&) noexcept=default;
  baseline_outside_cache& operator=(baseline_outside_cache&&) noexcept=default;
  baseline_outside_cache(const baseline_outside_cache&)=delete;
  baseline_outside_cache& operator=(const baseline_outside_cache&)=delete;
  // Retains owned capacities, withdraws every cached key and basis borrow.
  void invalidate() noexcept;
  uint64_t payload_bytes() const noexcept;
  // Explicit payload envelope since invalidate, including actual old/new
  // allocation overlap. The provider separately observes allocation headers.
  uint64_t workspace_bytes() const noexcept {return workspace_;}
  // U(row) is the parent-side optimum at the parent after excluding row.
  // Root-child U is the actual fixed-UA mask. Row0 explicitly returns that
  // same anchor; it is not an outside component for the UA. Misses walk a
  // bounded iterative ancestor path, with collision-safe full-key lookup.
  // Output changes only on success. Paid metrics/provider histories survive
  // refusal/cancellation; no fallback, owner publication or cap refill occurs.
  bool mask(const sparse_support&,ogi::span<const uint64_t> parent_node_ids,
      ogi::span<const uint64_t> node_to_row,uint64_t row,uint64_t site,
      working_fitch_index_metrics&,uint8_t&,error&,ogi::stop_token={}) noexcept;
};

} // namespace working_fitch_detail
} // namespace ogi_phylo
