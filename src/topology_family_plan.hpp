#pragma once

#include "topology_family_repack.hpp"

#include <ogi/string_view.hpp>

namespace matsen::family {

struct slack_rows;
struct dual_report;
struct plan_prices {
  const dual_report& base;
  const slack_rows& rows;
  const buffer<uint64_t>& residual;
  bool repack{}, target{};
  // Optional canonical RESULT.json. The caller pins the whole report.
  // Only successful omission packings are reused, after exact checking.
  ogi::string_view reuse{};
};

struct plan_round {
  uint64_t base{}, cover{}, active{}, exact_components{}, packed_components{}, added{}, max_arity{};
  uint64_t credit{}, priced{}, repacked{}, attempted{};
};
struct plan_region {
  // Root has site == 0. External seeds have site != 0 and round == 0.
  // A nonroot region with round != 0 and omission == 0 has a
  // strict exchange proof, weight > loss. Anchors are zero-based tip
  // ranks, with rank leaves denoting the UA.
  uint64_t site{}, weight{}, omission{}, round{}, tips{}, arity{}, local{}, boundary{};
  uint64_t loss{}, inside_anchor{}, outside_anchor{};
  bool slack{}, repacked{};
};
struct repack_proof {
  uint64_t site, round, numerator, denominator, pivots;
  size_t begin, count;
};
struct hierarchy_plan {
  // Non-tip regions in child-before-parent order. Last region is the root.
  // masks[i * words + w] stores tip ranks 64*w .. 64*w+63 for regions[i].
  buffer<plan_round> rounds;
  buffer<plan_region> regions;
  buffer<uint64_t> masks;
  buffer<repack_proof> proofs;
  buffer<repack_term> terms;
  buffer<uint64_t> floors;  // Final excesses by original coordinate for target tests.
  size_t words{};
  uint64_t constant{}, patterns{}, binary{}, max_arity{}, max_local{}, max_boundary{};
  explicit hierarchy_plan(memory_budget& m) noexcept
      : rounds{m}, regions{m}, masks{m}, proofs{m}, terms{m}, floors{m} {}
};

// upper must bound the optimum on these observations. When the bound
// depends on a hypothesis, all resulting clades depend on it too.
// Optional seeds name externally proved compulsory binary supports by
// one-based original coordinate. The caller verifies their provenance.
bool plan_hierarchy(topology_bound_input input, uint64_t upper, memory_budget&, topology_bound_meter&,
                    hierarchy_plan&, error&, const buffer<uint64_t>* seed_sites = nullptr,
                    const plan_prices* prices = nullptr) noexcept;

}  // namespace matsen::family
