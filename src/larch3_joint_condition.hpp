#pragma once

#include <larch3/graph.hpp>
#include <larch3/topology_bound.hpp>

namespace matsen::larch3 {

// All ids belong to the same frozen, semantically validated graph. Sites
// are distinct, one-based original coordinates. Each contributes once.
// A required edge pins its physical parent as well as that slot's choice.
// A forbidden edge allows the parent to be absent. Bypass forbids a node.
struct joint_condition_query {
  const uint64_t* sites{};
  size_t count{};
  const uint64_t* required{};
  size_t required_count{};
  const uint64_t* forbidden{};
  size_t forbidden_count{};
  const uint64_t* bypass{};
  size_t bypass_count{};
  bool marginals{true};
  bool trace{};
};

struct joint_condition_action {
  uint64_t parent{}, slot{}, child{UINT64_MAX}, edge{UINT64_MAX};
  uint64_t minimum{UINT64_MAX};
  // For one, two or three sites, the set of parent words attaining
  // this through-price. Always zero for bypass and wider panels.
  uint64_t parent_words{};
};

// Two bits per queried original (first site in least significant bits),
// with bases A,C,G,T encoded as 0,1,2,3. One selected physical parse,
// never a claim about all tied traces or about unqueried originals.
struct joint_condition_step {
  uint64_t edge{};
  uint32_t parent_word{}, child_word{};
};

struct joint_condition_result {
  buffer<joint_condition_action> actions;
  buffer<joint_condition_step> trace;
  uint64_t minimum{UINT64_MAX};
  bool feasible{};
  explicit joint_condition_result(memory_budget& m) noexcept : actions{m,true}, trace{m,true} {}
  void clear() noexcept {
    actions.clear();
    trace.clear();
    minimum = UINT64_MAX;
    feasible = false;
  }
};

// Exact unit-cost fixed-reference-UA minimum on one to six originals.
// Optional marginals cover each original branching slot, including one
// bypass row (child and edge UINT64_MAX). Impossible prices are UINT64_MAX.
// Empty restricted languages return true with feasible=false. An invalid
// input or resource stop clears the result and returns false. Callers must
// not transfer graph-local edge IDs after a generation change.
bool joint_condition(const graph&, const joint_condition_query&, memory_budget&,
                     topology_bound_meter&, joint_condition_result&, error&) noexcept;

} // namespace matsen::larch3
