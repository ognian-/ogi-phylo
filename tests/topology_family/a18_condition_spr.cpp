// Offline contact oracle. Enumerate disjoint rooted SPR edits on one
// named binary tree. Every input tree has already passed its mask checks.
#include <stdint.h>
#include <string.h>

namespace {
constexpr int N = 320, W = 64, B = 2048;
constexpr uint64_t bits = UINT64_C(0x1111111111111111);
using Mask = uint64_t[5];

struct Profile {
  uint64_t s[W];
  int price;
};

struct Solver {
  Profile inside[2 * N], outside[2 * N];
  int parent[2 * N];
  int n, width, ceiling;
  const uint32_t* child;
  const Mask* clade;
  const uint8_t* required;
  const Mask* blocked[B]{};
  uint64_t* result;
  uint64_t count{}, used{}, joins{};

  static unsigned hash(const Mask& key) {
    auto x = key[0];
    for (unsigned i = 1; i < 5; ++i) x = 11995408973635179863ULL * x + key[i];
    x = (x ^ (x >> 31)) * 0x9e3779b97f4a7c15ULL;
    return unsigned(x ^ (x >> 33)) % B;
  }
  bool forbidden(int a, int b) const {
    // All changed clades either gain a disjoint cut or lose a subset.
    Mask key;
    for (int i = 0; i < 5; ++i) key[i] = clade[a][i] ^ clade[b][i];
    for (unsigned h = hash(key); blocked[h]; h = (h + 1) % B)
      if (!memcmp(*blocked[h], key, sizeof(key))) return true;
    return false;
  }
  static uint64_t empty(uint64_t x) {
    return ~(x | (x >> 1) | (x >> 2) | (x >> 3)) & bits;
  }
  void combine(const Profile& a, const Profile& b, Profile& c) {
    ++joins;
    c.price = a.price + b.price;
    for (int i = 0; i < width; ++i) {
      auto x = a.s[i], y = b.s[i], z = x & y;
      const auto d = empty(z) & ~empty(x | y);
      c.s[i] = z | ((x | y) & (15 * d));
      c.price += __builtin_popcountll(d);
    }
  }

  void visit(int cut, int graft, const Profile& rest, bool sibling) {
    if (forbidden(cut, graft)) return;
    if (!sibling) {
      const auto& a = inside[cut];
      const auto& b = inside[graft];
      int score = a.price + b.price + rest.price;
      // One junction with three coherent components. At each site, pay
      // zero for a common state, one for a shared pair, two otherwise.
      for (int i = 0; i < width; ++i) {
        auto x = a.s[i], y = b.s[i], z = rest.s[i];
        auto xyz = empty(x & y & z);
        auto pair = empty((x & y) | (x & z) | (y & z));
        score += __builtin_popcountll((xyz & ~empty(x)) | ((pair & ~empty(x)) << 1));
      }
      ++count;
      if (score <= ceiling)
        result[used++] = (uint64_t(score) << 32) | (uint64_t(cut) << 16) | unsigned(graft);
    }
    // A strict ancestor of the graft gains the cut and loses its
    // old mask. Grafting immediately above a required child is allowed.
    if (graft < n || required[graft]) return;
    const auto* c = child + 2 * (graft - n);
    Profile next;
    for (unsigned i = 0; i < 2; ++i) {
      combine(rest, inside[c[i ^ 1]], next);
      visit(cut, int(c[i]), next, false);
    }
  }
  int solve(int bans, const uint64_t* seq, uint64_t* stats) {
    const int root = 2*n - 2;
    for (int j = 0; j < bans; ++j) {
      const auto& key = clade[root + 1 + j];
      unsigned h = hash(key);
      while (blocked[h]) h = (h + 1) % B;
      blocked[h] = &key;
    }
    for (int j = 0; j <= n; ++j) {
      auto& p = j == n ? outside[root] : inside[j];
      memcpy(p.s, seq + j * width, width * sizeof(uint64_t));
      p.price = 0;
    }
    for (int j = n; j <= root; ++j) {
      const auto* c = child + (j - n) * 2;
      if (c[0] >= unsigned(j) || c[1] >= unsigned(j)) return -2;
      parent[c[0]] = parent[c[1]] = j;
      combine(inside[c[0]], inside[c[1]], inside[j]);
    }
    Profile top;
    combine(inside[root], outside[root], top);
    for (int j = root; j >= n; --j) {
      const auto* c = child + 2 * (j - n);
      for (unsigned i = 0; i < 2; ++i)
        combine(outside[j], inside[c[i ^ 1]], outside[c[i]]);
    }
    for (int cut = 0; cut < root; ++cut) {
      int branch = cut;
      Profile residual;
      while (branch != root) {
        const int p = parent[branch];
        const auto* c = child + 2 * (p - n);
        const int sib = int(c[0] ^ c[1]) ^ branch;
        if (branch == cut) {
          visit(cut, sib, outside[p], true);
          combine_copy(inside[sib], residual);
        } else {
          Profile rest;
          combine(outside[p], residual, rest);
          visit(cut, sib, rest, false);
          combine(residual, inside[sib], residual);
        }
        // Above p, p itself is lost. Unless suppressed as the cut's
        // immediate parent, p minus cut becomes a new clade.
        if (required[p] || (branch != cut && forbidden(cut, p))) break;
        branch = p;
      }
    }
    stats[0] = used;
    stats[1] = count;
    stats[2] = joins;
    return top.price;
  }
  void combine_copy(const Profile& a, Profile& b) const {
    memcpy(b.s, a.s, width * sizeof(uint64_t));
    b.price = a.price;
  }
};
}  // namespace

extern "C" int a18_spr(int n, int width, int bans, int ceiling,
                       const uint32_t* child, const uint64_t* seq, const uint64_t* mask,
                       const uint8_t* required, uint64_t* result, uint64_t* stats) {
  if (n < 2 || n > N || width < 1 || width > W || bans < 0 || bans >= B / 2) return -1;
  Solver trial;
  trial.n = n;
  trial.width = width;
  trial.ceiling = ceiling;
  trial.child = child;
  trial.clade = reinterpret_cast<const Mask*>(mask);
  trial.required = required;
  trial.result = result;
  return trial.solve(bans, seq, stats);
}
