#pragma once

#include "topology_certify_wide_write.hpp"

namespace matsen {
struct hybrid_carry;
}

namespace matsen::larch3::topology_receipt_detail {

struct claim;

// Search limits apply across the whole tree, including tentative leaves.
// A candidate still requires independent topology receipt verification.
struct branch_report {
  uint64_t nodes_limit{127}, pivot_limit{4096}, work_limit{300000000};
  // Optional monotonic deadline for this attempt including publication.
  // Only an earlier deadline can leave the enclosing meter usable.
  uint64_t deadline_ns{};
  bool timed_out{};
  // Optional in-process basis of the same, unaugmented bank. Never
  // serialized. The borrowed view is cleared after the call.
  const hybrid_carry* seed{};
  bool seeded{};
  uint64_t nodes{}, leaves{}, pivots{}, lower{}, work{}, restored{}, depth{};
  bool proved{}, limited{}, survived{};
  buffer<uint8_t> candidate;
  // An exact integer assignment of this relaxation, never a physical tree.
  buffer<uint32_t> survivor;
  // Optional borrowed, untrusted preorder prefix for the next call.
  // Only fresh LP solves count against nodes_limit. Rechecking old
  // nodes costs work too. The borrowed view is cleared after the call.
  const uint8_t* prior{};
  size_t prior_size{};
  bool save_checkpoint{};
  uint64_t reused_splits{}, reused_leaves{}, ignored_history{};
  buffer<uint8_t> checkpoint;
  explicit branch_report(memory_budget& m) noexcept
      : candidate{m, true}, survivor{m, true}, checkpoint{m, true} {}
};

// The target includes bank.base. With proved set, plan excludes every
// integer assignment costing <= target. Premises must be replayed separately.
// When cuts follow the primitives, pass the primitive count so that
// restoring after append can translate the old cut ordinals.
bool branch_boxes(const hybrid_bank&, topology_weight_slate_view, uint64_t target, memory_budget&,
                  topology_bound_meter&, split_plan&, branch_report&, error&,
                  size_t primitives = SIZE_MAX) noexcept;

bool branch_hybrid(const frame&, const claim&, const wide_recipe&, const hybrid_bank&, uint64_t target,
                   memory_budget&, topology_bound_meter&, branch_report&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
