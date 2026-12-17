// Fast advisory projection screening. All priced receipts are reconstructed
// from source by the native verifier, independent of this shared library.
#include "bundles_connect_metric.cpp"

namespace {
struct sparse_batch : batch {
  unsigned stamp[65536]{}, epoch{};
  unsigned char cache[65536];
  std::vector<unsigned> incident[16];
  int minimum(unsigned remaining) {
    if (!remaining)
      return 0;
    if (stamp[remaining] == epoch)
      return cache[remaining];
    int answer = std::popcount(remaining);
    // A component with a single available mask can be settled immediately.
    unsigned bit = std::countr_zero(remaining);
    for (auto rest = remaining; rest; rest &= rest - 1) {
      auto i = std::countr_zero(rest);
      if (incident[i].size() < incident[bit].size())
        bit = i;
    }
    if (incident[bit].empty())
      answer = 1 + minimum(remaining & ~(1u << bit));
    else
      for (auto mask : incident[bit]) {
        answer = std::min(answer, 1 + minimum(remaining & ~mask));
        if (answer == 1)
          break;
      }
    stamp[remaining] = epoch;
    cache[remaining] = static_cast<unsigned char>(answer);
    return answer;
  }
  int contacts(int n, int m) {
    if (m < 3 || m > 16)
      return cover(n, m);
    // Only missing words incident to more than one component are needed.
    // Every such word splits a pair of distance-two observations.
    std::unordered_map<uint64_t, unsigned> shared;
    for (int i = 1; i < n; ++i)
      for (int j = 0; j < i; ++j) {
        auto a = label[i], b = label[j];
        if (a == b || distance(word[i], word[j]) != 2)
          continue;
        auto diff = word[i] ^ word[j];
        auto first = diff & (uint64_t{3} << (std::countr_zero(diff) & ~1));
        unsigned mask = (1u << a) | (1u << b);
        shared[word[i] ^ first] |= mask;
        shared[word[j] ^ first] |= mask;
      }
    if (shared.empty())
      return m;
    for (int i = 0; i < m; ++i)
      incident[i].clear();
    for (auto [missing, mask] : shared)
      for (auto bits = mask; bits; bits &= bits - 1)
        incident[std::countr_zero(bits)].push_back(mask);
    ++epoch;
    return minimum((1u << m) - 1);
  }
  bool price_fast(int tips, int columns, const uint8_t *states,
                  const int *sites, int *r) {
    int width = sites[0];
    if (width < 2 || width > 32)
      return false;
    std::fill(word, word + tips, 0);
    for (int j = 0; j < width; ++j) {
      auto k = sites[j + 1];
      if (k < 0 || k >= columns || (j && k <= sites[j]))
        return false;
      auto s = states + size_t(k) * tips;
      for (int i = 0; i < tips; ++i)
        word[i] |= uint64_t{s[i]} << (2 * j);
    }
    std::sort(word, word + tips);
    auto n = int(std::unique(word, word + tips) - word);
    for (int i = 0; i < n; ++i) {
      owner[i] = i;
      label[i] = -1;
    }
    for (int i = 1; i < n; ++i)
      for (int j = 0; j < i; ++j)
        if (distance(word[i], word[j]) == 1)
          owner[representative(i)] = representative(j);
    int m = 0;
    for (int i = 0; i < n; ++i) {
      auto root = representative(i);
      if (label[root] < 0)
        label[root] = m++;
      label[i] = label[root];
    }
    r[0] = n;
    r[1] = m;
    r[2] = contacts(n, m);
    r[3] = metric(n, m);
    r[4] = m >= 3 && m <= 12 && r[2] <= 10 && r[3] <= r[2] &&
           disconnected(n, m, r[2]);
    return true;
  }
};
} // namespace
extern "C" int projected_sparse(int tips, int columns, const uint8_t *states,
                                int rows, const int *sites, int *result) {
  if (tips < 2 || tips > limit || columns < 2 || rows < 0 || !states ||
      !sites || !result)
    return 0;
  for (size_t i = 0; i < size_t(tips) * columns; ++i)
    if (states[i] > 3)
      return 0;
  sparse_batch s;
  for (int i = 0; i < rows; ++i)
    if (!s.price_fast(tips, columns, states, sites + size_t(i) * 33,
                      result + size_t(i) * 5))
      return 0;
  return 1;
}
