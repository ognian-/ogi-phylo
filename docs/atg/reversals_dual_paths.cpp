// Project equalities in every tight row back to individual site paths.
#include <algorithm>
#include <cstdint>
#include <numeric>
namespace {
constexpr int N = 298, S = 667;
int find(int *p, int i) {
  while (p[i] != i) {
    p[i] = p[p[i]];
    i = p[i];
  }
  return i;
}
} // namespace
extern "C" int paths(const uint8_t *obs, int m, const int16_t *q,
                     const int *offset, const uint16_t *sites, int *out,
                     int *log) {
  for (int s = 0; s < S; ++s)
    std::iota(out + s * N, out + (s + 1) * N, 0);
  int count = 0;
  for (int i = 0; i < m; ++i) {
    if (q[i])
      continue;
    const int begin = offset[i], end = offset[i + 1];
    if (begin < 0 || end - begin > 32 || end <= begin)
      return -1;
    int row[N]{};
    for (int j = begin; j < end; ++j) {
      int s = sites[j];
      if (s >= S)
        return -2;
      int map[4 * N]{}, next = 0;
      for (int t = 0; t < N; ++t) {
        int u = obs[s * N + t];
        if (u >= 4)
          return -3;
        int &v = map[row[t] * 4 + u];
        if (!v)
          v = ++next;
        row[t] = v - 1;
      }
    }
    int first[N]{};
    for (int t = 0; t < N; ++t) {
      int &a = first[row[t]];
      if (!a) {
        a = t + 1;
        continue;
      }
      for (int j = begin; j < end; ++j) {
        int s = sites[j], *p = out + s * N;
        int u = find(p, a - 1), v = find(p, t);
        if (u == v)
          continue;
        p[v] = u;
        int r[] = {s, t, a - 1, i};
        std::copy(r, r + 4, log + 4 * count++);
      }
    }
  }
  for (int s = 0; s < S; ++s) {
    auto p = out + s * N;
    for (int t = 0; t < N; ++t)
      p[t] = find(p, t);
  }
  return count;
}
