#pragma once

#include <stdint.h>

// Original App385 oracle.  Only the four-state unit-change objective is used
// here; no ordinary/RS score, Fitch mask, class row or minimum is consulted.
// Leaf numbers are original full-name logical ranks, never native node IDs.
namespace app385_oracle {

inline constexpr unsigned max_leaves = 512;
inline constexpr unsigned max_nodes = 1023;
inline constexpr unsigned max_patterns = 8;
inline constexpr uint64_t infinity = __UINT64_MAX__;
inline constexpr uint8_t mask_a = 1, mask_c = 2, mask_g = 4, mask_t = 8;
inline constexpr uint8_t state_a = 0, state_c = 1, state_g = 2, state_t = 3;

struct node { int left{-1}, right{-1}, leaf{-1}; };
struct tree {
  node nodes[max_nodes]{};
  unsigned count{}, leaves{};
  int root{-1};
};
struct observations {
  unsigned leaves{}, patterns{};
  uint64_t weights[max_patterns]{};
  // Fixed UA state ordinal (A=0, C=1, G=2, T=3), independently per class.
  uint8_t reference[max_patterns]{};
  uint8_t masks[max_leaves][max_patterns]{};
};
struct score { uint64_t total{}, ua{}; };
struct row { uint64_t cost[4]{}; };
struct context_rows { row outside{}, incoming{}, inside{}; };

namespace detail {
inline row impossible() noexcept {
  return {{infinity, infinity, infinity, infinity}};
}
inline uint64_t add(uint64_t a, uint64_t b) noexcept {
  return a == infinity || b == infinity || b > infinity - a
      ? infinity : a + b;
}
inline uint64_t multiply(uint64_t a, uint64_t b) noexcept {
  return a == infinity || b == infinity || (b && a > infinity / b)
      ? infinity : a * b;
}
inline uint64_t minimum(const row& r) noexcept {
  uint64_t result = infinity;
  for (unsigned s = 0; s != 4; ++s)
    if (r.cost[s] < result) result = r.cost[s];
  return result;
}
// A unit edge joins a fixed parent state to every possible child state.
inline row edge(const row& child) noexcept {
  row result = impossible();
  for (unsigned parent = 0; parent != 4; ++parent)
    for (unsigned state = 0; state != 4; ++state) {
      const uint64_t value = add(child.cost[state], state != parent);
      if (value < result.cost[parent]) result.cost[parent] = value;
    }
  return result;
}
inline bool dimensions(const tree& t, const observations& o) noexcept {
  return t.count && t.count <= max_nodes && t.leaves &&
      t.leaves <= max_leaves && t.leaves == o.leaves &&
      o.patterns && o.patterns <= max_patterns && t.root >= 0 &&
      static_cast<unsigned>(t.root) < t.count;
}
// Verify a hard tree and the one-to-one logical rank binding without relying
// on traversal order or on any production normalization/form numbering.
inline bool visit(const tree& t, int at, uint8_t* seen,
                  uint8_t* leaves, unsigned depth) noexcept {
  if (at < 0 || static_cast<unsigned>(at) >= t.count ||
      depth >= max_nodes || seen[at]) return false;
  seen[at] = 1;
  const node& n = t.nodes[at];
  if (n.leaf >= 0) {
    if (n.left != -1 || n.right != -1 ||
        static_cast<unsigned>(n.leaf) >= t.leaves || leaves[n.leaf])
      return false;
    leaves[n.leaf] = 1;
    return true;
  }
  return n.leaf == -1 &&
      visit(t, n.left, seen, leaves, depth + 1) &&
      visit(t, n.right, seen, leaves, depth + 1);
}
inline bool valid(const tree& t, const observations& o) noexcept {
  if (!dimensions(t, o)) return false;
  uint8_t seen[max_nodes]{}, leaves[max_leaves]{};
  if (!visit(t, t.root, seen, leaves, 0)) return false;
  for (unsigned n = 0; n != t.count; ++n) if (!seen[n]) return false;
  for (unsigned l = 0; l != t.leaves; ++l) {
    if (!leaves[l]) return false;
    for (unsigned p = 0; p != o.patterns; ++p)
      if (!o.masks[l][p] || o.masks[l][p] > 15) return false;
  }
  for (unsigned p = 0; p != o.patterns; ++p)
    if (o.reference[p] >= 4) return false;
  return true;
}

// Standard Sankoff recurrence with four explicit conditional costs.  The
// optional hole removes a subtree AND its attachment edge: its all-zero row
// makes that branch contribute zero for every parent state.  The optional
// forced node makes the outside calculation an independent full-tree DP.
inline row evaluate(const tree& t, const observations& o, unsigned pattern,
                    int at, int hole, int forced, unsigned state,
                    unsigned depth) noexcept {
  if (at < 0 || static_cast<unsigned>(at) >= t.count || depth >= max_nodes)
    return impossible();
  if (at == hole) return {};
  const node& n = t.nodes[at];
  row result{};
  if (n.leaf >= 0) {
    if (static_cast<unsigned>(n.leaf) >= o.leaves) return impossible();
    for (unsigned s = 0; s != 4; ++s)
      result.cost[s] = (o.masks[n.leaf][pattern] & (1u << s)) ? 0 : infinity;
  } else {
    const row left = edge(evaluate(t, o, pattern, n.left, hole, forced,
                                   state, depth + 1));
    const row right = edge(evaluate(t, o, pattern, n.right, hole, forced,
                                    state, depth + 1));
    for (unsigned s = 0; s != 4; ++s)
      result.cost[s] = add(left.cost[s], right.cost[s]);
  }
  if (at == forced)
    for (unsigned s = 0; s != 4; ++s)
      if (s != state) result.cost[s] = infinity;
  return result;
}
inline uint64_t close_ua(const row& root, unsigned reference) noexcept {
  uint64_t result = infinity;
  for (unsigned s = 0; s != 4; ++s) {
    const uint64_t value = add(root.cost[s], s != reference);
    if (value < result) result = value;
  }
  return result;
}
} // namespace detail

inline row inside(const tree& t, const observations& o, unsigned pattern,
                  int at) noexcept {
  if (!detail::valid(t, o) || pattern >= o.patterns)
    return detail::impossible();
  return detail::evaluate(t, o, pattern, at, -1, -1, 0, 0);
}

inline score whole(const tree& t, const observations& o) noexcept {
  if (!detail::valid(t, o)) return {infinity, infinity};
  score result{};
  for (unsigned p = 0; p != o.patterns; ++p) {
    const row root = detail::evaluate(t, o, p, t.root, -1, -1, 0, 0);
    const uint64_t free = detail::minimum(root);
    const uint64_t closed = detail::close_ua(root, o.reference[p]);
    if (free == infinity || closed == infinity || closed < free)
      return {infinity, infinity};
    result.total = detail::add(result.total,
                              detail::multiply(closed, o.weights[p]));
    result.ua = detail::add(result.ua,
                           detail::multiply(closed - free, o.weights[p]));
  }
  return result;
}

// O(parent state) omits the selected part and attachment edge.  D(part state)
// adds that edge, and F(part state) contains the selected part only.  All four
// entries are calculated even when just one state attains the final minimum.
// Rows are unweighted per-class costs; whole() applies the authored weights.
inline context_rows context(const tree& t, const observations& o,
                            unsigned pattern, int cut) noexcept {
  context_rows result{detail::impossible(), detail::impossible(),
                      detail::impossible()};
  if (!detail::valid(t, o) || pattern >= o.patterns || cut < 0 ||
      static_cast<unsigned>(cut) >= t.count) return result;
  result.inside = detail::evaluate(t, o, pattern, cut, -1, -1, 0, 0);
  if (cut == t.root) {
    // Here the parent is synthetic UA, whose state is fixed exactly.
    result.outside.cost[o.reference[pattern]] = 0;
  } else {
    int parent = -1;
    for (unsigned n = 0; n != t.count; ++n)
      if (t.nodes[n].left == cut || t.nodes[n].right == cut)
        parent = static_cast<int>(n);
    if (parent < 0) return {detail::impossible(), detail::impossible(),
                            detail::impossible()};
    for (unsigned s = 0; s != 4; ++s) {
      const row root = detail::evaluate(t, o, pattern, t.root, cut, parent,
                                        s, 0);
      result.outside.cost[s] = detail::close_ua(root, o.reference[pattern]);
    }
  }
  result.incoming = detail::edge(result.outside);
  return result;
}

} // namespace app385_oracle
