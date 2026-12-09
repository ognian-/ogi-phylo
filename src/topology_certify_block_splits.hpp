#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen {

struct topology_counted_block;

// Packed endpoint genomes identify an observed Hamming-one bridge. The
// oriented side bitset is private scratch and is rebuilt on receipt replay.
struct topology_projected_split {
  uint64_t block{}, first{}, second{};
  size_t side_offset{};
};
struct topology_block_split_pair {
  topology_projected_split left{}, right{};
};
struct topology_block_split_index {
  buffer<topology_projected_split> splits;
  buffer<uint64_t> masks;
  explicit topology_block_split_index(memory_budget& m) noexcept : splits{m, true}, masks{m, true} {}
};

bool append_topology_block_splits(size_t block, size_t width, const topology_counted_block&,
                                  size_t named_leaves, topology_block_split_index&, memory_budget&,
                                  topology_bound_meter&, error&) noexcept;
bool pair_topology_block_splits(const topology_block_split_index&, size_t blocks, size_t named_leaves,
                                buffer<topology_block_split_pair>&, memory_budget&,
                                topology_bound_meter&, error&) noexcept;

} // namespace matsen
