// Collect repeated classes other than one largest class per projection.
// Each support has at most 32 sites and each d10 state uses two bits.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>
extern "C" int quotient(const unsigned char *raw, const int *packed, int n,
                        int cap, uint64_t *out, uint64_t *hits, int *corners) {
  using Block = std::array<uint64_t, 5>;
  struct Link {
    Block other{};
    std::array<Block, 298> peers{};
  };
  std::map<Block, Link> links;
  auto visit = [](const Block &b, auto f) {
    for (int u = 0; u < 5; ++u)
      for (auto v = b[u]; v; v &= v - 1)
        f(u * 64 + std::countr_zero(v));
  };
  auto unite = [](Block &b, const Block &a) {
    for (int u = 0; u < 5; ++u)
      b[u] |= a[u];
  };
  for (int i = 0; i < n; ++i) {
    const int *row = packed + 65 * i;
    if (row[0] < 2 || row[0] > 32)
      return -1;
    std::array<std::pair<uint64_t, int>, 298> words{};
    for (int t = 0; t < 298; ++t)
      words[t].second = t;
    for (int j = 1; j <= row[0]; ++j) {
      if (row[j] < 0 || row[j] >= 667)
        return -1;
      for (int t = 0; t < 298; ++t)
        words[t].first = 4 * words[t].first + raw[row[j] * 298 + t];
    }
    std::sort(words.begin(), words.end());
    int largest = 0, size = 0, len = 0;
    std::array<Block, 149> clusters{};
    Block repeated{};
    for (int j = 0, k; j < 298; j = k) {
      k = j + 1;
      while (k < 298 && words[k].first == words[j].first)
        ++k;
      if (k - j == 1)
        continue;
      if (k - j > size) {
        size = k - j;
        largest = len;
      }
      for (int u = j; u < k; ++u) {
        int x = words[u].second;
        clusters[len][x >> 6] |= 1ULL << (x & 63);
        repeated[x >> 6] |= 1ULL << (x & 63);
      }
      ++len;
    }
    for (int j = 0; j < len; ++j)
      if (j != largest) {
        auto &context = links[clusters[j]];
        if (links.size() > static_cast<unsigned>(cap))
          return -1;
        for (int h = 0; h < len; ++h)
          if (h != j)
            visit(clusters[h],
                  [&](int t) { unite(context.peers[t], clusters[h]); });
        auto &extra = context.other;
        for (int u = 0; u < 5; ++u)
          extra[u] |= repeated[u] ^ clusters[j][u];
      }
  }
  if (links.size() > static_cast<unsigned>(cap))
    return -1;
  std::vector<std::pair<Block, const Link *>> entries;
  auto overlap = [](const Block &a, const Block &b) {
    uint64_t any = 0;
    for (int u = 0; u < 5; ++u)
      any |= a[u] & b[u];
    return any != 0;
  };
  for (const auto &[key, context] : links) {
    auto &ext = context.other;
    for (const auto &[b, p] : entries) {
      if (!overlap(b, key) || !overlap(b, ext) || !overlap(key, p->other))
        continue;
      Block left{}, right{};
      visit(b, [&](int x) { unite(left, context.peers[x]); });
      visit(key, [&](int x) { unite(right, p->peers[x]); });
      if (overlap(left, right)) {
        if (*hits < static_cast<unsigned>(cap)) {
          int t = -1, u = -1, v = -1, w = -1;
          auto found = [](const Block &a, int j) {
            return a[j / 64] & (1ULL << (j % 64));
          };
          visit(key, [&](int i) {
            if (found(b, i))
              t = i;
          });
          visit(left, [&](int i) {
            if (found(right, i))
              w = i;
          });
          visit(b, [&](int i) {
            if (found(context.peers[i], w))
              u = i;
          });
          visit(key, [&](int i) {
            if (found(p->peers[i], w))
              v = i;
          });
          if (std::min({t, u, v, w}) < 0)
            return -1;
          int values[] = {t, u, v, w};
          std::copy(values, values + 4, corners + 4 * (*hits));
        }
        ++*hits;
      }
    }
    entries.push_back({key, &context});
    std::copy(key.begin(), key.end(), out);
    std::copy(ext.begin(), ext.end(), out + 5);
    out += 10;
  }
  return static_cast<int>(links.size());
}
