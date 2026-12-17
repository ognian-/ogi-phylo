// Inverted site sets. Input row order has increasing LP slack.
#include <bit>
#include <cstdint>
#include <vector>
static int query(const uint64_t *roster, int n, const int *row, int count,
                 const unsigned char *raw, const int *corners, int keep,
                 int *ids, int *lengths) {
  if (n <= 0 || count < 0 || keep < 1)
    return 0;
  std::size_t words = (static_cast<std::size_t>(n) + 63) / 64;
  std::vector<uint64_t> masks(667 * words);
  for (int j = 0; j < n; ++j, row += 65) {
    if (row[0] < 2 || row[0] > 32)
      return 0;
    for (int k = 1; k <= row[0]; ++k) {
      auto s = row[k];
      if (s < 0 || s >= 667)
        return 0;
      masks[s * words + j / 64] |= 1ULL << (j & 63);
    }
  }
  std::vector<const uint64_t *> reject, diff;
  for (int i = 0; i < count; ++i, corners += 4)
    for (int side = 0; side < 2; ++side, ids += keep, ++lengths) {
      int t = corners[0], u = corners[1 + side], v = corners[2 - side],
          w = corners[3];
      for (int j = 0; j < 4; ++j)
        if (corners[j] < 0 || corners[j] >= 298)
          return 0;
      reject.clear();
      diff.clear();
      for (int j = 0; j < 667; ++j) {
        const auto *c = raw + j * 298;
        if (c[t] != c[v] || c[u] != c[w])
          reject.push_back(masks.data() + words * j);
        else if (c[t] != c[u])
          diff.push_back(masks.data() + words * j);
      }
      int matched = 0;
      uint64_t used = 0;
      for (std::size_t j = 0; j < words; ++j) {
        uint64_t eligible = 0;
        for (auto d : diff)
          eligible |= d[j];
        if (!eligible)
          continue;
        for (auto d : reject)
          eligible &= ~d[j];
        for (; eligible; eligible &= eligible - 1) {
          int slot = static_cast<int>(64 * j) + std::countr_zero(eligible);
          if (roster) {
            auto live = roster[slot] & ~used;
            used |= live;
            for (; live; live &= live - 1) {
              ids[std::countr_zero(live)] = slot;
              ++matched;
            }
          } else
            ids[matched++] = slot;
          if (matched == keep)
            break;
        }
        if (matched == keep)
          break;
      }
      lengths[0] = matched;
    }
  return 1;
}

extern "C" int nominees(int n, const int *row, int count,
                        const unsigned char *raw, const int *corners, int keep,
                        int *ids, int *lengths) {
  return query(nullptr, n, row, count, raw, corners, keep, ids, lengths);
}
extern "C" int assess(const uint64_t *roster, int n, const int *row, int count,
                      const unsigned char *raw, const int *corners, int keep,
                      int *ids, int *lengths) {
  if (keep > 64 || !roster)
    return 0;
  for (int j = 0; j < n; ++j)
    if (keep < 64 && roster[j] >> keep)
      return 0;
  return query(roster, n, row, count, raw, corners, keep, ids, lengths);
}
