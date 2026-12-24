#pragma once

// A positive, unambiguous operation on a hierarchy of named clades.
// Resolve each junction freely, then insert one named leaf on an allowed
// edge. A physical tree has at most one preimage: delete that leaf and
// suppress its parent. All edge masks point away from the unary ancestor.
#include <stddef.h>
#include <stdint.h>

namespace matsen::family::insertion {
using mask = __uint128_t;
inline constexpr unsigned maximum = 127;
inline constexpr unsigned capacity = 2 * maximum;
inline bool inside(mask x, mask y) { return !(x & ~y); }
inline unsigned size(mask x) {
  return __builtin_popcountll(uint64_t(x)) +
         __builtin_popcountll(uint64_t(x >> 64));
}
inline bool singleton(mask x) { return x && !(x & (x - 1)); }

// Only small radix products, additions and remainders are needed.
// (2n-3)!! < 256^126 < 10^304, and in fact < 10^252 for n <= 127.
struct number {
  static constexpr uint32_t base = 1000000000;
  uint32_t digit[34]{};
  bool empty() const {
    for (auto v : digit)
      if (v)
        return false;
    return true;
  }
  bool push(unsigned radix, unsigned add) {
    uint64_t carry = add;
    for (auto &d : digit) {
      carry += uint64_t(radix) * d;
      d = carry % base;
      carry /= base;
    }
    return !carry;
  }
  unsigned pop(unsigned radix) {
    uint64_t carry{};
    for (size_t j = 34; j--;) {
      carry = carry * base + digit[j];
      digit[j] = carry / radix;
      carry %= radix;
    }
    return carry;
  }
  bool operator==(const number &) const = default;
};

struct tree {
  mask edges[capacity]{};
  unsigned n{};
  bool add(mask m) {
    if (!m || n == capacity)
      return false;
    unsigned i = 0;
    while (i < n && edges[i] < m)
      ++i;
    if (i < n && edges[i] == m)
      return false;
    for (unsigned j = n; j > i; --j)
      edges[j] = edges[j - 1];
    edges[i] = m;
    ++n;
    return true;
  }
  // The chosen edge stays. Every strict ancestor grows to cover the leaf.
  bool insert(mask e, mask leaf) {
    if (!n || !leaf || (edges[n - 1] & leaf))
      return false;
    tree copy{};
    bool hit = false;
    for (unsigned i = 0; i < n; ++i) {
      const auto m = edges[i];
      if (m == e)
        hit = true;
      if (!copy.add(m != e && inside(e, m) ? m | leaf : m))
        return false;
    }
    if (!hit || !copy.add(leaf) || !copy.add(e | leaf))
      return false;
    *this = copy;
    return true;
  }
  bool remove(mask unit, mask &sibling) {
    mask parent{};
    bool found = false;
    for (unsigned i = 0; i < n; ++i) {
      if (edges[i] == unit)
        found = true;
      else if (inside(unit, edges[i])) {
        parent = edges[i];
        break;
      }
    }
    if (!found || !parent)
      return false;
    tree copy{};
    sibling = parent ^ unit;
    for (unsigned i = 0; i < n; ++i) {
      mask m = edges[i];
      if (m != unit && m != parent && !copy.add(m & ~unit))
        return false;
    }
    *this = copy;
    return true;
  }
  bool same(const tree &t) const {
    if (n != t.n)
      return false;
    for (unsigned i = 0; i < n; ++i)
      if (edges[i] != t.edges[i])
        return false;
    return true;
  }
};

struct hierarchy {
  struct clade {
    mask m{};
    bool contains{}, outside{};
  };
  mask all{}, leaf{};
  unsigned length{}, floor{};
  clade nodes[capacity]{};

  bool require_base(mask m, bool contains = false, bool outside = false) {
    if (!m || !inside(m, all ^ leaf))
      return false;
    for (unsigned i = 0; i < length; ++i) {
      auto &x = nodes[i];
      if (x.m == m) {
        x.contains |= contains;
        x.outside |= outside;
        return true;
      }
      if ((m & x.m) && !inside(m, x.m) && !inside(x.m, m))
        return false;
    }
    if (length == capacity)
      return false;
    nodes[length++] = {m, contains, outside};
    return true;
  }
  bool init(unsigned n, unsigned tip) {
    *this = {};
    if (n < 2 || n > maximum || tip >= n)
      return false;
    all = (mask{1} << n) - 1;
    leaf = mask{1} << tip;
    if (!require_base(all ^ leaf))
      return false;
    for (unsigned i = 0; i < n; ++i)
      if (i != tip && !require_base(mask{1} << i))
        return false;
    return true;
  }
  // Condition on an actual final clade. X without the inserted leaf
  // forbids placements strictly below X. X with it requires a placement
  // at or below X minus the inserted leaf. Repeating a test is idempotent.
  bool require(mask m) {
    if (!m || !inside(m, all))
      return false;
    if (m == leaf)
      return true;
    return m & leaf ? require_base(m ^ leaf, true, false)
                    : require_base(m, false, true);
  }
  bool rule(mask a, mask b) {
    return !(a & b) && require(a) && require(b) && require(a | b);
  }
  // Column states are 0..3. The four masks contain just named tips.
  // Accepted if a variable site becomes binary after dropping the leaf.
  // A failure is an unsupported or inconsistent premise, never a proof
  // that the parsimony problem has no optimal trees.
  bool site(unsigned ua, const mask (&color)[4]) {
    if (ua >= 4 || !all)
      return false;
    mask used{};
    unsigned repeated = 0, s = 0;
    for (unsigned i = 0; i < 4; ++i) {
      if (used & color[i])
        return false;
      used |= color[i];
      unsigned count = size(color[i]) + (i == ua);
      s += count > 0;
      repeated += count > 1;
    }
    if (used != all || floor > UINT32_MAX - (s - 1))
      return false;
    floor += s - 1;
    if (repeated < 2)
      return true;
    unsigned other = 4;
    for (unsigned i = 0; i < 4; ++i)
      if (i != ua && (color[i] & ~leaf)) {
        if (other != 4)
          return false;
        other = i;
      }
    if (other == 4)
      return false;
    return require_base(color[other] & ~leaf, (color[other] & leaf) != 0,
                        (color[ua] & leaf) != 0);
  }
  bool allowed(mask edge) const {
    for (unsigned i = 0; i < length; ++i) {
      const auto &x = nodes[i];
      if (x.contains && !inside(edge, x.m))
        return false;
      if (x.outside && edge != x.m && inside(edge, x.m))
        return false;
    }
    return true;
  }
};

// Counts and mixed-radix receipt. Each junction is refined on its own
// immediate units. Process containing clades first, large units before
// singletons, then break ties by mask. This agrees with S31's one-site
// index for its A,C,G order. The last digit indexes the permitted edges.
struct program {
  hierarchy h{};
  unsigned order[capacity]{}, parent[capacity]{}, degree[capacity]{};
  unsigned place{}, digits{};
  number count{};
  bool prepare(const hierarchy &source) {
    *this = {};
    h = source;
    if (!h.all || !h.length || h.nodes[0].m != (h.all ^ h.leaf))
      return false;
    count.digit[0] = 1;
    auto precedes = [&](unsigned a, unsigned b) {
      const mask x = h.nodes[a].m, y = h.nodes[b].m;
      return singleton(x) != singleton(y) ? !singleton(x) : x < y;
    };
    for (unsigned j = 0; j < h.length; ++j) {
      unsigned pos = j;
      while (pos && precedes(j, order[pos - 1])) {
        order[pos] = order[pos - 1];
        --pos;
      }
      order[pos] = j;
      if (!j)
        continue;
      auto m = h.nodes[j].m;
      unsigned p = 0;
      for (unsigned k = 1; k < h.length; ++k)
        if (k != j && h.nodes[k].m < h.nodes[p].m && inside(m, h.nodes[k].m))
          p = k;
      parent[j] = p;
      ++degree[p];
    }
    for (unsigned i = 0; i < h.length; ++i) {
      if (h.allowed(h.nodes[i].m))
        ++place;
      if (!degree[i])
        continue;
      if (degree[i] < 2)
        return false;
      // All proper, nontrivial unions of the immediate units meet the
      // very same placement tests. Any pair serves as representative
      // because every test mask belongs to the required hierarchy.
      if (degree[i] > 2) {
        mask trial{};
        unsigned got = 0;
        for (unsigned j = 1; j < h.length && got < 2; ++j)
          if (parent[j] == i) {
            trial |= h.nodes[j].m;
            ++got;
          }
        if (h.allowed(trial))
          place += degree[i] - 2;
      }
      for (unsigned j = 1; j < degree[i]; ++j) {
        ++digits;
        if (!count.push(2 * j - 1, 0))
          return false;
      }
    }
    if (!place || !count.push(place, 0))
      return false;
    return digits + 2 == size(h.all);
  }
  unsigned children(unsigned i, mask *units) const {
    unsigned used{};
    for (unsigned j = 0; j < h.length; ++j) {
      unsigned k = order[j];
      if (k && parent[k] == i)
        units[used++] = h.nodes[k].m;
    }
    return used;
  }
  // Parent before child. Two unrelated nontrivial clades use descending
  // mask order, independent of input column order.
  bool unrank(number index, tree &result) const {
    if (!place)
      return false;
    const unsigned final = index.pop(place);
    unsigned picks[maximum]{}, pos = 0;
    for (unsigned i = 0; i < h.length; ++i)
      for (unsigned j = degree[order[i]]; j > 1; --j)
        picks[pos++] = index.pop(2 * j - 3);
    if (!index.empty() || pos != digits)
      return false;
    tree base{};
    for (unsigned j = 0; j < h.length; ++j)
      if (singleton(h.nodes[j].m) && !base.add(h.nodes[j].m))
        return false;
    for (unsigned i = h.length; i--;) {
      auto k = order[i];
      if (!degree[k])
        continue;
      mask units[maximum]{};
      unsigned n = children(k, units);
      tree local{};
      if (!local.add(units[0]))
        return false;
      for (unsigned j = 1; j < n; ++j)
        if (!local.insert(local.edges[picks[--pos]], units[j]))
          return false;
      for (unsigned j = 0; j < local.n; ++j) {
        bool internal = true;
        for (unsigned l = 0; l < n; ++l)
          if (local.edges[j] == units[l])
            internal = false;
        if (internal && !base.add(local.edges[j]))
          return false;
      }
    }
    mask target{};
    unsigned hits = 0;
    for (unsigned i = 0; i < base.n; ++i)
      if (h.allowed(base.edges[i]) && hits++ == final)
        target = base.edges[i];
    if (!target || hits != place || !base.insert(target, h.leaf))
      return false;
    result = base;
    return true;
  }
  bool rank(tree physical, number &result) const {
    if (!place || physical.n != 2 * size(h.all) - 1 ||
        physical.edges[physical.n - 1] != h.all)
      return false;
    tree base = physical;
    mask edge{};
    if (!base.remove(h.leaf, edge))
      return false;
    number value{};
    for (unsigned i = h.length; i--;) {
      unsigned k = order[i];
      if (!degree[k])
        continue;
      mask units[maximum]{};
      unsigned n = children(k, units);
      tree local{};
      for (unsigned j = 0; j < base.n; ++j) {
        mask m = base.edges[j];
        if (!inside(m, h.nodes[k].m))
          continue;
        bool proper = false;
        for (unsigned l = 0; l < n; ++l)
          if (m != units[l] && inside(m, units[l]))
            proper = true;
        if (!proper && !local.add(m))
          return false;
      }
      if (local.n != 2 * n - 1)
        return false;
      unsigned picks[maximum]{};
      for (unsigned j = n - 1; j > 0; --j) {
        mask sibling{};
        if (!local.remove(units[j], sibling))
          return false;
        unsigned p = 0;
        while (p < local.n && local.edges[p] != sibling)
          ++p;
        if (p == local.n || p >= 2 * j - 1)
          return false;
        picks[j] = p;
      }
      for (unsigned j = 1; j < n; ++j)
        if (!value.push(2 * j - 1, picks[j]))
          return false;
    }
    unsigned p = 0;
    for (unsigned i = 0; i < base.n; ++i)
      if (base.edges[i] < edge && h.allowed(base.edges[i]))
        ++p;
    tree replay{};
    if (!h.allowed(edge) || p >= place || !value.push(place, p) ||
        !unrank(value, replay) || !physical.same(replay))
      return false;
    result = value;
    return true;
  }
};
} // namespace matsen::family::insertion
