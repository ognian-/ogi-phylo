#pragma once

#include "topology_certify_wide_write.hpp"

namespace matsen {
struct hybrid_carry;
}

namespace matsen::larch3::topology_receipt_detail {

struct claim;

// Private to one compact repair sequence. Only branch search may
// populate this from its own completed checks. No import or export.
class branch_leaf_cache {
  friend struct branch_leaf_session;
  buffer<uint8_t> checked;
  buffer<uint64_t> costs;
  const bool repairs_only;

 public:
  explicit branch_leaf_cache(memory_budget& m, bool repairs = false) noexcept
      : checked{m, true}, costs{m, true}, repairs_only{repairs} {}
};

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
  bool save_checkpoint{}, compact{};
  uint64_t reused_splits{}, reused_leaves{}, ignored_history{};
  // Optional borrowed old ordinal -> current ordinal map. Each old row
  // needs one strictly increasing new index of the same kind (primitive
  // or cut). The view is cleared after the call. Revalidated leaves
  // are included in reused_leaves. Discards count attempted leaves
  // only, never unseen records past a bad boundary.
  bool revalidate{};
  const size_t* revalidation_rows{};
  size_t revalidation_count{};
  uint64_t revalidated_leaves{}, discarded_leaves{};
  // Borrowed for this call only. A hit saves the integer arithmetic.
  // Every split and multiplier is still decoded and emitted.
  bool cache_leaves{};
  branch_leaf_cache* leaf_cache{};
  uint64_t leaf_checks{}, leaf_check_work{}, cached_leaves{}, cached_work{}, skipped_work{};
  // Decode, exclusion and plan insertion for accepted replay leaves.
  uint64_t replayed_leaf_work{};
  // Completed records encoded this attempt. Advanced excludes replay.
  // A byte-cap refusal implies truncation, other resource limits can
  // truncate too. The writer never exceeds 8 MiB even with a larger cap.
  size_t checkpoint_limit{8U << 20};
  uint64_t checkpoint_nodes{}, checkpoint_leaves{}, checkpoint_bytes{}, checkpoint_advanced{};
  bool checkpoint_saturated{}, checkpoint_truncated{};
  buffer<uint8_t> checkpoint;
  explicit branch_report(memory_budget& m) noexcept
      : candidate{m, true}, survivor{m, true}, checkpoint{m, true} {}
};

// Advisory scheduling tags only. No bytes have been trusted or replayed.
bool saturated_branch_checkpoint(const buffer<uint8_t>&) noexcept;
bool compact_branch_checkpoint(const buffer<uint8_t>&) noexcept;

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
