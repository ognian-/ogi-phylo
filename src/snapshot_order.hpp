#pragma once

#include <ogi_phylo/base.hpp>

namespace ogi_phylo::snapshot_detail {

struct order_metrics {
  uint64_t calls{}, passes{}, comparisons{};
  uint64_t primary_writes{}, auxiliary_writes{}, copyback_writes{}, workspace_bytes{};
};

namespace order_detail {
inline void add(uint64_t& target, uint64_t amount = 1) noexcept {
  target = amount > __UINT64_MAX__ - target ? __UINT64_MAX__ : target + amount;
}
inline size_t smaller(size_t a, size_t b) noexcept { return a < b ? a : b; }
}  // namespace order_detail

// Allocation-free snapshot-local ordering of opaque IDs. compare(a,b,order,err)
// supplies an exact, consistent total preorder; its false result stops sorting
// immediately and propagates its error. Neither numeric IDs nor their hashes
// break semantic ties. No borrowed pointer or sorter state survives this call.
//
// A positive count requires count valid uint64_t objects at ids. For count>1,
// scratch_count must be at least count, and the first count scratch objects
// must be disjoint from ids. Only that required prefix of scratch is touched;
// unused capacity is ignored. The touched ranges must be aligned and have
// representable byte lengths/endpoints. These checks precede all reads, writes
// and comparator calls. Zero/singleton inputs need no scratch or comparisons.
//
// Fixed bottom-up passes alternate between the primary and auxiliary arrays;
// an odd number of passes requires a final copy back to ids. Equal merge keys
// take the left entry, without imposing a public snapshot stability contract.
// On comparator failure either private array may already be partly modified:
// the caller must discard both rather than publish or retry their partial order.
//
// Metrics reset per invocation. calls includes trivial/invalid calls, passes
// counts STARTED passes, and comparisons includes the failed callback, if any.
// Array writes include merged tails, exclude local temporaries/initialization,
// and are counted even on partial failure. primary_writes INCLUDES the final
// copyback_writes subset; total movement is primary_writes+auxiliary_writes.
// workspace_bytes is count*sizeof(uint64_t) only after valid count>1 spans,
// not an allocation or the caller's unused capacity. Counters saturate rather
// than changing sort success, and memory_budget copy accounting is untouched.
template<class Compare>
bool merge_ids(uint64_t* ids, size_t count, uint64_t* scratch, size_t scratch_count,
               order_metrics& metrics, Compare compare, error& err) noexcept {
  metrics = {}; metrics.calls = 1;
  uint64_t bytes{};
  if (!checked_mul(uint64_t(count), sizeof(uint64_t), bytes) || bytes > __SIZE_MAX__ || bytes > __UINTPTR_MAX__)
    return fail(err, errc::overflow, 0, "snapshot ordering span size overflow");
  if (!count) return true;
  if (!ids) return fail(err, errc::invalid_graph, 0, "missing snapshot ordering IDs");
  const auto primary_begin = reinterpret_cast<uintptr_t>(ids);
  if (primary_begin % alignof(uint64_t))
    return fail(err, errc::invalid_graph, 0, "unaligned snapshot ordering IDs");
  if (bytes > __UINTPTR_MAX__ - primary_begin)
    return fail(err, errc::overflow, 0, "snapshot ordering ID endpoint overflow");
  if (count == 1) return true;
  if (!scratch || scratch_count < count)
    return fail(err, errc::invalid_graph, 0, "insufficient snapshot ordering scratch");
  const auto auxiliary_begin = reinterpret_cast<uintptr_t>(scratch);
  if (auxiliary_begin % alignof(uint64_t))
    return fail(err, errc::invalid_graph, 0, "unaligned snapshot ordering scratch");
  if (bytes > __UINTPTR_MAX__ - auxiliary_begin)
    return fail(err, errc::overflow, 0, "snapshot ordering scratch endpoint overflow");
  const auto primary_end = primary_begin + uintptr_t(bytes);
  const auto auxiliary_end = auxiliary_begin + uintptr_t(bytes);
  if (primary_begin < auxiliary_end && auxiliary_begin < primary_end)
    return fail(err, errc::invalid_graph, 0, "overlapping snapshot ordering spans");
  metrics.workspace_bytes = bytes;

  auto* source = ids;
  auto* destination = scratch;
  for (size_t width = 1;;) {
    order_detail::add(metrics.passes);
    auto& writes = destination == ids ? metrics.primary_writes : metrics.auxiliary_writes;
    for (size_t begin = 0; begin < count;) {
      const auto middle = begin + order_detail::smaller(width, count - begin);
      const auto end = middle + order_detail::smaller(width, count - middle);
      auto left = begin, right = middle, written = begin;
      while (left < middle && right < end) {
        int compared{};
        order_detail::add(metrics.comparisons);
        if (!compare(source[left], source[right], compared, err)) {
          order_detail::add(writes, uint64_t(written - begin));
          return false;
        }
        destination[written++] = compared <= 0 ? source[left++] : source[right++];
      }
      while (left < middle) destination[written++] = source[left++];
      while (right < end) destination[written++] = source[right++];
      order_detail::add(writes, uint64_t(written - begin));
      begin = end;
    }
    source = destination;
    destination = source == ids ? scratch : ids;
    // width+width would be unsafe near SIZE_MAX; the final pass is already
    // complete when doubling would reach/exceed count.
    if (width >= count - width) break;
    width += width;
  }
  if (source != ids) {
    for (size_t i = 0; i < count; ++i) ids[i] = source[i];
    order_detail::add(metrics.primary_writes, uint64_t(count));
    order_detail::add(metrics.copyback_writes, uint64_t(count));
  }
  return true;
}

}  // namespace ogi_phylo::snapshot_detail
