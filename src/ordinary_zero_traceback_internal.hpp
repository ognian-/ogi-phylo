#pragma once

#include <ogi_phylo/spr.hpp>
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo::working_fitch_detail {struct sparse_publication_view;}

namespace ogi_phylo::ordinary_zero_traceback_detail {
struct trace_metrics {
  uint64_t work{},copy_bytes{},total_ns{};
  uint64_t nodes{},edges{},support_records{},assignment_records{},parent_lookups{};
  uint64_t edge_differences{},zero_internal_children{},protected_zero_children{};
  uint64_t total{},ua_score{},epoch{},provider_peak_bytes{},provider_current_bytes{};
  genome_work genome{};
  bool attempted{},completed{},cancelled{};
};

// Shared with contraction preflight. Ordinary unconstrained topology only:
// protect leaves, either root and any sample/compatibility observation.
// Internal labels/annotations alone are not fixed clades; contraction must
// discard such removed-node metadata, never attach it to a different clade.
bool eligible_zero_internal_child(const working_tree&,uint64_t child) noexcept;

// Read-only synchronous trace over ONE freshly checked current publication
// view. Caller has admitted the immutable concrete ordinary source and joined
// all workers; TREE/index/providers stay live and unchanged until return.
// row_to_node has no parent-first promise, so topology is traversed afresh.
//
// SCRATCH is private/distinct from SOURCE and WORK and outlives CHILDREN. It
// funds temporary canonical shared genomes and the staged caller list; no
// graph is materialized. MAX_WORK is the caller's REMAINING cumulative
// publication allowance, not a new/refillable cap. Explicit helper loops are
// metered; existing genome-store internals have their own bounded storage and
// actual genome counters. Provider peaks include its prior retained history.
//
// CHILDREN is disjoint from all input borrows and changes only on success.
// All chosen edge differences must equal view TOTAL/UA before IDs become
// consumable. Failure retains paid counters but withdraws trace totals. No
// topology mutation, epoch transition, plateau or publication is authorized.
bool collect_zero_internal_children(const working_tree&,
    const working_fitch_detail::sparse_publication_view&,memory_budget& scratch,
    uint64_t max_work,buffer<uint64_t>& children,trace_metrics&,error&,
    ogi::stop_token={}) noexcept;
}
