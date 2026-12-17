#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <unordered_map>
#include <vector>

// A cut deletes a connection entirely. Keep the exposed Fitch mask and
// the maximal (Pareto) profile of price decreases on requested sites.
using U = uint64_t;
struct Summary {
  std::unordered_map<U, std::vector<U>> by;
  static bool enough(U a, U b) {
    constexpr U guard = 0x8888888888888888ull;
    return (((a | guard) - b) & guard) == guard;
  }
  void add(U mask, U decrease) {
    auto &list = by[mask];
    for (U q : list)
      if (enough(q, decrease))
        return;
    std::erase_if(list, [&](U q) { return enough(decrease, q); });
    list.push_back(decrease);
  }
};
constexpr int limit = 5;
struct Table {
  U identity = 0;
  std::array<Summary, limit + 1> at;
  void drop() {
    for (int k = limit - 1; k >= 0; k--)
      for (const auto &[key, v] : at[k].by)
        for (auto d : v)
          at[k + 1].add(0, d);
  }
};
constexpr U unit = 0x1111111111111111ull;
std::pair<U, U> merge(U a, U b, U active) {
  if (!a || !b)
    return {a | b, 0};
  U inter = a & b;
  U clash = active & ~(inter | (inter >> 1) | (inter >> 2) | (inter >> 3));
  return {inter | ((a | b) & (15 * clash)), clash};
}
int main() {
  int n, m, k;
  while (std::cin >> n >> m >> k) {
    std::vector<std::vector<int>> raw(n, std::vector<int>(m));
    for (auto &row : raw)
      for (auto &a : row)
        std::cin >> a;
    std::vector<std::pair<int, int>> child(n - 1);
    for (auto &[a, b] : child)
      std::cin >> a >> b;
    assert(std::cin);
    for (int i = 0; i < k; i++) {
      std::vector<int> sites;
      U need = 0, active = 0;
      for (int j = 0; j < m; j++) {
        int r;
        std::cin >> r;
        if (r > 0 && sites.size() < 16) {
          assert(r <= 7);
          need |= U(r) << (sites.size() * 4);
          active |= U(1) << (sites.size() * 4);
          sites.push_back(j);
        }
      }
      assert(std::cin && need);
      std::vector<Table> all(2 * n - 1);
      for (int t = 0; t < n; t++) {
        U mask = 0;
        for (int p = 0; p < int(sites.size()); p++)
          mask |= U(1) << (4 * p + raw[t][sites[p]]);
        all[t].identity = mask;
        all[t].at[0].add(mask, 0);
        all[t].drop();
      }
      uint64_t probes = 0;
      bool complete = true;
      for (int t = n; t < 2 * n - 1 && complete; t++) {
        auto [i1, i2] = child[t - n];
        assert(i1 < t && i2 < t);
        auto &x = all[i1], &y = all[i2], &z = all[t];
        auto [mask, pre] = merge(x.identity, y.identity, active);
        z.identity = mask;
        for (int l = 0; l <= limit && complete; l++)
          for (int r = 0; l + r <= limit && complete; r++)
            for (const auto &[a, u] : x.at[l].by) {
              if (!complete)
                break;
              for (const auto &[b, v] : y.at[r].by) {
                auto [root, extra] = merge(a, b, active);
                probes += u.size() * v.size();
                if (probes > 3000000) {
                  complete = false;
                  break;
                }
                for (auto d : u)
                  for (auto e : v)
                    z.at[l + r].add(root, d + e + pre - extra);
              }
            }
        if (t < 2 * n - 3)
          z.drop();
        x = Table();
        y = Table();
      }
      int low = limit + 1;
      if (complete) {
        for (int k = 0; k <= limit; k++)
          for (const auto &[s, L] : all.back().at[k].by)
            for (auto d : L)
              if (Summary::enough(d, need))
                low = std::min(low, k);
      } else
        low = -1;
      std::cout << i << " " << sites.size() << " " << low << " " << probes
                << "\n";
    }
  }
}
