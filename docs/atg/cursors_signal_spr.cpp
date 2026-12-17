// Research scan of exact attachment prices on binary trees. Fixed UA, unit DNA.
// Input has the active reference, observed rows and child-before-parent joins.
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using Bits = std::array<uint64_t, 4>;
using Child = std::array<int, 2>;
using Mask = std::vector<Bits>;
using Tree = std::vector<Child>;

static int merge(const Mask &a, const Mask &b, Mask &target) {
  int cost = 0;
  for (size_t j = 0; j < a.size(); j++) {
    Bits p;
    uint64_t overlap = 0;
    for (int k = 0; k < 4; k++)
      overlap |= p[k] = a[j][k] & b[j][k];
    cost += std::popcount(~overlap);
    for (int k = 0; k < 4; k++)
      target[j][k] = p[k] | ((a[j][k] | b[j][k]) & ~overlap);
  }
  return cost;
}

// The optimal insertion states on edge a--b are the Fitch join of its two
// incoming masks. Connecting q costs one exactly when that set misses q.
static int surcharge(const Mask &a, const Mask &b, const Mask &q) {
  int cost = 0;
  for (size_t j = 0; j < a.size(); j++) {
    uint64_t parents = 0, triple = 0, pairs = 0;
    for (int k = 0; k < 4; k++) {
      const auto x = a[j][k], y = b[j][k], z = q[j][k];
      parents |= x & y;
      triple |= x & y & z;
      pairs |= (x | y) & z;
    }
    cost += std::popcount(~(triple | (~parents & pairs)));
  }
  return cost;
}

static uint64_t mix(uint64_t x) {
  x += 0x9e3779b97f4a7c15ULL;
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

struct Move {
  int price = INT32_MAX, cut = -1, edge = -1;
};

struct Scan {
  int n, m, root;
  Tree tree;
  std::vector<Mask> down, orig, up;
  Mask ref, tmp;
  std::vector<int> costs, parent, stack;

  Scan(int leaves, int sites)
      : n(leaves), m(sites), root(n * 2 - 2), tree(root + 1),
        down(root + 1, Mask((m + 63) / 64)), orig(down), up(down), ref(down[0]),
        tmp(ref), costs(root + 1), parent(root + 1, -1) {
    read(ref);
    for (int i = 0; i < n; ++i)
      read(down[i]);
  }
  void read(Mask &p) {
    std::string row;
    std::cin >> row;
    assert(int(row.size()) == m);
    // Padding is a constant reference site.
    for (int i = 0; i < int(p.size()) * 64; i++) {
      int b = i < m ? int(row[i] - '0') : 0;
      assert(b >= 0 && b < 4);
      p[i / 64][b] |= uint64_t{1} << (i % 64);
    }
  }
  void update(int i) {
    const auto [x, y] = tree[i];
    costs[i] = costs[x] + costs[y] + merge(down[x], down[y], down[i]);
  }
  int init() {
    std::fill(parent.begin(), parent.end(), -1);
    for (int i = n; i <= root; i++) {
      for (int c : tree[i]) {
        assert(c >= 0 && c < i && parent[c] == -1);
        parent[c] = i;
      }
      update(i);
    }
    orig[root] = ref;
    for (int i = root; i >= n; i--) {
      const auto [x, y] = tree[i];
      merge(orig[i], down[x], orig[y]);
      merge(orig[i], down[y], orig[x]);
    }
    return costs[root] + merge(ref, down[root], tmp);
  }
  void detach(int c) {
    const int p = parent[c], a = parent[p], s = tree[p][tree[p][0] == c];
    if (a != -1)
      tree[a][tree[a][0] != p] = s;
    for (int i = a; i != -1; i = parent[i])
      update(i);
  }
  void restore(int c) {
    const int p = parent[c], a = parent[p], s = tree[p][tree[p][0] == c];
    if (a != -1)
      tree[a][tree[a][0] != s] = p;
    for (int i = a; i != -1; i = parent[i])
      update(i);
  }
  void apply(Move move) {
    const int detached = move.cut, edge = move.edge, p = parent[detached],
              s = tree[p][tree[p][0] == detached];
    detach(detached);
    Tree result(root + 1);
    int next = n;
    auto visit = [&](auto &&self, int u) -> int {
      int base = u;
      if (u >= n) {
        int left = self(self, tree[u][0]);
        int right = self(self, tree[u][1]);
        base = next++;
        result[base] = {left, right};
      }
      if (u == edge) {
        const int sub = self(self, detached);
        result[next] = {base, sub};
        return next++;
      }
      return base;
    };
    int v = visit(visit, p == root ? s : root);
    assert(v == root && next == root + 1);
    tree.swap(result);
    assert(init() == move.price);
  }
  void run(int index, int horizon, uint64_t seed) {
    int initial = init();
    for (int round = 0; round < horizon; round++) {
      int start = init();
      Move best{start}, direct{start}, choice;
      uint64_t priority = 0;
      int queries = 0, ties = 0, strict = 0, selected = 0, recovered = 0,
          off_peak = 0;
      for (int c = 0; c < root; c++) {
        const int p = parent[c], s = tree[p][tree[p][0] == c];
        detach(c);
        const int rem = p == root ? s : root;
        const int offset = costs[c] + costs[rem] + merge(ref, down[rem], tmp);
        up[rem] = ref;
        stack.clear();
        stack.push_back(rem);
        using Offer = std::array<int, 3>;
        constexpr Offer vacant{INT32_MAX, 0, 0};
        std::array<Offer, 2> shortlist{vacant, vacant};
        while (!stack.empty()) {
          int v = stack.back();
          stack.pop_back();
          int price = offset + surcharge(down[v], up[v], down[c]);
          if (v == s)
            assert(price == start);
          else {
            ++queries;
            const int predicted = offset + surcharge(down[v], orig[v], down[c]);
            if (predicted != price)
              ++off_peak;
            if (price < best.price)
              best = {price, c, v};
            if (price < start)
              ++strict;
            if (price == start) {
              ++ties;
              const uint64_t key =
                  mix(seed + round * uint64_t(312113) + c * uint64_t(4096) + v);
              if (key > priority) {
                choice = {price, c, v};
                priority = key;
              }
            }
            Offer offer{predicted, v, price};
            for (auto &position : shortlist)
              if (offer < position)
                std::swap(position, offer);
          }
          if (v >= n) {
            const auto [x, y] = tree[v];
            merge(up[v], down[x], up[y]);
            merge(up[v], down[y], up[x]);
            stack.push_back(y);
            stack.push_back(x);
          }
        }
        for (auto [key, v, price] : shortlist)
          if (key != INT32_MAX) {
            ++selected;
            if (price < start)
              ++recovered;
            if (price < direct.price)
              direct = {price, c, v};
          }
        restore(c);
      }
      if (best.price < start)
        choice = best;
      std::cout << index << " " << round << " " << initial << " " << start
                << " " << best.price << " " << direct.price << " " << queries
                << " " << selected << " " << strict << " " << recovered << " "
                << ties << " " << off_peak << " " << choice.cut << " "
                << choice.edge << "\n"
                << std::flush;
      if (choice.cut < 0)
        break;
      apply(choice);
    }
    std::cout << "tree " << index << " " << init();
    for (int i = n; i <= root; ++i)
      std::cout << " " << tree[i][0] << " " << tree[i][1];
    std::cout << "\n" << std::flush;
  }
};

int main() {
  int n, m, k, h;
  uint64_t seed;
  if (!(std::cin >> n >> m >> k >> h >> seed) || n < 2 || m < 1 || k < 1 ||
      h < 1)
    return 1;
  Scan scan(n, m);
  for (int i = 0; i < k; i++) {
    for (int j = n; j <= scan.root; j++)
      if (!(std::cin >> scan.tree[j][0] >> scan.tree[j][1]))
        return 1;
    scan.run(i, h, mix(seed + i));
  }
}
