#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <map>
#include <memory>
#include <vector>

using V = std::vector<int>;
using Matrix = std::vector<V>;
constexpr int BIG = 1 << 20;
template <class F> void bits(int mask, F f) {
  for (; mask; mask &= mask - 1)
    f(std::countr_zero(unsigned(mask)));
}
struct States {
  int n, full;
  V neighbors;
  std::vector<uint8_t> connected;
  Matrix sup;
  V free;
  explicit States(V dims) : n(1) {
    for (int d : dims)
      n *= d;
    assert(n <= 16);
    full = (1 << n) - 1;
    neighbors.assign(n, 0);
    for (int i = 0; i < n; ++i) {
      int stride = 1;
      for (int d : dims) {
        int a = (i / stride) % d;
        for (int b = 0; b < d; ++b)
          if (a != b)
            neighbors[i] |= 1 << (i + (b - a) * stride);
        stride *= d;
      }
    }
    connected.resize(full + 1);
    sup.resize(full + 1);
    free.assign(full + 1, -1);
    for (int mask = 1; mask <= full; mask++) {
      int reached = mask & -mask;
      for (int open = reached; open;) {
        int t = open & -open;
        int extra = neighbors[std::countr_zero(unsigned(t))] & mask & ~reached;
        reached |= extra;
        open = (open ^ t) | extra;
      }
      connected[mask] = reached == mask;
    }
  }
  const V &sets(int required) {
    auto &list = sup[required];
    if (!list.empty())
      return list;
    int extra = full ^ required;
    for (int t = extra;; t = (t - 1) & extra) {
      if (connected[required | t])
        list.push_back(required | t);
      if (!t)
        break;
    }
    std::reverse(list.begin(), list.end());
    return list;
  }
  int unrestricted(int z) {
    if (free[z] < 0) {
      free[z] = BIG;
      for (int t : sets(z))
        free[z] = std::min(free[z], std::popcount(unsigned(t)) - 1);
    }
    return free[z];
  }
};
struct Work {
  int n, m, h, k;
  Matrix data, children, labels, targets;
  V dims, home, site;
  V observation, mark;
  std::vector<std::array<int, 16>> dp;
  std::map<V, std::unique_ptr<States>> cache;
  uint64_t tries = 0, projections = 0, larger = 0, tight = 0, cut = 0;
  void read() {
    std::cin >> n >> m >> h >> k;
    data.assign(m, V(n));
    dims.resize(m);
    site.resize(m);
    home.resize(m);
    for (int a = 0; a < m; ++a) {
      std::cin >> site[a] >> dims[a] >> home[a];
      for (int &v : data[a]) {
        std::cin >> v;
        assert(0 <= v && v < dims[a]);
      }
    }
    children.resize(h);
    labels.resize(h);
    observation.resize(h);
    mark.resize(h);
    dp.resize(h);
    for (int i = 0; i < h; i++) {
      int nc, nt;
      std::cin >> nc >> nt;
      children[i].resize(nc);
      labels[i].resize(nt);
      for (int &v : children[i]) {
        std::cin >> v;
        assert(v < i);
      }
      for (int &v : labels[i])
        std::cin >> v;
    }
    targets.assign(k, V(m));
    for (auto &t : targets)
      for (int &v : t)
        std::cin >> v;
    assert(std::cin);
  }
  void solve(const V &ids, bool full) {
    V d;
    int size = 1;
    for (int i : ids) {
      size *= dims[i];
      d.push_back(dims[i]);
    }
    if (size > 16)
      return;
    auto &item = cache[d];
    if (!item)
      item = std::make_unique<States>(d);
    auto &st = *item;
    ++projections;
    int all = 0;
    for (int node = 0; node < h; ++node) {
      int obs = 0;
      for (int leaf : labels[node]) {
        int state = 0, stride = 1;
        for (int i : ids) {
          state += stride * data[i][leaf];
          stride *= dims[i];
        }
        obs |= 1 << state;
      }
      all |= obs;
      bool simple = true;
      for (int j : children[node]) {
        obs |= mark[j];
        if (!mark[j])
          simple = false;
      }
      if (simple && std::has_single_bit(unsigned(obs))) {
        mark[node] = obs;
        continue;
      }
      mark[node] = 0;
      auto &local = dp[node];
      local.fill(BIG);
      int upper = BIG;
      for (int z : st.sets(obs)) {
        ++tries;
        int cost = std::popcount(unsigned(z)) - 1;
        if (cost > upper + int(ids.size()))
          continue;
        for (int child : children[node])
          if (!mark[child]) {
            int add = BIG;
            bits(z, [&](int state) { add = std::min(add, dp[child][state]); });
            cost += add;
          }
        upper = std::min(upper, cost);
        bits(z,
             [&](int state) { local[state] = std::min(local[state], cost); });
      }
      // Extending a boundary by one unit mutation per coordinate always
      // suffices.
      for (int stride = 1; int dim : d) {
        for (int i = 0; i < size; ++i)
          if ((i / stride) % dim == 0) {
            int best = BIG;
            for (int j = 0; j < dim; j++)
              best = std::min(best, local[i + j * stride]);
            for (int j = 0; j < dim; j++)
              local[i + j * stride] = std::min(local[i + j * stride], best + 1);
          }
        stride *= dim;
      }
    }
    int lower = st.unrestricted(all);
    int value =
        mark.back() ? 0 : *std::min_element(dp.back().begin(), dp.back().end());
    int price = 0, mincost = BIG;
    for (int i : ids)
      price += home[i];
    for (const auto &q : targets) {
      int budget = 0;
      for (int i : ids)
        budget += q[i];
      mincost = std::min(mincost, budget);
    }
    assert(lower <= value && value <= price);
    larger += value > lower;
    tight += value == mincost;
    cut += value > mincost;
    if (full || value >= mincost || (value >= mincost - 1 && value > lower)) {
      std::cout << value << " " << lower << " " << price << " " << mincost;
      for (int i : ids)
        std::cout << " " << site[i];
      std::cout << "\n";
    }
  }
};
int main() {
  Work s;
  s.read();
  int n, full;
  std::cin >> n >> full;
  for (int x = 0; x < n; ++x) {
    int count;
    std::cin >> count;
    V idx(count);
    for (auto &i : idx)
      std::cin >> i;
    s.solve(idx, full);
  }
  assert(std::cin);
  std::cerr << s.projections << " " << s.tries << " " << s.larger << " "
            << s.tight << " " << s.cut << "\n";
}
