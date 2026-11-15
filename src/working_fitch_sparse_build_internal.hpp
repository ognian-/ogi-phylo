#pragma once
#include "working_fitch_sparse_internal.hpp"
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo {
class working_tree;
struct working_fitch_index_metrics;
namespace working_fitch_detail {
// Private synchronous construction from the caller's already validated exact
// active-node order (UA first) and increasing original active-site positions.
// ROW_CAPACITY is the caller's existing retained/graft allowance, never grown
// here. Only O(nodes+active_sites) temporary metadata is made; no DP is done.
// MEMORY is the support's stable provider and is distinct from WORK/SOURCE.
// A fresh support is required. Failure retires only this private construction;
// paid provider allocation/copy peaks and the metrics prefix remain observable.
bool initialize_sparse_direct(sparse_support&,const working_tree&,
    ogi::span<const uint64_t> exact_order,ogi::span<const int32_t> active_sites,
    size_t row_capacity,memory_budget&,working_fitch_index_metrics&,error&,
    ogi::stop_token={}) noexcept;

// SITE is an index in ACTIVE_SITES, not an original genomic position. The
// caller supplies the exact tiled result: no reduction, fixed-UA inference or
// singleton restriction is applied to its output mask. append checks all cell
// bounds, stores hidden support deviations, skips only exact defaults, and
// advances its ordered cursor even for skipped defaults. On refusal the row
// and cursor are unchanged. Its own provider records actual retained copies.
inline bool capture_sparse_direct(sparse_support& support,uint64_t row,uint64_t site,
    const uint64_t counts[4],uint64_t degree,uint8_t mask,uint64_t cost,
    uint8_t reference,bool leaf,memory_budget& memory,error& err) noexcept {
  (void)memory;
  if(!counts||row>=support.row_capacity()||site>=support.site_count())
    return fail(err,errc::invalid_graph,row,"direct sparse Fitch capture index or support is invalid");
  const auto* current=support.row_at(size_t(row));
  if(!current||current->degree!=degree||current->leaf!=leaf||support.reference(size_t(site))!=reference)
    return fail(err,errc::invalid_graph,row,"direct sparse Fitch capture metadata differs from its prepared row");
  sparse_entry entry{};entry.row=row;entry.cell.site=site;entry.cell.mask=mask;entry.cell.cost=cost;
  for(unsigned base=0;base<4;++base)entry.cell.counts[base]=counts[base];
  return support.append(entry,err);
}
} // namespace working_fitch_detail
} // namespace ogi_phylo
