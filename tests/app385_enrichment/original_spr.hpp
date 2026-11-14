#pragma once

#include "original_oracle.hpp"
#include <stddef.h>

namespace app385_oracle {

struct spr_endpoint {
  tree topology{};
  unsigned source{}, target{};
  bool root_suppressed{}, graft_above{};
};

namespace spr_detail {
inline bool valid_topology(const tree& t) noexcept {
  if (!t.count || t.count > max_nodes || !t.leaves ||
      t.leaves > 64 || t.root < 0 ||
      static_cast<unsigned>(t.root) >= t.count) return false;
  uint8_t seen[max_nodes]{}, leaves[max_leaves]{};
  if (!detail::visit(t, t.root, seen, leaves, 0)) return false;
  for (unsigned n = 0; n != t.count; ++n) if (!seen[n]) return false;
  for (unsigned l = 0; l != t.leaves; ++l) if (!leaves[l]) return false;
  return true;
}
inline uint64_t members(const tree& t, int at, unsigned depth) noexcept {
  if (at < 0 || static_cast<unsigned>(at) >= t.count ||
      t.count > max_nodes || t.leaves > 64 || depth >= max_nodes)
    return 0;
  const node& n = t.nodes[at];
  if (n.leaf >= 0) {
    if (n.left != -1 || n.right != -1 ||
        static_cast<unsigned>(n.leaf) >= t.leaves || n.leaf >= 64) return 0;
    return uint64_t{1} << static_cast<unsigned>(n.leaf);
  }
  if (n.leaf != -1) return 0;
  const uint64_t left = members(t, n.left, depth + 1);
  const uint64_t right = members(t, n.right, depth + 1);
  return !left || !right || (left & right) ? 0 : left | right;
}
inline int parent(const tree& t, int child) noexcept {
  for (unsigned n = 0; n != t.count; ++n)
    if (t.nodes[n].left == child || t.nodes[n].right == child)
      return static_cast<int>(n);
  return -1;
}
inline bool replace_child(tree& t, int parent, int before, int after) noexcept {
  if (parent < 0) {
    if (t.root != before) return false;
    t.root = after;
    return true;
  }
  if (t.nodes[parent].left == before) {
    t.nodes[parent].left = after;
    return true;
  }
  if (t.nodes[parent].right == before) {
    t.nodes[parent].right = after;
    return true;
  }
  return false;
}
inline void mark_subtree(const tree& t, int at, uint8_t* marked,
                         unsigned depth) noexcept {
  if (at < 0 || static_cast<unsigned>(at) >= t.count ||
      depth >= max_nodes || marked[at]) return;
  marked[at] = 1;
  if (t.nodes[at].leaf < 0) {
    mark_subtree(t, t.nodes[at].left, marked, depth + 1);
    mark_subtree(t, t.nodes[at].right, marked, depth + 1);
  }
}
} // namespace spr_detail

// Every bit is the corresponding original full-name logical leaf rank.
// Zero denotes an invalid/empty subtree; a hard tree has no empty clades.
inline uint64_t member_mask(const tree& t, int at) noexcept {
  return spr_detail::members(t, at, 0);
}
inline int find_member(const tree& t, uint64_t mask) noexcept {
  if (!mask || t.count > max_nodes) return -1;
  for (unsigned n = 0; n != t.count; ++n)
    if (member_mask(t, static_cast<int>(n)) == mask)
      return static_cast<int>(n);
  return -1;
}

// Exhaustive rooted subtree-prune/regraft on a selected complete clade.  This
// is a direct structural construction, independent of any native pair/radius
// generator.  IDs in source/target are stable input node-array indices.  The
// callback receives endpoint by const reference and must copy if retaining it.
// Reconnecting at the original sibling is intentionally emitted (an identity
// topology); the caller owns canonical topology deduplication.
template<class Callback>
void enumerate_spr(const tree& input, uint64_t selected_member_mask,
                   const uint64_t* protected_masks, size_t protected_count,
                   Callback&& callback) {
  if (!spr_detail::valid_topology(input) ||
      (protected_count && !protected_masks)) return;
  const int part = find_member(input, selected_member_mask);
  if (part < 0) return;
  for (size_t p = 0; p != protected_count; ++p)
    if (find_member(input, protected_masks[p]) < 0) return;

  for (unsigned source = 0; source != input.count; ++source) {
    const uint64_t source_members = member_mask(input, static_cast<int>(source));
    if (static_cast<int>(source) == part || !source_members ||
        (source_members & selected_member_mask) != source_members) continue;
    const int old_parent = spr_detail::parent(input, static_cast<int>(source));
    if (old_parent < 0) continue;
    const node& old = input.nodes[old_parent];
    const int sibling = old.left == static_cast<int>(source) ? old.right : old.left;
    const int grandparent = spr_detail::parent(input, old_parent);

    // Remove the source and suppress its parent.  The same parent record is
    // reused below, so node/leaf counts and all untouched records are retained.
    tree residual = input;
    if (!spr_detail::replace_child(residual, grandparent, old_parent, sibling))
      continue;
    residual.nodes[old_parent] = node{};
    const int residual_part = old_parent == part ? sibling : part;
    uint8_t targets[max_nodes]{};
    spr_detail::mark_subtree(residual, residual_part, targets, 0);

    for (unsigned target = 0; target != input.count; ++target) {
      if (!targets[target]) continue;
      spr_endpoint endpoint{};
      endpoint.topology = residual;
      endpoint.source = source;
      endpoint.target = target;
      endpoint.root_suppressed = old_parent == part;
      endpoint.graft_above = static_cast<int>(target) == residual_part;
      const int target_parent = spr_detail::parent(residual, static_cast<int>(target));
      if (!spr_detail::replace_child(endpoint.topology, target_parent,
                                     static_cast<int>(target), old_parent))
        continue;
      endpoint.topology.nodes[old_parent] =
          node{static_cast<int>(source), static_cast<int>(target), -1};

      // Preserve the selected seam and every genuine protected member set.
      // Outside and other-part records could only change at the same seam
      // pointer; the selected membership check binds that pointer's full clade.
      if (!spr_detail::valid_topology(endpoint.topology) ||
          find_member(endpoint.topology, selected_member_mask) < 0) continue;
      bool preserved = true;
      for (size_t p = 0; p != protected_count; ++p)
        if (find_member(endpoint.topology, protected_masks[p]) < 0) {
          preserved = false;
          break;
        }
      if (preserved) callback(static_cast<const spr_endpoint&>(endpoint));
    }
  }
}

} // namespace app385_oracle
