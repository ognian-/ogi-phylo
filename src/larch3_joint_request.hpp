#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::larch3 {

// Advisory all-topology branch floors at an inclusive cutoff. They grant
// no certificate or pruning rights. Only verified means a TREE was saved.
struct joint_request_report {
  const char* status{"unknown"};
  bool verified{}, required{}, represented{}, forbidden{}, new_clade{};
  uint64_t present{}, absent{}, total{}, ua{}, site{}, positions{}, scanned{}, other_site{};
  // Zero when unavailable. Bit i denotes the ith bytewise-sorted terminal.
  uint64_t cut{};
};

// Source is a frozen native TREE/DAG, incumbent an independently checked TREE.
// Both outputs must be fresh paths. A null trace disables the advisory JSON.
// True includes completed queries with no construction. False covers invalid
// input, resource stops and I/O errors. An optional caller-owned mask receives
// leaves/64 + 1 words, with bit i for named rank i and the UA bit clear.
// The mask is empty on failure and when no cut is selected.
bool build_joint_request(const char* source, const char* incumbent, const char* output,
                         const char* trace, uint64_t generation, uint64_t cutoff,
                         memory_budget& scratch, topology_bound_meter& work,
                         joint_request_report& report, error& err,
                         buffer<uint64_t>* cut_mask = nullptr) noexcept;

} // namespace matsen::larch3
