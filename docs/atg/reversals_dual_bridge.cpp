#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <numeric>
namespace {
constexpr int N = 298, S = 667;
int root(int *p, int x) {
  while (p[x] != x)
    x = p[x];
  return x;
}
struct Graph {
  int n, clock, ec;
  int in[N], low[N], head[N], to[N * N], next[N * N], color[N * N], bridges[N],
      nb;
  void add(int i, int j, int c) {
    to[ec] = j;
    next[ec] = head[i];
    color[ec] = c;
    head[i] = ec++;
  }
  void visit(int v, int par) {
    in[v] = low[v] = ++clock;
    for (int e = head[v]; e >= 0; e = next[e]) {
      int w = to[e];
      if (w == par)
        continue;
      if (in[w])
        low[v] = std::min(low[v], in[w]);
      else {
        visit(w, v);
        low[v] = std::min(low[v], low[w]);
        if (low[w] > in[v])
          bridges[nb++] = e;
      }
    }
  }
};
} // namespace
extern "C" int bridge(const uint8_t *obs, int m, const int *offset,
                      const uint16_t *sites, int n, const int *ids, int *out,
                      const int *caps, int *p, int *stats) {
  int written = 0;
  Graph g;
  for (int z = 0; z < n; ++z) {
    int i = ids[z];
    if (i >= m || i < 0)
      return -1;
    auto begin = offset[i], end = offset[i + 1];
    if (begin < 0 || end <= begin || end - begin > 32)
      return -2;
    int fee = 1;
    uint64_t words[N]{}, values[N]{};
    int tips[N]{}, first[1024]{}, count = 0;
    for (int a = begin; a < end; ++a) {
      int s = sites[a];
      if (s >= S)
        return -3;
      fee += caps[s] - 1;
      for (int t = 0; t < N; ++t)
        words[t] = (words[t] << 2) | obs[s * N + t];
    }
    for (int t = 0; t < N; ++t) {
      auto word = words[t];
      int h = (word * 0x9e3779b97f4a7c15ull) >> 54;
      while (first[h] && values[first[h] - 1] != word)
        h = (h + 1) & 1023;
      if (!first[h]) {
        values[count] = word;
        tips[count] = t;
        first[h] = ++count;
      }
    }
    if (count > fee) {
      stats[2] = i;
      return -4;
    }
    if (count != fee)
      continue;
    ++stats[0];
    g.clock = g.ec = g.nb = 0;
    std::fill_n(g.head, count, -1);
    std::fill_n(g.in, count, 0);
    for (int a = 0; a < count; ++a)
      for (int b = 0; b < a; ++b) {
        uint64_t d = values[a] ^ values[b];
        int c = std::countr_zero(d) / 2;
        if (d >> 2 * c > 3)
          continue;
        g.add(a, b, sites[end - 1 - c]);
        g.add(b, a, sites[end - 1 - c]);
      }
    g.visit(0, -1);
    if (g.clock != count) {
      stats[2] = i;
      return -5;
    }
    stats[1] += g.nb;
    for (int j = 0; j < g.nb; ++j) {
      int e = g.bridges[j], t = tips[g.to[e]], v = tips[g.to[e ^ 1]];
      for (int h = begin; h < end; ++h) {
        int s = sites[h];
        if (g.color[e] == s)
          continue;
        int *par = p + s * N;
        int u = root(par, t), w = root(par, v);
        if (u == w)
          continue;
        par[u] = w;
        int record[] = {s, t, v, i};
        std::copy_n(record, 4, out + 4 * written++);
      }
    }
  }
  for (int s = 0; s < S; ++s) {
    auto u = p + s * N;
    for (int t = 0; t < N; ++t)
      u[t] = root(u, t);
  }
  return written;
}
