// Exhaustive integer increments at fixed sum. Every memoized suffix
// bound is the best possible payment to one nonnegative packing row.
#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <vector>

namespace {
constexpr int maximum = 64;
struct bounder {
  int m, n, budget, cap;
  const uint8_t *a;
  const uint8_t *width;
  uint8_t *output;
  uint64_t *counters;
  int solutions{};
  std::array<int, maximum + 1> slots{};
  std::array<int, maximum + 1> value{};
  std::vector<std::vector<int>> order{};
  std::vector<std::vector<int>> quick{};
  std::vector<uint8_t> inquick{};
  std::vector<int> suffix{};
  const uint8_t *row(int i) const { return a + size_t(i) * (n + 1); }
  size_t index(int i, int j, int k) const {
    return (size_t(i) * (n + 1) + j) * (budget + 1) + k;
  }
  void prepare() {
    for (int j = n - 1; j >= 0; --j)
      slots[j] = slots[j + 1] + width[j];
    suffix.resize(size_t(m) * (n + 1) * (budget + 1));
    inquick.resize(m);
    order.resize(n + 1);
    quick.resize(n + 1);
    for (int j = 0; j <= n; ++j) {
      order[j].resize(m);
      std::iota(order[j].begin(), order[j].end(), 0);
    }
    for (int i = 0; i < m; ++i) {
      const auto *r = row(i);
      for (int j = n - 1; j >= 0; --j) {
        for (int s = 1; s <= budget; ++s) {
          auto &best = suffix[index(i, j, s)];
          for (int t = 0; t <= std::min(s, int(width[j])); ++t)
            best = std::max(best, t * r[j] + suffix[index(i, j + 1, s - t)]);
        }
      }
    }
  }
  bool fails(int i, int depth, int need) {
    const auto *r = row(i);
    int score = suffix[index(i, depth, need)] - r[n];
    if (score >= 0)
      return false;
    for (int j = 0; j < depth; ++j)
      score += value[j] * r[j];
    return score < 0;
  }
  bool prune(std::vector<int> &rows, int depth, int need, bool complete) {
    for (int p = 0; p < int(rows.size()); ++p) {
      const int i = rows[p];
      if (!fails(i, depth, need))
        continue;
      std::swap(rows[p], rows[p / 2]);
      if (complete && !inquick[i]) {
        inquick[i] = 1;
        counters[maximum + 2]++;
        for (auto &q : quick)
          q.push_back(i);
      }
      return true;
    }
    return false;
  }
  void walk(int depth, int need) {
    ++counters[depth];
    if (prune(quick[depth], depth, need, false))
      return;
    if (depth == n || depth == 0 || depth % 6 == 0) {
      ++counters[maximum + 1];
      if (prune(order[depth], depth, need, true))
        return;
    }
    if (depth == n) {
      auto *dst = output + size_t(n) * solutions++;
      for (int j = 0; j < n; ++j)
        dst[j] = value[j];
      return;
    }
    for (int i = std::max(0, need - slots[depth + 1]);
         i <= std::min(need, int(width[depth])); ++i) {
      value[depth] = i;
      walk(depth + 1, need - i);
      if (solutions >= cap)
        return;
    }
  }
};
} // namespace

extern "C" int enumerate_box(int m, int n, int budget, int cap,
                             const uint8_t *a, const uint8_t *width,
                             uint8_t *output, uint64_t *counters) {
  if (n <= 0 || n > maximum || m < 0 || budget < 0 || budget > 253 || cap < 1)
    return -1;
  bounder search{m, n, budget, cap, a, width, output, counters};
  search.prepare();
  search.walk(0, budget);
  return search.solutions;
}
