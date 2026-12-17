#pragma once

#include "topology_certify_wide_write.hpp"

namespace matsen::larch3::topology_receipt_detail {

struct claim;

// Search limits apply across the whole tree, including tentative leaves.
// A candidate still requires independent topology receipt verification.
struct branch_report {
  uint64_t nodes_limit{127}, pivot_limit{4096}, work_limit{300000000};
  uint64_t nodes{}, leaves{}, pivots{}, lower{}, work{}, restored{}, depth{};
  bool proved{}, limited{}, survived{};
  buffer<uint8_t> candidate;
  // An exact integer assignment of this relaxation, never a physical tree.
  buffer<uint32_t> survivor;
  explicit branch_report(memory_budget& m) noexcept : candidate{m, true}, survivor{m, true} {}
};

// The target includes bank.base. With proved set, plan excludes every
// integer assignment costing <= target. Premises must be replayed separately.
bool branch_boxes(const hybrid_bank&, topology_weight_slate_view, uint64_t target, memory_budget&,
                  topology_bound_meter&, split_plan&, branch_report&, error&) noexcept;

bool branch_hybrid(const frame&, const claim&, const wide_recipe&, const hybrid_bank&, uint64_t target,
                   memory_budget&, topology_bound_meter&, branch_report&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
