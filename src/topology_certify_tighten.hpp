#pragma once

#include "topology_certify_counter.hpp"

namespace matsen::larch3::topology_receipt_detail {

// Price a slice of the checked bank. Every nonzero potential is the
// absolute all-terminal floor on that support, before network search.
bool tighten_networks(topology_bound_input, hybrid_bank&, wide_recipe&, size_t first,
                      const buffer<uint64_t>& potential, const counter_points&, wide_job&,
                      memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
