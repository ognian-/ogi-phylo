// Exhaustive rooted SPR prices on one binary tree under a fixed reference.
// The Python side packs only informative columns and pads with a common state.
#include <algorithm>
#include <bit>
#include <cstdint>
#include <vector>

namespace {
struct Mask {
  uint64_t a, c, g, t;
};
Mask join(Mask l, Mask r) {
  Mask s{l.a & r.a, l.c & r.c, l.g & r.g, l.t & r.t};
  uint64_t take = ~(s.a | s.c | s.g | s.t);
  return {s.a | ((l.a | r.a) & take), s.c | ((l.c | r.c) & take),
          s.g | ((l.g | r.g) & take), s.t | ((l.t | r.t) & take)};
}
void merge(Mask *dest, const Mask *l, const Mask *r, int count) {
  for (int k = 0; k < count; ++k)
    dest[k] = join(l[k], r[k]);
}
int missing(const Mask *l, const Mask *r, const Mask *cut, int count) {
  int cost = 0;
  for (int k = 0; k < count; ++k) {
    Mask m = join(l[k], r[k]), t = cut[k];
    cost +=
        std::popcount(~((m.a & t.a) | (m.c & t.c) | (m.g & t.g) | (m.t & t.t)));
  }
  return cost;
}
} // namespace

extern "C" int all_spr(int n, int width, const int *left, const int *right,
                       const uint64_t *tips, int32_t *out) {
  if (n < 3 || n > 5000 || width < 1 || width > 5000)
    return -1;
  const int root = 2 * n - 2;
  std::vector<int> parent(root + 1, -1);
  std::vector<uint8_t> alive(root + 1);
  for (int v = n; v <= root; ++v) {
    for (int x : {left[v], right[v]}) {
      if (x < 0 || x >= v || parent[x] != -1)
        return -2;
      parent[x] = v;
    }
  }
  std::vector<Mask> up((root + 1) * width), down((root + 1) * width);
  auto inside = [&](int v) { return up.data() + v * width; };
  auto outside = [&](int v) { return down.data() + v * width; };
  for (int i = 0; i <= n; ++i) {
    auto slot = i == n ? outside(root) : inside(i);
    for (int j = 0; j < width; ++j) {
      auto m = tips + 4 * (i * width + j);
      slot[j] = {m[0], m[1], m[2], m[3]};
    }
  }
  for (int cut = 0; cut < root; ++cut) {
    int p = parent[cut];
    int sib = left[p] + right[p] - cut;
    for (int v = n; v <= root; ++v) {
      if (v == p)
        std::copy_n(inside(sib), width, inside(p));
      else
        merge(inside(v), inside(left[v]), inside(right[v]), width);
    }
    alive[root] = 1;
    for (int v = root; v >= n; --v) {
      int a = left[v], b = right[v];
      alive[a] = alive[b] = alive[v];
      if (!alive[v])
        continue;
      if (v == p) {
        alive[cut] = 0;
        std::copy_n(outside(v), width, outside(sib));
      } else {
        merge(outside(a), inside(b), outside(v), width);
        merge(outside(b), inside(a), outside(v), width);
      }
    }
    // Suppressing p and attaching on sib's edge reconstructs the original
    // topology. Subtract that attachment price to cancel all other costs.
    int old = missing(inside(sib), outside(sib), inside(cut), width);
    for (int target = 0; target <= root; ++target) {
      out[cut * (root + 1) + target] =
          (!alive[target] || target == p)
              ? INT32_MAX
              : missing(inside(target), outside(target), inside(cut), width) -
                    old;
    }
  }
  return 0;
}
