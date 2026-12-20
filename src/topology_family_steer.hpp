#pragma once

#include <larch3/graph.hpp>
#include <larch3/topology_bound.hpp>

namespace matsen::family {

// Append the retained proper internal clades in source traversal order.
// The optional node list maps each appended row back to its incoming edge.
bool contract(const graph&, const buffer<uint64_t>& tips, size_t words, buffer<uint64_t>& masks,
              memory_budget&, topology_bound_meter&, error&, buffer<uint64_t>* nodes = nullptr) noexcept;

enum class probe_policy { off, lexical, marginal, conditional, shadow };
struct probe_report {
  uint64_t candidates{}, probes{}, sites{}, fingerprint{};
};

// Prepare original-coordinate priorities for the current checked parent.
// Shadow computes conditional nominations and applies an all-zero ranking.
bool steer(const graph&, probe_policy, buffer<uint32_t>&, probe_report&, memory_budget&,
           topology_bound_meter&, error&) noexcept;

}  // namespace matsen::family
