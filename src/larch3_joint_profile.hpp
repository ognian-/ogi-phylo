#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen { struct graph; }

namespace matsen::larch3 {

bool load_joint_graph(const char* path, graph&, memory_budget&, topology_bound_meter&, error&) noexcept;

struct joint_profile {
  // Original-coordinate endpoint differences, including the actual UA
  // edge. Only a TREE supplies scores and the two witness fingerprints.
  buffer<uint64_t> scores;
  // literal matches the topology verifier's semantic pin. topology is an
  // unordered named-tree hash used only to compare prospective donors.
  ogi::sha256_digest observations{}, reference{}, literal{}, topology{};
  uint64_t total{}, ua{}, leaves{};
  bool tree{};
  explicit joint_profile(memory_budget& m) noexcept : scores{m,true} {}
  void clear() noexcept {
    scores.clear();
    observations = reference = literal = topology = {};
    total = ua = leaves = 0;
    tree = false;
  }
};

// Require a literal TREE unless allow_dag is set. Optional basis is a pinned
// native tree or DAG, requiring exactly the same named observations and UA.
// On failure clear the result. Its scores always stay on the caller's budget.
bool profile_joint_input(const char* path, const char* basis, bool allow_dag,
                         memory_budget& scratch, topology_bound_meter& work,
                         joint_profile& result, error&) noexcept;

bool joint_profile_distance(const joint_profile&, const joint_profile&,
                            topology_bound_meter&, uint64_t& distance, error&) noexcept;

} // namespace matsen::larch3
