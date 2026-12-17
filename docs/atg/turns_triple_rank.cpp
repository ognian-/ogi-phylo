// Batched exploratory d10 pricing. Only the metered native verifier earns proof
// credit.
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace {
constexpr int N = 298, W = (3 * N + 63) / 64;
using Bits = std::array<uint64_t, W>;
struct ranker {
  Bits basis[3 * N];
  uint32_t live[3 * N]{}, fingerprint[2048]{}, used[2048]{};
  unsigned price(const uint16_t *a, const uint16_t *b, const uint16_t *c,
                 uint32_t stamp) {
    unsigned lost = 0;
    for (int i = 0; i < N; ++i) {
      if (a[i] >= N || b[i] >= N || c[i] >= N)
        return N;
      unsigned u = a[i], v = b[i] + N, w = c[i] + 2 * N;
      unsigned h = u | (v << 9) | (w << 19);
      unsigned p = (h * 2654435761u) >> 21;
      while (used[p] == stamp && fingerprint[p] != h)
        p = (p + 1) & 2047U;
      if (used[p] == stamp)
        continue;
      used[p] = stamp;
      fingerprint[p] = h;
      Bits row{};
      row[u >> 6] = uint64_t{1} << (u % 64);
      row[v >> 6] |= uint64_t{1} << (v % 64);
      row[w >> 6] |= uint64_t{1} << (w % 64);
      int k = u >> 6;
      while (true) {
        while (k < W && !row[k])
          ++k;
        if (k >= W) {
          ++lost;
          break;
        }
        unsigned col = 64 * k + std::countr_zero(row[k]);
        if (col >= 3 * N)
          return N;
        if (live[col] != stamp) {
          live[col] = stamp;
          basis[col] = row;
          break;
        }
        for (int j = k; j < W; ++j)
          row[j] ^= basis[col][j];
      }
    }
    return lost;
  }
};
} // namespace
extern "C" int batch(const uint16_t *labels, unsigned m, const uint32_t *ids,
                     unsigned n, uint16_t *ranks) {
  if (!m || n > 10000000U)
    return -1;
  ranker s{};
  for (unsigned i = 0; i < n; ++i) {
    auto a = ids[3 * i], b = ids[3 * i + 1], c = ids[3 * i + 2];
    if (a >= m || b >= m || c >= m)
      return -1;
    ranks[i] = s.price(labels + size_t(a) * N, labels + size_t(b) * N,
                       labels + size_t(c) * N, i + 1);
  }
  return 0;
}
