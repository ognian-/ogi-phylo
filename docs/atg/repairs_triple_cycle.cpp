// Research helper. Peel both shores to find a conservative set of
// genotype labels covering all cycles of the incidence graph.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace {
constexpr int N = 298;
struct core {
  uint32_t live[2048]{}, finger[2048]{};
  uint16_t deg[2 * N], x[2 * N], queue[2 * N];
  bool run(const uint16_t *a, const uint16_t *b, uint32_t stamp,
           uint8_t *result) {
    std::fill_n(deg, 2 * N, 0);
    std::fill_n(x, 2 * N, 0);
    for (unsigned i = 0; i < N; ++i) {
      if (a[i] >= N || b[i] >= N)
        return false;
      unsigned u = a[i], v = N + b[i], h = u | (v << 9),
               p = (h * 2654435761u) >> 21;
      while (live[p] == stamp && finger[p] != h)
        p = (p + 1) & 2047U;
      if (live[p] == stamp)
        continue;
      live[p] = stamp;
      finger[p] = h;
      ++deg[u];
      ++deg[v];
      x[u] ^= v;
      x[v] ^= u;
    }
    unsigned t = 0;
    for (unsigned i = 0; i < 2 * N; ++i)
      if (deg[i] == 1)
        queue[t++] = i;
    for (unsigned i = 0; i < t; ++i) {
      unsigned u = queue[i];
      if (!deg[u])
        continue;
      unsigned v = x[u];
      --deg[u];
      x[v] ^= u;
      if (--deg[v] == 1)
        queue[t++] = v;
    }
    unsigned count = 0;
    std::fill_n(result, 80, 0);
    for (unsigned i = 0; i < 2 * N; ++i)
      if (deg[i]) {
        if (deg[i] < 2)
          return false;
        ++count;
        unsigned j = i % N;
        result[40 * (i / N) + j / 8] |= 1u << (j % 8);
      }
    return count >= 4;
  }
};
} // namespace
extern "C" int cycles(const uint16_t *labels, unsigned m, const uint32_t *ids,
                      unsigned n, uint8_t *result) {
  if (!m || n > 50000000)
    return -1;
  core c{};
  for (unsigned i = 0; i < n; ++i) {
    auto a = ids[2 * i], b = ids[2 * i + 1];
    if (a >= m || b >= m)
      return -1;
    if (!c.run(labels + size_t(a) * N, labels + size_t(b) * N, i + 1,
               result + size_t(i) * 80))
      std::fill_n(result + size_t(i) * 80, 80, 0);
  }
  return 0;
}
