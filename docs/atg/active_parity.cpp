// Offline pricing of unit-connected terminal components in a projection.
// Advisory only. Ordinary weighted projection replay in Larch3 recomputes
// the bound without this code or its caches.
#include <algorithm>
#include <bit>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace {
constexpr int limit = 512;
struct solver {
  uint64_t word[limit];
  int owner[limit], label[limit];
  int representative(int i) {
    while (owner[i] != i) {
      owner[i] = owner[owner[i]];
      i = owner[i];
    }
    return i;
  }

  static int distance(uint64_t a, uint64_t b) {
    const auto delta = a ^ b;
    return std::popcount((delta | (delta >> 1)) & 0x5555555555555555ULL);
  }

  // For <=16 components the native block counter minimizes the number
  // of contacting missing vertices needed to touch every component.
  // Singleton masks can always be used. To find every multi-component
  // mask, enumerate pairs of terminals at distance exactly two.
  int cover(int n, int components) {
    if (components == 1)
      return 0;
    if (components > 16)
      return 1;
    int nearest = 33;
    std::unordered_map<uint64_t, unsigned> contacts;
    for (int i = 1; i < n; ++i)
      for (int j = 0; j < i; ++j) {
        if (label[i] == label[j])
          continue;
        const int d = distance(word[i], word[j]);
        nearest = std::min(nearest, d);
        if (components == 2) {
          if (nearest == 2)
            return 1;
          continue;
        }
        if (d != 2)
          continue;
        auto diff = word[i] ^ word[j];
        uint64_t first = diff & (uint64_t{3} << (std::countr_zero(diff) & ~1));
        const unsigned mask = (1u << label[i]) | (1u << label[j]);
        contacts[word[i] ^ first] |= mask;
        contacts[word[j] ^ first] |= mask;
      }
    if (components == 2)
      return nearest - 1;
    std::vector<unsigned> masks;
    for (auto [key, bits] : contacts)
      masks.push_back(bits);
    std::sort(masks.begin(), masks.end());
    masks.erase(std::unique(masks.begin(), masks.end()), masks.end());
    const unsigned full = (1u << components) - 1;
    std::vector<uint8_t> cost(full + 1);
    for (unsigned i = 1; i <= full; ++i) {
      const auto pivot = i & (0u - i);
      cost[i] = 1 + cost[i ^ pivot];
      for (auto b : masks)
        if (b & pivot)
          cost[i] = std::min<unsigned>(cost[i], 1 + cost[i & ~b]);
    }
    return cost[full];
  }

  bool price(int tips, int columns, const uint8_t *states, const int *sites,
             int *result) {
    int width = sites[0];
    if (width < 2 || width > 32)
      return false;
    for (int i = 0; i < tips; ++i)
      word[i] = 0;
    for (int j = 0; j < width; ++j) {
      const auto k = sites[j + 1];
      if (k < 0 || k >= columns || (j && k <= sites[j]))
        return false;
      const auto *s = states + size_t(k) * tips;
      for (int i = 0; i < tips; ++i)
        word[i] |= uint64_t{s[i]} << (2 * j);
    }
    std::sort(word, word + tips);
    const int n = int(std::unique(word, word + tips) - word);
    for (int i = 0; i < n; ++i) {
      owner[i] = i;
      label[i] = -1;
    }
    for (int i = 1; i < n; ++i)
      for (int j = 0; j < i; ++j)
        if (distance(word[i], word[j]) == 1)
          owner[representative(i)] = representative(j);
    int count = 0;
    for (int i = 0; i < n; ++i) {
      const int root = representative(i);
      if (label[root] < 0)
        label[root] = count++;
      label[i] = label[root];
    }
    result[0] = n;
    result[1] = count;
    result[2] = cover(n, count);
    return true;
  }
};
} // namespace
extern "C" int projected_contacts(int tips, int columns, const uint8_t *states,
                                  int rows, const int *sites, int *result) {
  if (tips < 2 || tips > limit || columns < 2 || rows < 0 || !states ||
      !sites || !result)
    return 0;
  for (size_t j = 0; j < size_t(tips) * columns; ++j)
    if (states[j] > 3)
      return 0;
  solver s;
  for (int i = 0; i < rows; ++i)
    if (!s.price(tips, columns, states, sites + size_t(i) * 33,
                 result + size_t(i) * 3))
      return 0;
  return 1;
}
