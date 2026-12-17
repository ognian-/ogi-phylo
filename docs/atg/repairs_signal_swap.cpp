#define ATTACHMENT_LIBRARY
#include "repairs_signal.cpp"
#undef ATTACHMENT_LIBRARY

struct Conditional {
  std::array<Bits, 4> end;
  Bits zero, one;
};
using Path = std::vector<Conditional>;

static Bits add(const Bits &a, const Bits &b, uint64_t miss) {
  Bits c;
  for (int q = 0; q < 4; q++)
    c[q] = (a[q] & b[q]) | ((a[q] | b[q]) & miss);
  return c;
}
struct Interchange : Lab {
  std::vector<Path> paths;
  Interchange(int leaves, int sites)
      : Lab(leaves, sites), paths(ua + 1, Path(words)) {}
  void start(Path &out, const Mask &profile) {
    for (int j = 0; j < words; j++)
      for (int k = 0; k < 4; k++) {
        out[j].end[k] = {};
        out[j].end[k][k] = ~uint64_t(0);
        out[j].zero[k] = profile[j][k];
        out[j].one[k] = ~profile[j][k];
      }
  }
  int advance(const Path &in, const Mask &sibling, Path &out) {
    int charge = 0;
    for (int j = 0; j < words; j++) {
      uint64_t all = ~uint64_t(0);
      const auto &p = in[j];
      auto &q = out[j];
      Bits two;
      for (int k = 0; k < 4; k++) {
        const auto hit = clash(p.end[k], sibling[j]);
        q.end[k] = add(p.end[k], sibling[j], hit);
        q.zero[k] = p.zero[k] & ~hit;
        q.one[k] = (p.one[k] & ~hit) | (p.zero[k] & hit);
        two[k] = (~(p.zero[k] | p.one[k]) & ~hit) | (p.one[k] & hit);
        all &= ~q.zero[k];
      }
      charge += std::popcount(all);
      for (int k = 0; k < 4; k++) {
        q.zero[k] |= all & q.one[k];
        q.one[k] = (q.one[k] & ~all) | (two[k] & all);
      }
    }
    return charge;
  }
  int finish(const Path &path, const Mask &a, const Mask &b,
             const Mask &sibling, int limit) {
    int charge = 0;
    for (int j = 0; j < words; ++j) {
      auto clash2 = clash(a[j], sibling[j]);
      auto merged = add(a[j], sibling[j], clash2);
      const auto &p = path[j];
      uint64_t zero = 0, one = 0;
      for (int k = 0; k < 4; k++) {
        auto mismatch = clash(p.end[k], merged);
        uint64_t in = b[j][k];
        zero |= p.zero[k] & in & ~mismatch;
        one |= (p.zero[k] & (in | ~mismatch)) | (p.one[k] & in & ~mismatch);
      }
      charge +=
          std::popcount(clash2) + std::popcount(~zero) + std::popcount(~one);
      if (charge > limit)
        break;
    }
    return charge;
  }
  int best;
  int x = -1, a = -1, y = -1, b = -1;
  int start_score;
  uint64_t comparisons = 0, better = 0, same = 0;
  void walk(int v, int par, int depth, int price0, int origin, int cut) {
    if (leaf(v))
      return;
    auto [l, r] = branches(v, par);
    const auto &path = paths[depth];
    for (auto [detach, other] : {Edge{l, r}, Edge{r, l}}) {
      const auto &sibling = direction(other, v);
      if (std::minmax(origin, cut) < std::minmax(v, detach)) {
        ++comparisons;
        const auto &A = direction(cut, origin), &B = direction(detach, v);
        const int offset = price0 + sibling.cost + B.cost;
        const int total =
            offset + finish(path, A.profile, B.profile, sibling.profile,
                            start_score - offset);
        if (total == start_score)
          ++same;
        if (total < start_score)
          ++better;
        if (total < best) {
          best = total;
          x = origin;
          a = cut;
          y = v;
          b = detach;
        }
      }
      if (!leaf(detach)) {
        int delta = advance(path, sibling.profile, paths[depth + 1]);
        walk(detach, v, depth + 1, price0 + sibling.cost + delta, origin, cut);
      }
    }
  }
  void evaluate(int i, int h) {
    for (int it = 0; it < h; it++) {
      reset();
      best = start_score = price();
      comparisons = better = same = 0;
      x = a = y = b = -1;
      for (int v = n; v < ua; v++)
        for (int u : adj[v]) {
          auto [l, r] = branches(v, u);
          for (auto [next, other] : {Edge{l, r}, Edge{r, l}}) {
            if (leaf(next))
              continue;
            const auto &sibling = direction(other, v);
            start(paths[0], sibling.profile);
            walk(next, v, 0, sibling.cost + direction(u, v).cost, v, u);
          }
        }
      assert(comparisons == uint64_t(2 * n - 1) * (n - 1) - 3 * (n - 1));
      std::cout << "pass " << i << " " << it << " " << start_score << " "
                << best << " " << comparisons << " " << better << " " << same
                << " " << x << " " << a << " " << y << " " << b << "\n"
                << std::flush;
      if (best == start_score)
        break;
      unlink(x, a);
      unlink(y, b);
      connect(x, b);
      connect(y, a);
      assert(price() == best);
    }
    dump(i, price());
  }
};
int main() {
  int n, m, k, h;
  uint64_t seed;
  if (!(std::cin >> n >> m >> k >> h >> seed) || n < 2 || m < 1 || k < 1 ||
      h < 1)
    return 1;
  Interchange s(n, m);
  for (int i = 0; i < k; i++) {
    s.read_tree();
    s.evaluate(i, h);
  }
}
