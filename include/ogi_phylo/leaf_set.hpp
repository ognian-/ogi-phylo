#pragma once

#include <ogi_phylo/storage.hpp>

namespace ogi_phylo {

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
};

// Exact hash-consed persistent Patricia sets. A union visits radix prefixes,
// reuses unchanged subtrees, and never materializes either member sequence.
// Operand order and union grouping do not affect a same-owner canonical root.
// At most 63 rank bits bound recursion and traversal stacks independently of
// member count. Versions live until this store is destroyed; no per-set erase.
class leaf_set_store {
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
