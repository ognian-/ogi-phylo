// A quartet has one corner t with both repeated classes off the respective
// largest class. Index the two incident tip pairs, not pairs of classes.
// For each incident pair {t,v}, compile all possible fourth tips w that
// may share the opposite class with u. Then intersect with the index for
// {t,u}. Each positive bit is a concrete witness. This construction may
// collapse many classes but always keeps each side in one actual row.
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
  // Compress only the tip pairs that actually occur. Each table entry
  // has 298 opposite mates times five machine words.
  using Table = std::array<Block, 298>;
  std::vector<Table> peers;
  std::array<int, 298 * 298> keys{};
  std::array<std::vector<int>, 298> mates;
  for (auto &[key, context] : links) {
    visit(key, [&](int t) {
      visit(key, [&](int v) {
        if (t >= v)
          return;
        int idx = keys[t * 298 + v];
        if (!idx) {
          keys[t * 298 + v] = keys[v * 298 + t] = idx =
              static_cast<int>(peers.size()) + 1;
          mates[t].push_back(v);
          mates[v].push_back(t);
          peers.emplace_back();
        }
        auto &table = peers[idx - 1];
        for (int j = 0; j < 298; ++j)
          unite(table[j], context.peers[j]);
      });
    });
  }
  for (int t = 0; t < 298; ++t) {
    for (int u : mates[t])
      for (int v : mates[t])
        if (u < v) {
          const Block &a = peers[keys[t * 298 + v] - 1][u];
          const Block &b = peers[keys[t * 298 + u] - 1][v];
          Block match{};
          for (int j = 0; j < 5; ++j)
            match[j] = a[j] & b[j];
          visit(match, [&](int w) {
            if (*hits < static_cast<unsigned>(cap)) {
              int values[] = {t, u, v, w};
              std::copy(values, values + 4, corners + 4 * (*hits));
            }
            ++*hits;
          });
        }
  }
  for (const auto &[key, context] : links) {
    std::copy(key.begin(), key.end(), out);
    std::copy(context.other.begin(), context.other.end(), out + 5);
    out += 10;
  }
  return static_cast<int>(links.size());
}
