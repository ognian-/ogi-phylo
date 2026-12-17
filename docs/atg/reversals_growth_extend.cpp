// Greedy proposals over enlarged alphabets. Price chosen supports separately.
#include <algorithm>
#include <array>
#include <cstdint>
#include <random>

extern "C" int enlarge(const int *group, const int *cost, const int *active,
                       int count, int seed, int loops, int *out) {
  constexpr int T = 298, S = 667, K = 32;
  if (count <= 0 || count > S || loops <= 0 || loops > 128)
    return -1;
  for (int k = 0; k < S * T; ++k)
    if (group[k] < 0 || group[k] >= K)
      return -1;
  std::mt19937 rng(seed);
  int rows = 0;
  int seen[K * T]{};
  for (int h = 0; h < loops; ++h)
    for (int start = 0; start < count; ++start) {
      int current[T]{};
      int sites[32]{}, price = 0, n = 1;
      auto first = active[start];
      if (first < 0 || first >= S)
        return -1;
      for (int j = 0; j < 32; ++j) {
        int pick = first;
        if (j) {
          int round = h * count + start;
          uint64_t bias = 0;
          for (int u = 0; u < count; ++u) {
            int i = active[u];
            if (i < 0 || i >= S)
              return -1;
            auto v = group + T * i;
            int at = 1 + u + count * (j + 32 * round);
            int gain = -n;
            for (int t = 0; t < T; ++t) {
              int code = current[t] * K + v[t];
              gain += seen[code] != at;
              seen[code] = at;
            }
            if (!gain)
              continue;
            int profit = gain - cost[i];
            if (profit < -1)
              continue;
            unsigned jitter = rng() >> 4;
            uint64_t score = uint64_t(2 + profit) * 268435456u + jitter;
            if (score > bias) {
              bias = score;
              pick = i;
            }
          }
          if (!bias)
            break;
        }
        sites[j] = pick;
        price += cost[pick];
        int labels[K * T]{};
        n = 0;
        for (int t = 0; t < T; ++t) {
          int code = current[t] * K + group[pick * T + t];
          if (!labels[code])
            labels[code] = ++n;
          current[t] = labels[code] - 1;
        }
        if (j && n >= price &&
            (j < 6 || n > price + 1 || rng() % 6 == 0 || j == 31)) {
          auto row = out + 65 * rows++;
          row[0] = j + 1;
          std::copy(sites, sites + j + 1, row + 1);
          std::sort(row + 1, row + j + 2);
        }
        if (n > price + 1 || n == T || (j >= 5 && n < price - 1))
          break;
      }
    }
  return rows;
}
