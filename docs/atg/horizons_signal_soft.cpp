#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <vector>
using Costs = std::array<int, 4>;
// The final incoming edge extends to the fixed artificial reference.
extern "C" int soft(int n, int cols, const int *raw, int nodes,
                    const int *children, const int *pinned, int *output) {
  constexpr int inf = 1000;
  std::vector<Costs> price(nodes);
  for (int s = 0; s < cols; ++s) {
    auto dna = raw + s * n;
    for (int i = 1; i < n; ++i) {
      price[i].fill(1);
      price[i][dna[i]] = 0;
    }
    const int *c = children;
    for (int i = n; i < nodes; ++i) {
      int d = *c++;
      int lock = pinned ? pinned[(i - n) * cols + s] : -1;
      Costs v{inf, inf, inf, inf};
      if (d == 2) {
        for (int a = 0; a < 4; a++)
          v[a] = price[c[0]][a] + price[c[1]][a];
      } else {
        for (unsigned subset = 1; subset < 16; subset++) {
          if (lock >= 0 && !(subset >> lock & 1))
            continue;
          int cost = std::popcount(subset) - 1;
          for (int k = 0; k < d; ++k) {
            const auto &p = price[c[k]];
            int best = inf;
            for (unsigned x = subset; x; x &= x - 1)
              best = std::min(best, p[std::countr_zero(x)]);
            cost += best;
          }
          for (unsigned x = subset; x; x &= x - 1) {
            auto a = std::countr_zero(x);
            v[a] = std::min(v[a], cost);
          }
        }
      }
      if (lock >= 0) {
        price[i].fill(inf);
        price[i][lock] = v[lock];
      } else {
        int upper = 1 + *std::min_element(v.begin(), v.end());
        for (int a = 0; a < 4; a++)
          price[i][a] = std::min(v[a], upper);
      }
      c += d;
    }
    output[s] = price.back()[dna[0]];
  }
  return 0;
}
