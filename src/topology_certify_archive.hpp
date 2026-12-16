#pragma once

#include "topology_certify_counter.hpp"

namespace matsen::larch3::topology_receipt_detail {

// DORMANT1 supplies site sets only. Recover each debit from named leaves
// and reference, check every exact challenger, then price the surviving
// proposals. The caller must materialize the output as diversity primitives
// and replay the new packing before awarding any certificate credit.
bool separate_archive(topology_bound_input input, const counter_points& points, const hybrid_repack& opt,
                      const hybrid_bank& bank, wide_recipe& batch, wide_job& job, memory_budget& memory,
                      topology_bound_meter& work, error& err) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
