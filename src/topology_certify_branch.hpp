#pragma once

#include "topology_certify_wide_write.hpp"
#include "topology_certify_repack.hpp"
#include "topology_certify_fixing.hpp"

#include <ogi/sha256.hpp>

namespace matsen::larch3::topology_receipt_detail {

struct claim;
struct counter_points;

enum class admission_policy : uint8_t { all, first, light, diverse };

constexpr const char* admission_name(admission_policy p) noexcept {
  return p == admission_policy::first ? "first" : p == admission_policy::light ? "light" :
         p == admission_policy::diverse ? "diverse" : "all";
}

// Compact separation scans omitted rows in their physical order. The
// first hit is a one-based count of omitted rows tested, not a row ID.
struct repair_trace {
  struct event {
    uint64_t active{}, first_hit{}, violations{}, work{}, trial_work{}, leaves{}, replayed{}, admitted{};
  };
  static constexpr size_t capacity = 16;
  uint64_t recorded{}, active_sum{}, first_sum{}, mapping_work{}, admitted{}, selection_work{};
  event events[capacity]{};
};

// Diagnostics for a single frozen search. Hashes identify a matrix or a
// point for the experiment only. Neither can replace integer verification.
struct branch_fixed_audit {
  static constexpr size_t sample_limit = 64;
  bool requested{}, ready{}, started{};
  uint64_t target{}, rows{}, columns{}, initial_rows{}, discarded_prefix_bytes{};
  uint64_t excluded{}, sampled{}, separated{}, separation_work{}, pin_work{};
  ogi::sha256_digest full{}, initial{}, sample[sample_limit]{};
  repair_trace repairs{};
};

struct branch_experiment {
  fixing_report fixing{};
  // Trials are LP solves, including unsuccessful attempts. Retained
  // closures count only complete witnesses admitted to the traversal.
  uint64_t candidates{}, trials{}, trial_pivots{}, trial_work{}, trial_closed{}, retained_closed{};
  uint64_t changed_splits{}, challengers{}, neighbor_attempts{}, neighbors{}, repaired{}, neighborhood_work{};
  uint64_t root_column{UINT64_MAX}, root_cut{}, root_trials{}, root_overrides{};

  void add(const branch_experiment& other) noexcept {
    fixing.add(other.fixing);
    if (other.root_column != UINT64_MAX) {
      root_column = other.root_column;
      root_cut = other.root_cut;
    }
    root_trials += other.root_trials;
    root_overrides += other.root_overrides;
    candidates += other.candidates;
    trials += other.trials;
    trial_pivots += other.trial_pivots;
    trial_work += other.trial_work;
    trial_closed += other.trial_closed;
    retained_closed += other.retained_closed;
    changed_splits += other.changed_splits;
    challengers += other.challengers;
    neighbor_attempts += other.neighbor_attempts;
    neighbors += other.neighbors;
    repaired += other.repaired;
    neighborhood_work += other.neighborhood_work;
  }
};

// Each arm owns only observations after its traversal. LP state, pending
// child witnesses, compact row maps and row-repair history are never shared.
struct split_observation {
  branch_experiment experiment{};
  uint64_t work{}, check_work{}, pin_work{}, elapsed_ns{}, solves{}, pivots{}, leaves{};
  uint64_t rows{}, initial_rows{}, repairs{}, violations{}, separated{}, excluded{}, separation_work{};
  uint64_t sampled{}, bytes{}, lower{}, peak{};
  uint64_t trial_limit{}, proof_leaves{}, reused_splits{}, reused_leaves{}, revalidated{}, discarded{};
  uint64_t replay_work{}, write_work{}, offered{};
  bool cumulative{}, revalidate{};
  repair_trace trace{};
  bool started{}, survived{}, candidate{}, verified{}, limited{}, timed_out{};
  bool sample_hashed{}, survivor_hashed{};
  ogi::sha256_digest initial{}, sample{}, survivor{}, proof{};
};

struct split_comparison {
  static constexpr size_t count = 5;
  static constexpr const char* names[count]{
      "ordinary", "root_resolve", "root_reuse", "deep_resolve", "deep_reuse"};
  static constexpr const char* policies[count]{
      "ordinary", "renewed", "cumulative", "renewed_replay", "cumulative_replay"};
  static constexpr admission_policy modes[]{
      admission_policy::all, admission_policy::first, admission_policy::light, admission_policy::diverse};
  bool requested{}, repairs{}, admissions{};
  size_t size() const noexcept { return admissions ? sizeof(modes) / sizeof(*modes) : count; }
  const char* name(size_t i) const noexcept {
    return admissions ? admission_name(modes[i]) : repairs ? policies[i] : names[i];
  }
  uint64_t branch_limit{}, check_limit{}, nodes_limit{}, pivot_limit{}, total{}, attempted{}, winner{count};
  uint64_t scratch_limit{}, copy_work{};
  split_observation arms[count]{};
};

// Merge a fresh checked branch survivor with still viable assignments
// and local repairs. An empty survivor requests only the latter two.
bool expand_challengers(const hybrid_bank&, uint64_t target, counter_points&, buffer<uint32_t>& survivor,
                        memory_budget&, topology_bound_meter&, branch_experiment&, error&) noexcept;

// Numerical advice from the last surviving compact box. LP bound rows
// follow the auxiliary penalty row. The compact wrapper owns this state.
struct branch_basis {
  hybrid_carry carry;
  buffer<size_t> shadow;
  explicit branch_basis(memory_budget& m) noexcept : carry{m}, shadow{m, true} {}
};

struct branch_depth {
  uint64_t solves{}, pivots{}, restored{}, cold{}, changes{}, replayed{}, truncated{};
};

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

struct branch_profile {
  uint64_t sibling_snapshots{}, sibling_restores{}, sibling_fallbacks{}, sibling_work{};
  uint64_t growth_restores{}, growth_fallbacks{}, growth_work{};
  // Fixed right-child boxes. The parent fit is live and the previous
  // fit is diagnostic only. Both shadow charges include failed attempts.
  uint64_t paired_attempts{}, paired_completed{}, paired_restored{}, paired_equal{};
  uint64_t paired_both_closed{}, paired_parent_only{}, paired_previous_only{};
  uint64_t paired_shadow_work{}, paired_shadow_pivots{};
  // Compare numerical fit costs only when both bases installed, both
  // solvers converged and the exact checked packing objectives agree.
  uint64_t paired_parent_work{}, paired_previous_work{}, paired_parent_pivots{}, paired_previous_pivots{};
  // Two independently verified exclusions of the same box suffice to
  // compare the cost of closing it. The multipliers need not coincide.
  uint64_t paired_exclusions{}, closed_parent_work{}, closed_previous_work{};
  uint64_t closed_parent_pivots{}, closed_previous_pivots{}, closed_parent_cheaper{}, closed_work_ties{};
  // Depths 0, 1, 2, 3, 4–7, 8–15, 16–31, and 32 or deeper.
  static constexpr size_t depth_bins = 8;
  branch_depth profile[depth_bins]{};
  void merge_profiles(const branch_profile& prior) noexcept {
    sibling_snapshots += prior.sibling_snapshots;
    sibling_restores += prior.sibling_restores;
    sibling_fallbacks += prior.sibling_fallbacks;
    sibling_work += prior.sibling_work;
    growth_restores += prior.growth_restores;
    growth_fallbacks += prior.growth_fallbacks;
    growth_work += prior.growth_work;
    paired_attempts += prior.paired_attempts;
    paired_completed += prior.paired_completed;
    paired_restored += prior.paired_restored;
    paired_equal += prior.paired_equal;
    paired_both_closed += prior.paired_both_closed;
    paired_parent_only += prior.paired_parent_only;
    paired_previous_only += prior.paired_previous_only;
    paired_shadow_work += prior.paired_shadow_work;
    paired_shadow_pivots += prior.paired_shadow_pivots;
    paired_parent_work += prior.paired_parent_work;
    paired_previous_work += prior.paired_previous_work;
    paired_parent_pivots += prior.paired_parent_pivots;
    paired_previous_pivots += prior.paired_previous_pivots;
    paired_exclusions += prior.paired_exclusions;
    closed_parent_work += prior.closed_parent_work;
    closed_previous_work += prior.closed_previous_work;
    closed_parent_pivots += prior.closed_parent_pivots;
    closed_previous_pivots += prior.closed_previous_pivots;
    closed_parent_cheaper += prior.closed_parent_cheaper;
    closed_work_ties += prior.closed_work_ties;
    for (size_t i = 0; i < depth_bins; ++i) {
      auto& dst = profile[i];
      const auto& src = prior.profile[i];
      dst.solves += src.solves;
      dst.pivots += src.pivots;
      dst.restored += src.restored;
      dst.cold += src.cold;
      dst.changes += src.changes;
      dst.replayed += src.replayed;
      dst.truncated += src.truncated;
    }
  }
};

// Search limits apply across the whole tree, including tentative leaves.
// A candidate still requires independent topology receipt verification.
struct branch_report : branch_profile {
  uint64_t nodes_limit{127}, pivot_limit{4096}, work_limit{300000000};
  // UINT64_MAX preserves the legacy per-traversal stopping rule. A
  // finite cap covers the entire compact call, including all repairs.
  uint64_t trial_limit{UINT64_MAX}, proof_leaves{};
  // Optional monotonic deadline for this attempt including publication.
  // Only an earlier deadline can leave the enclosing meter usable.
  uint64_t deadline_ns{};
  bool timed_out{};
  // Optional in-process basis of the same, unaugmented bank. Never
  // serialized. The borrowed view is cleared after the call.
  const hybrid_carry* seed{};
  bool seeded{};
  bool profile_basis{}, reuse_basis{}, reuse_growth{}, paired_basis{};
  bool strong{}, root_only{}, resolve_children{};
  bool propagate{};
  const topology_bound_input* fixing_input{};
  admission_policy admission{};
  branch_experiment experiments{};
  branch_basis* basis{};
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
  // truncate too. An incomplete traversal leaves nodes + 1 - 2*leaves
  // disjoint open boxes, reconstructed by replaying the recorded splits.
  static constexpr size_t large_limit = 32U << 20;
  size_t checkpoint_limit{8U << 20};
  // Prepaid compact row masks. Keep this much additional capacity
  // beyond the payload even if the last solve spends its entire lease.
  size_t checkpoint_tail{};
  bool prefix_compact{};
  // Shortened multiplier literals and bytes saved on this checkpoint,
  // work to prepare/encode it, and accepted replay leaves with a reference.
  uint64_t checkpoint_repeats{}, checkpoint_savings{}, checkpoint_write_work{}, repeated_leaves{};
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
