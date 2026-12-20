#pragma once

#include "topology_family_symbolic.hpp"

#include <ogi/io/byte_sink.hpp>

namespace matsen::family {

struct sampled_tree {
  // Tips have rank 0..n-1 and empty pairs. Internal vertices are n..2n-2
  // in postorder, with the free root last. The fixed UA is implicit.
  buffer<dag_pair> children;
  buffer<uint64_t> masks;     // [vertex * words + w], least significant word first
  size_t words{}, source{};   // zero-based index of the first matching member
  uint64_t score{}, draws{};  // fixed-UA score, proposals including the accepted one
  explicit sampled_tree(memory_budget& m) noexcept : children{m}, masks{m} {}
};

// One draw with replacement. Pass the unmodified result of symbolic() and
// keep its math arena live across calls. upper_by_source holds a verified
// witness score for each member in input order. The integer rejection
// method is uniform given independent uniform random bits.
bool sample_union(topology_bound_input, const symbolic_result&, const uint64_t* upper_by_source, family_math&,
                  memory_budget&, topology_bound_meter&, sampled_tree&, error&) noexcept;

// Use the same named tip order and observations used for sampling. Emit a
// native tree with a minimum-cost mutation assignment and a unary UA.
bool write_sample(ogi::io::byte_sink, const graph& source, const buffer<uint64_t>& tips, topology_bound_input,
                  const sampled_tree&, memory_budget&, topology_bound_meter&, error&) noexcept;

}  // namespace matsen::family
