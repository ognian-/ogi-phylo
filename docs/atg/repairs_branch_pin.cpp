// Research-only conditional scores on partitions induced by a tight projection.
#include "active_parity.cpp"
#include <array>
#include <map>
#include <numeric>
#include <vector>

namespace {
struct partition {
  std::vector<std::vector<int>> groups;
  explicit partition(const uint64_t *word, int tips) {
    std::map<uint64_t, std::vector<int>> bins;
    for (int i = 0; i < tips; ++i)
      bins[word[i]].push_back(i);
    for (auto &pair : bins)
      if (pair.second.size() > 1)
        groups.push_back(std::move(pair.second));
  }
};

int cost(solver &s, const std::vector<int> &group, const uint64_t *words) {
  constexpr uint64_t mask = 0x5555555555555555ULL;
  int n = 0;
  for (int i : group)
    s.word[n++] = words[i];
  std::sort(s.word, s.word + n);
  n = std::unique(s.word, s.word + n) - s.word;
  if (n < 2)
    return 0;
  if (n == 2)
    return s.distance(s.word[0], s.word[1]);
  uint64_t seen[4] = {};
  for (int j = 0; j < n; ++j) {
    s.owner[j] = j;
    s.label[j] = -1;
    auto u = s.word[j], v = u >> 1;
    seen[0] |= ~(u | v);
    seen[1] |= u & ~v;
    seen[2] |= v & ~u;
    seen[3] |= u & v;
  }
  int site_floor = -32;
  for (auto x : seen)
    site_floor += std::popcount(x & mask);
  if (n == 3)
    return site_floor;
  for (int j = 1; j < n; ++j)
    for (int i = 0; i < j; ++i)
      if (s.distance(s.word[i], s.word[j]) == 1)
        s.owner[s.representative(i)] = s.representative(j);
  int k = 0;
  for (int j = 0; j < n; ++j) {
    int r = s.representative(j);
    if (s.label[r] < 0)
      s.label[r] = k++;
    s.label[j] = s.label[r];
  }
  return std::max(site_floor, n - 1 + s.cover(n, k));
}
} // namespace

extern "C" int pinned(int tips, int rows, const uint64_t *words,
                      const int *lower, int begin, int end, int *output) {
  if (tips > limit || tips < 2 || begin < 0 || begin > end || end > rows)
    return 0;
  solver s;
  for (int b = begin; b < end; ++b) {
    partition pin(words + size_t(b) * tips, tips);
    for (int a = 0; a < rows; ++a) {
      auto unit = words + size_t(a) * tips;
      int amount = 0;
      for (auto &g : pin.groups)
        amount += cost(s, g, unit);
      output[(b - begin) * size_t(rows) + a] = amount - lower[a];
    }
  }
  return 1;
}
