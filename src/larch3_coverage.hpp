#pragma once

#include <larch3/graph.hpp>
#include <larch3/topology_bound.hpp>

namespace matsen::larch3 {

inline constexpr size_t coverage_limit = 12;

// Named leaves are [0, leaves) in topology_intake bytewise order.
// Join i has ID leaves+i. The last join attaches to the fixed UA.
// roots counts physically eligible Source nodes for this exact subtree.
struct coverage_join {
  uint64_t left{}, right{}, subset{}, roots{};
};

struct coverage_result {
  uint64_t leaves{}, sites{}, inside_count{}, outside_count{};
  uint64_t inside_minimum{UINT64_MAX}, outside_minimum{UINT64_MAX}, minimum{UINT64_MAX};
  uint64_t actual_ua{}, outside_ua{}, states{}, transitions{};
  ogi::sha256_digest source_sha256{}, observations_sha256{}, reference_sha256{};
  coverage_join joins[coverage_limit-1]{}, outside_joins[coverage_limit-1]{};
  bool complete{};
};

// All named rooted binary trees. Grammar membership is exact, with internal
// unary nodes suppressed. Counts are topologies, not numbers of derivations.
// joins realizes minimum, outside_joins realizes outside_minimum when finite.
// A stop or invalid input returns false with no partial result. Replay calls
// the same function on a freshly loaded Source and compares the entire result.
bool prove_coverage(const graph&, memory_budget&, topology_bound_meter&, coverage_result&, error&) noexcept;

// Materialize a checked literal for the global minimum. Rechecks the basis,
// score and actual UA. File publication alone confers no proof authority.
bool save_coverage(const graph&, const coverage_result&, const char* new_path,
                   memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3
