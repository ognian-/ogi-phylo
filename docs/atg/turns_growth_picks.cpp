// Two-sided d10 square witnesses under a fixed site order.
#include <array>
#include <cstdint>
#include <vector>
extern "C" int nominees(int n, const int *row, int count,
                        const unsigned char *raw, const int *corners, int keep,
                        int *ids, int *lengths) {
  if (n <= 0 || count < 0 || keep < 1)
    return 0;
  using Bits = std::array<uint64_t, 11>;
  std::vector<Bits> masks(n);
  for (int j = 0; j < n; ++j, row += 65) {
    if (row[0] < 2 || row[0] > 32)
      return 0;
    for (int k = 1; k <= row[0]; ++k) {
      auto s = row[k];
      if (s < 0 || s >= 667)
        return 0;
      masks[j][s / 64] |= 1ULL << (s & 63);
    }
  }
  for (int i = 0; i < count; ++i, corners += 4)
    for (int side = 0; side < 2; ++side, ids += keep, ++lengths) {
      int t = corners[0], u = corners[1 + side], v = corners[2 - side],
          w = corners[3];
      for (int j = 0; j < 4; ++j)
        if (corners[j] < 0 || corners[j] >= 298)
          return 0;
      Bits reject{}, diff{};
      for (int j = 0; j < 667; ++j) {
        const auto *c = raw + j * 298;
        if (c[t] != c[v] || c[u] != c[w])
          reject[j / 64] |= 1ULL << (j & 63);
        if (c[t] != c[u])
          diff[j / 64] |= 1ULL << (j & 63);
      }
      int matched = 0;
      for (int j = 0; j < n; ++j) {
        uint64_t a = 0, b = 0;
        for (int k = 0; k < 11; ++k) {
          a |= reject[k] & masks[j][k];
          b |= diff[k] & masks[j][k];
        }
        if (!a && b) {
          if (matched < keep)
            ids[matched] = j;
          ++matched;
        }
      }
      lengths[0] = matched;
    }
  return 1;
}
