#pragma once

#include <ogi_phylo/storage.hpp>

namespace ogi_phylo {
namespace merge_detail { class leaf_set_transfer; }

// Immutable handles are local to one store. Zero is the empty set. Ranks are
// unsigned lexical sample ranks in [0, INT64_MAX]; IDs are not portable ranks.
// In particular, UINT64_MAX is a valid encoded singleton handle, not a sentinel.
struct leaf_set_handle { uint64_t id{}, count{}; };
struct leaf_set_cursor {
  uint64_t pending[64]{};
  uint32_t pending_count{};
};
struct leaf_set_metrics {
  uint64_t union_calls{}, union_node_visits{}, intern_hits{};
  uint64_t identity_shortcuts{}, disjoint_shortcuts{};
  uint64_t comparison_node_visits{}, comparison_shared_skips{}, cursor_members{};
  // Binary union counters above retain their meaning. Multiway node visits
  // count consumed frontier descriptors, not enumerated set members.
  uint64_t multiway_calls{}, multiway_operands{}, multiway_node_visits{};
  uint64_t multiway_new_branches{}, multiway_workspace_bytes{};
};
struct leaf_set_lookup_metrics {
  uint64_t roots{}, branches{}, memo_hits{}, index_probes{}, missing_branches{};
};

// Explicit, reusable union scratch. reserve() plans for at most max_operands
// roots and charges every allocation to the supplied budget as scratch. It
// retains no store, input or result pointers, so it can outlive/reuse stores.
// A union never grows this workspace implicitly. At most 63 pending radix
// levels plus one active frontier require 64 root slots per operand.
class leaf_set_workspace {
  friend class leaf_set_store;
  buffer<uint64_t> roots_;
  size_t capacity_{};
 public:
  explicit leaf_set_workspace(memory_budget& memory) noexcept : roots_{memory, true} {}
  leaf_set_workspace(const leaf_set_workspace&) = delete;
  leaf_set_workspace& operator=(const leaf_set_workspace&) = delete;
  bool reserve(size_t max_operands, error&) noexcept;
  size_t capacity() const noexcept { return capacity_; }
  uint64_t workspace_bytes() const noexcept { return roots_.capacity() * sizeof(uint64_t); }
};

// Exact hash-consed persistent Patricia sets. A union visits radix prefixes,
// reuses unchanged subtrees, and never materializes either member sequence.
// Operand order and union grouping do not affect a same-owner canonical root.
// At most 63 rank bits bound recursion and traversal stacks independently of
// member count. Versions live until this store is destroyed; no per-set erase.
class leaf_set_store {
  friend class merge_detail::leaf_set_transfer;
  struct branch {
    uint64_t left{}, right{}, representative{}, count{};
    uint8_t split{};
  };
  memory_budget* memory_{};
  bool force_collisions_{};
  append_table<branch> nodes_{};
  buffer<uint64_t> index_{};
  mutable leaf_set_metrics metrics_{};

  bool valid(leaf_set_handle) const noexcept;
  uint64_t representative(uint64_t) const noexcept;
  uint64_t count(uint64_t) const noexcept;
  uint64_t key_hash(uint64_t, uint64_t) const noexcept;
  bool grow_index(error&) noexcept;
  bool intern(uint64_t, uint64_t, uint64_t&, error&) noexcept;
  bool unite_roots(uint64_t, uint64_t, uint64_t&, bool&, error&) noexcept;
  bool unite_frontier(leaf_set_workspace&, uint64_t*, size_t, unsigned, uint64_t&,
                      bool&, error&) noexcept;
  bool find_existing_root(const leaf_set_store&, uint64_t, uint64_t*, unsigned,
                          uint64_t&, bool&, leaf_set_lookup_metrics&, error&) const noexcept;
 public:
  leaf_set_store() noexcept = default;
  leaf_set_store(const leaf_set_store&) = delete;
  leaf_set_store& operator=(const leaf_set_store&) = delete;
  bool initialize(memory_budget&, storage_pool&, error&, bool force_hash_collisions = false) noexcept;
  bool singleton(uint64_t lexical_rank, leaf_set_handle& out, error&) noexcept;
  // overlap reports any shared member, even for two equal nonempty operands.
  // On failure out/overlap remain unchanged, old handles stay usable, and some
  // unpublished exact branches may remain charged until store destruction.
  bool unite(leaf_set_handle, leaf_set_handle, leaf_set_handle& out,
             bool& overlap, error&) noexcept;
  // Union borrowed same-owner handles using already-reserved workspace. Empty
  // input produces empty; overlap means any member occurs in two operands.
  // The result is independent of operand order/grouping, and no member arrays
  // or successive union versions are built. All handles are validated before
  // scratch writes. count>1 requires workspace.capacity()>=count; count 0/1
  // needs no workspace. Failure preserves out/overlap and all existing handles,
  // but unpublished exact branches may remain charged. out may alias an input.
  bool unite_many(const leaf_set_handle* operands, size_t count,
                  leaf_set_workspace&, leaf_set_handle& out,
                  bool& overlap, error&) noexcept;
  // Read-only canonical lookup: query already uses this store's GLOBAL ranks;
  // the caller resolves unknown names before calling. Empty/singleton sets
  // need no stored branch. No allocation or store/cursor/comparison metrics.
  // memo is separate caller-owned QUERY scratch, zeroed and bound to these TWO
  // unchanged stores until discarded/reset. It spans query.stored_nodes();
  // cells hold0 unseen, UINT64_MAX missing, or a destination BRANCH ID (never
  // singleton IDs, for which UINT64_MAX is valid). Memo/metrics/out/error must
  // not alias either store. Memo and caller metrics may retain partial failed
  // work; stores remain unchanged and errors are reported through error.
  // Successful missing lookup writes found=false, preserving out; errors
  // preserve both out/found. A found result retains input.count.
  bool find_existing(const leaf_set_store& query, leaf_set_handle input,
                     uint64_t* memo, size_t memo_count, leaf_set_handle& out,
                     bool& found, leaf_set_lookup_metrics&, error&) const noexcept;
  // Valid same-owner handles are required. Comparison follows the ascending
  // rank sequence, including ordinary lexicographic proper-prefix ordering.
  int compare(leaf_set_handle, leaf_set_handle) const noexcept;
  bool exact_equal(leaf_set_handle, leaf_set_handle) const noexcept;
  leaf_set_cursor begin(leaf_set_handle) const noexcept;
  bool next(leaf_set_cursor&, uint64_t& rank) const noexcept;
  uint64_t stored_nodes() const noexcept { return nodes_.size(); }
  uint64_t stored_node_bytes() const noexcept { return nodes_.size() * sizeof(branch); }
  uint64_t index_bytes() const noexcept { return index_.capacity() * sizeof(uint64_t); }
  uint64_t sharing_hits() const noexcept { return metrics_.intern_hits + metrics_.identity_shortcuts; }
  const leaf_set_metrics& metrics() const noexcept { return metrics_; }
};

}  // namespace ogi_phylo
