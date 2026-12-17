// Simultaneously add two sites to each retained core. Compute exact diversity
// increments within each core cell, including the interaction of both sites.
// This is an offline nomination rule. The proof checker replays selected rows.
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace {
struct delta {
  int a, b, diversity;
  double score;
};
struct variable {
  int index, states;
  uint64_t bits[4][8]{};
};
struct scan {
  int tips, columns, n;
  const uint8_t *codes;
  const int *ids;
  const double *cost;
  std::vector<std::pair<uint64_t, int>> labels;
  std::vector<int> gain, interaction;
  std::vector<variable> varying;
  std::vector<delta> ranked;
  std::mt19937 gen;
  int score(const int *core, int keep, int *out, double noise) {
    if (core[0] < 0 || core[0] > 30)
      return 0;
    labels.clear();
    gain.assign(n, 0);
    interaction.assign(n * n, 0);
    for (int j = 1; j <= core[0]; ++j)
      if (core[j] < 0 || core[j] >= columns ||
          (j > 1 && core[j] <= core[j - 1]))
        return 0;
    for (int t = 0; t < tips; ++t) {
      uint64_t mask = 0;
      for (int j = 0; j < core[0]; ++j)
        mask |= uint64_t{codes[core[j + 1] * tips + t]} << (j * 2);
      labels.emplace_back(mask, t);
    }
    std::sort(labels.begin(), labels.end());
    int base = 0;
    for (int lo = 0, hi; lo < tips; lo = hi) {
      ++base;
      hi = lo + 1;
      while (hi < tips && labels[hi].first == labels[lo].first)
        ++hi;
      if (hi - lo < 2)
        continue;
      varying.clear();
      int words = (hi - lo + 63) / 64;
      for (int j = 0; j < n; ++j) {
        auto site = codes + ids[j] * tips;
        bool same = true;
        for (int k = lo + 1; k < hi; ++k)
          if (site[labels[k].second] != site[labels[lo].second]) {
            same = false;
            break;
          }
        if (same)
          continue;
        int seen = 0;
        variable v{};
        for (int k = lo; k < hi; ++k) {
          int c = site[labels[k].second];
          seen |= 1 << c;
          v.bits[c][(k - lo) / 64] |= uint64_t{1} << ((k - lo) % 64);
        }
        v.states = seen;
        v.index = j;
        int count = std::popcount(unsigned(seen));
        gain[j] += count - 1;
        for (const auto &u : varying) {
          int both = 0;
          for (unsigned a = unsigned(v.states); a; a &= a - 1) {
            auto x = v.bits[std::countr_zero(a)];
            for (unsigned b = unsigned(u.states); b; b &= b - 1) {
              auto y = u.bits[std::countr_zero(b)];
              for (int m = 0; m < words; ++m)
                if (x[m] & y[m]) {
                  ++both;
                  break;
                }
            }
          }
          interaction[u.index * n + j] +=
              both - count - std::popcount(unsigned(u.states)) + 1;
        }
        varying.push_back(v);
      }
    }
    ranked.clear();
    for (int i = 0; i < n; ++i)
      if (std::binary_search(core + 1, core + core[0] + 1, ids[i]))
        gain[i] = -1;
    for (int i = 0; i < n; ++i)
      if (gain[i] >= 0) {
        for (int j = i + 1; j < n; ++j)
          if (gain[j] >= 0) {
            int d = base + gain[i] + gain[j] + interaction[i * n + j];
            double score = d - cost[ids[i]] - cost[ids[j]] +
                           noise * std::ldexp(double(gen()), -32);
            ranked.push_back({ids[i], ids[j], d, score});
          }
      }
    keep = std::min<int>(keep, ranked.size());
    std::partial_sort(ranked.begin(), ranked.begin() + keep, ranked.end(),
                      [](auto &x, auto &y) { return x.score > y.score; });
    for (int j = 0; j < keep; ++j) {
      out[3 * j] = ranked[j].a;
      out[3 * j + 1] = ranked[j].b;
      out[3 * j + 2] = ranked[j].diversity;
    }
    return 1;
  }
};
} // namespace
extern "C" int nominees(int tips, int columns, const uint8_t *codes, int n,
                        const int *ids, const double *cost, int rows,
                        const int *core, int keep, unsigned seed, double noise,
                        int *out) {
  if (!codes || !ids || !cost || !core || !out || tips < 2 || tips > 512 ||
      columns < 2 || columns > 10000 || n < 2 || n > std::min(columns, 1000) ||
      rows < 1 || keep < 1 || keep > 65536 || noise < 0 ||
      !std::isfinite(noise))
    return 0;
  for (int i = 0; i < tips * columns; ++i)
    if (codes[i] > 3)
      return 0;
  for (int i = 0; i < n; ++i)
    if (ids[i] < 0 || ids[i] >= columns || (i && ids[i] <= ids[i - 1]) ||
        !std::isfinite(cost[ids[i]]))
      return 0;
  scan s{};
  s.tips = tips;
  s.columns = columns;
  s.codes = codes;
  s.n = n;
  s.ids = ids;
  s.cost = cost;
  s.gen.seed(seed);
  for (int i = 0; i < rows; ++i)
    if (!s.score(core + size_t(i) * 31, keep, out + size_t(i) * keep * 3,
                 noise))
      return 0;
  return 1;
}
