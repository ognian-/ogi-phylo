#pragma once

#include "topology_family_math.hpp"

namespace matsen::family {

// Each draw contains the sorted IDs of exactly the proper nontrivial
// clades in one named topology. The buffer is borrowed for this call.
using topology_sample = bool (*)(void*, const buffer<size_t>& clade_ids) noexcept;

// Use the circuit from compile_counts(graph, true, true, ...). Required
// masks occupy graph.words consecutive words, least significant first.
// In exact mode reject every topology with any additional proper clade.
// The decimal result has no terminator. An empty family emits no draws.
bool query(const family_graph&, const family_circuit&, const buffer<uint64_t>& required, bool exact,
           uint64_t samples, topology_sample, void* context, family_math&, memory_budget&,
           topology_bound_meter&, buffer<char>& decimal_count, error&) noexcept;

}  // namespace matsen::family
