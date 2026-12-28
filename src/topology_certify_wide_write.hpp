#pragma once

#include "topology_certify_wide_recipe.hpp"

#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3::topology_receipt_detail {

struct claim;

// In preorder. A leaf has positive count and refers to a slice of terms.
// A split has zero count and tests column <= cut before column > cut.
struct split_node {
  size_t column{};
  uint64_t cut{};
  size_t first{}, count{};
  uint64_t denominator{};
};
struct split_plan {
  buffer<split_node> nodes;
  buffer<hybrid_multiplier> terms;
  explicit split_plan(memory_budget& m) noexcept : nodes{m, true}, terms{m, true} {}
};

// Write one tentative v5 or v6 frame named S from a decoded v2/v3/v5 premise.
// 'extra' uses the packing denominator. The caller must discard any failed
// prefix and independently replay a successful frame before publication.
// With a tree, packing conveys only its integer endpoint, no residue.
// A compact continuation can retain the tested interaction operands
// in the weighted catalog independently of which leaves use them.
bool write_widened(ogi::io::byte_sink, const frame&, const claim&, const wide_recipe&, const hybrid_packing&,
                   unsigned prime, uint64_t extra, memory_budget&, topology_bound_meter&, error&,
                   const split_plan* tree = nullptr, bool retain_operands = false) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
