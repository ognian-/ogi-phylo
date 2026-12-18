#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::larch3::topology_receipt_detail {

// Each lease is granted from the parent's remaining budget. Debit the
// work already done even if a deadline or cancellation arrived during
// the operation. A caller may recover a local deadline and keep going.
inline bool settle_lease(topology_bound_meter& parent, const topology_bound_meter& lease) noexcept {
  if (parent.used > parent.limit || lease.used > parent.limit - parent.used) {
    parent.stop = topology_bound_stop::work_limit;
    return false;
  }
  parent.used += lease.used;
  return parent.take(0);
}

} // namespace matsen::larch3::topology_receipt_detail
