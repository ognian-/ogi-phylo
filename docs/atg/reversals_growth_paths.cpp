// Fast path-separation screen. Terminal zero denotes the reference.
// Direct alternating separation and transitive paths outside a fixed path.
#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <vector>
namespace {
constexpr int N = 298, S = 667, K = 32;
struct DSU {
  int p[N];
  DSU() { std::iota(p, p + N, 0); }
  int root(int i) {
    while (i != p[i])
      i = p[i] = p[p[i]];
    return i;
  }
  void join(int i, int j) { p[root(i)] = root(j); }
};
using network = std::array<DSU, S>;
} // namespace
extern "C" int propagate_labels(const int *keys, const int *words, int n,
                                const int *quotas, int count,
                                const int *targets, int k, const uint8_t *obs,
                                int *hist, int *gaps) {
  if (n <= 0 || count <= 0 || k <= 0)
    return 0;
  for (int u = 0; u < count; ++u) {
    network terminals;
    for (int q = 0; q < n; ++q) {
      auto row = keys + q * 65;
      int w = row[0];
      if (w <= 0 || w > K)
        return 0;
      int total = 0;
      for (int j = 1; j <= w; ++j) {
        if (row[j] < 0 || row[j] >= S)
          return 0;
        total += quotas[u * S + row[j]];
      }
      if (total != row[64])
        continue;
      auto labels = words + q * N;
      for (int j = 1; j <= w; ++j) {
        auto &d = terminals[row[j]];
        for (int l = 0; l < N; ++l) {
          if (labels[l] < 0 || labels[l] >= N)
            return 0;
          d.join(l, labels[l]);
        }
      }
    }
    for (int j = 0; j < S; ++j)
      for (int t = 0; t < N; ++t) {
        int a = terminals[j].root(t);
        if (obs[j * N + t] != obs[j * N + a])
          return 0;
        if (hist)
          hist[(u * S + j) * N + t] = a;
      }
    for (int i = 0; i < k; ++i) {
      auto pair = targets + i * 2;
      int a = pair[0], b = pair[1];
      if (a < 0 || a >= N || b < 0 || b >= N || a == b)
        return 0;
      DSU d;
      for (int j = 0; j < S; ++j)
        if (terminals[j].p[a] == terminals[j].p[b]) {
          int color = obs[j * N + a];
          for (int y = 0; y < N; ++y)
            if (color != obs[j * N + y])
              d.join(y, terminals[j].p[y]);
        }
      for (int z = 0; z < N; ++z)
        gaps[(u * k + i) * N + z] = d.root(z);
    }
  }
  return 1;
}

// Emit terminal representative indices for a plain all-tip support and
// audit its observation-only bound. A disconnected observed Hamming graph
// needs at least one additional word. No native weights are used here.
extern "C" int pure(const int *keys, const uint8_t *obs, int n, int *out) {
  for (int q = 0; q < n; ++q) {
    auto p = keys + q * 65;
    int w = *p;
    if (w < 1 || w > K)
      return 0;
    std::array<std::pair<uint64_t, int>, N> ids;
    for (int t = 0; t < N; ++t)
      ids[t] = {0, t};
    for (int j = 0; j < w; ++j) {
      int i = p[j + 1];
      if (i < 0 || i >= S || (j && i <= p[j]))
        return 0;
      for (int t = 0; t < N; ++t) {
        int val = obs[i * N + t];
        if (val > 3)
          return 0;
        ids[t].first |= uint64_t(val) << (j * 2);
      }
    }
    std::sort(ids.begin(), ids.end());
    uint64_t distinct[N]{};
    int cnt = 0, last = 0;
    for (auto [v, t] : ids) {
      if (!cnt || distinct[cnt - 1] != v) {
        distinct[cnt++] = v;
        last = t;
      }
      out[q * N + t] = last;
    }
    if (cnt - 1 == p[64])
      continue;
    if (cnt != p[64])
      return 0;
    DSU f;
    int left = cnt;
    for (int i = 1; i < cnt; ++i)
      for (int j = 0; j < i; ++j) {
        auto v = distinct[i] ^ distinct[j];
        v = (v | (v >> 1)) & 0x5555555555555555ULL;
        if (!(v & (v - 1)) && f.root(i) != f.root(j)) {
          f.join(i, j);
          --left;
        }
      }
    if (left == 1)
      return 0;
  }
  return 1;
}
