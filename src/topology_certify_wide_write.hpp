#pragma once

#include "topology_certify_wide_recipe.hpp"

#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3::topology_receipt_detail {

struct claim;

// Write one tentative v5 frame named S from a decoded v2/v3/v5 premise.
// 'extra' uses the packing denominator. The caller must discard any failed
// prefix and independently replay a successful frame before publication.
bool write_widened(ogi::io::byte_sink, const frame&, const claim&, const wide_recipe&, const hybrid_packing&,
                   unsigned prime, uint64_t extra, memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
