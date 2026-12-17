// Logical neighborhoods inferred from certified constant terminal pairs.
// Generation only. Every reported endpoint pair is checked independently.
#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <vector>
namespace {
constexpr int N = 298, S = 667, T = N * (N - 1) / 2;
int pair_id(int i, int j) {
  if (j < i)
    std::swap(i, j);
  return j * (j - 1) / 2 + i;
}
struct Partition {
  int p[N];
  Partition() { std::iota(p, p + N, 0); }
  int root(int i) {
    while (i != p[i])
      i = p[i] = p[p[i]];
    return i;
  }
  void join(int i, int j) { p[root(j)] = root(i); }
};
} // namespace
extern "C" int avoid_graphs(const int *p, const uint8_t *obs, int *out) {
  std::vector<Partition> r(T);
  for (int s = 0; s < S; ++s) {
    auto f = p + s * N;
    auto x = obs + s * N;
    int first[N]{}, next[N]{};
    bool active = false;
    for (int t = 0; t < N; ++t) {
      if (f[t] < 0 || f[t] >= N || f[f[t]] != f[t] || x[t] != x[f[t]] ||
          x[t] > 3)
        return 0;
      next[t] = first[f[t]];
      first[f[t]] = t + 1;
      active |= (x[t] != x[0]);
    }
    if (!active)
      continue;
    int begin[4][N]{}, end[4][N]{}, length[4]{};
    for (int t = 0; t < N; ++t)
      if (f[t] != t)
        for (int c = 0; c < 4; ++c)
          if (c != x[t]) {
            begin[c][length[c]] = f[t];
            end[c][length[c]++] = t;
          }
    for (int i = 0; i < N; ++i) {
      int c = x[i];
      if (!length[c])
        continue;
      for (int a = first[i]; a; a = next[a - 1])
        for (int b = next[a - 1]; b; b = next[b - 1]) {
          auto &d = r[pair_id(a - 1, b - 1)];
          for (int j = 0; j < length[c]; ++j)
            d.join(begin[c][j], end[c][j]);
        }
    }
  }
  for (int i = 0; i < T; ++i)
    for (int j = 0; j < N; ++j)
      out[i * N + j] = r[i].root(j);
  return 1;
}

// A target-change path between components A and B has the same
// changing edges for *any* endpoints in A and B. An avoided terminal
// representative therefore separates every such target-change set.
extern "C" int links(const int *avoid, const int *labels, int count,
                     const int *selected, int k, int *out) {
  if (count <= 1 || count > N || k < 1 || k > T)
    return 0;
  int indices[T];
  std::fill_n(indices, T, -1);
  for (int j = 0; j < k; ++j) {
    int u = selected[2 * j], v = selected[2 * j + 1];
    if (u < 0 || v < 0 || u >= count || v >= count || u == v)
      return 0;
    indices[pair_id(u, v)] = j;
  }
  for (int i = 0; i < N; ++i)
    if (labels[i] < 0 || labels[i] >= count)
      return 0;
  for (int a = 1; a < N; ++a)
    for (int b = 0; b < a; ++b) {
      if (labels[a] == labels[b])
        continue;
      int q = indices[pair_id(labels[a], labels[b])];
      if (q < 0)
        continue;
      int head[N]{}, next[N]{}, val[N]{}, m = 0;
      auto r = avoid + pair_id(a, b) * N;
      for (int u = 0; u < N; ++u) {
        int x = r[u];
        if (x < 0 || x >= N)
          return 0;
        int y = labels[u];
        bool found = false;
        for (int i = head[x]; i; i = next[i - 1])
          if (val[i - 1] == y) {
            found = true;
            break;
          }
        if (found)
          continue;
        for (int i = head[x]; i; i = next[i - 1]) {
          int z = indices[pair_id(y, val[i - 1])];
          if (z < 0 || z == q || out[q * k + z] || out[z * k + q])
            continue;
          int v = 0;
          while (v < u && (r[v] != x || labels[v] != val[i - 1]))
            ++v;
          if (v == u)
            return 0;
          out[q * k + z] = 1 + pair_id(a, b) * T + pair_id(u, v);
        }
        val[m] = y;
        next[m] = head[x];
        head[x] = ++m;
      }
    }
  return 1;
}
