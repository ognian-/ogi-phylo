#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <map>
#include <numeric>
#include <vector>
namespace {
constexpr int N = 298, T = N * (N - 1) / 2;
int pairindex(int i, int j) {
  if (i > j)
    std::swap(i, j);
  return j * (j - 1) / 2 + i;
}
struct Partition {
  std::array<uint16_t, N> p;
  Partition() { std::iota(p.begin(), p.end(), 0); }
  int root(int i) {
    while (i != p[i])
      i = p[i] = p[p[i]];
    return i;
  }
  int link(int i, int j) {
    i = root(i);
    j = root(j);
    if (i == j)
      return 0;
    p[i] = j;
    return 1;
  }
};
using Key = std::array<uint64_t, 5>;
struct Vert {
  int a, b, priority;
};
using Adj = std::vector<uint64_t>;
struct Pack {
  std::vector<Vert> nodes;
  std::vector<Adj> edge;
  std::vector<int> stack;
  int fuel, depth = 0;
  bool search(Adj &available, int remaining) {
    if (!remaining)
      return true;
    if (--fuel < 0)
      return false;
    int size = available.size(), colors = 0;
    std::vector<int> order, weight;
    Adj rest = available;
    for (;;) {
      Adj one = rest;
      bool any = false;
      for (int j = 0; j < size; ++j) {
        while (one[j]) {
          any = true;
          auto v = 64 * j + std::countr_zero(one[j]);
          order.push_back(v);
          weight.push_back(colors + 1);
          one[j] &= one[j] - 1;
          rest[j] &= ~(1ull << (v & 63));
          for (int h = j; h < size; ++h)
            one[h] &= ~edge[v][h];
        }
      }
      if (!any)
        break;
      ++colors;
    }
    for (int a = int(order.size()) - 1; a >= 0; --a) {
      if (weight[a] < remaining || fuel < 0)
        return false;
      int v = order[a];
      stack.push_back(v);
      depth = std::max(depth, int(stack.size()));
      Adj next(size);
      for (int j = 0; j < size; ++j)
        next[j] = edge[v][j] & available[j];
      if (search(next, remaining - 1))
        return true;
      stack.pop_back();
      available[v >> 6] &= ~(1ull << (v & 63));
    }
    return false;
  }
  bool solve(int cap, std::vector<Partition> &graph, const uint8_t *obs) {
    for (int a = 0; a < N; ++a)
      for (int b = 0; b < a; ++b)
        if (obs[a] != obs[b]) {
          auto &r = graph[pairindex(a, b)];
          int n = 0;
          for (int u = 0; u < N; ++u)
            n += (r.p[u] != u);
          if (n >= cap - 1)
            nodes.push_back({a, b, n});
        }
    if (int(nodes.size()) < cap)
      return false;
    std::sort(nodes.begin(), nodes.end(),
              [](auto a, auto b) { return a.priority > b.priority; });
    int size = nodes.size();
    Adj all((size + 63) / 64);
    edge.resize(size, all);
    for (int i = 0; i < size; ++i) {
      auto [a, b, z] = nodes[i];
      auto &r = graph[pairindex(a, b)];
      all[i >> 6] |= 1ull << (i & 63);
      for (int j = 0; j < i; ++j) {
        auto [u, v, w] = nodes[j];
        if (r.p[u] != r.p[v])
          continue;
        edge[i][j >> 6] |= 1ull << (j & 63);
        edge[j][i >> 6] |= 1ull << (i & 63);
      }
    }
    return search(all, cap);
  }
};
} // namespace
extern "C" int pack(const uint8_t *obs, int m, const int *offsets,
                    const uint16_t *sites, int n, const int *ids, const int *p,
                    int k, const int *query, const int *caps, int *out,
                    int *witness, int *stats, int rounds) {
  std::vector<Partition> graph(T);
  std::map<Key, Partition> base;
  for (int z = 0; z < n; ++z) {
    int i = ids[z];
    int labels[N]{};
    if (i < 0) {
      if (-i > 667)
        return -1;
      std::copy_n(p + N * (-i - 1), N, labels);
    } else {
      if (i >= m)
        return -1;
      auto begin = offsets[i], end = offsets[i + 1];
      if (begin < 0 || end <= begin || end - begin > 32)
        return -2;
      for (int a = begin; a < end; ++a) {
        int map[4 * N]{}, next = 0;
        int s = sites[a];
        if (s >= 667)
          return -3;
        for (int t = 0; t < N; ++t) {
          int u = obs[s * N + t];
          if (u >= 4)
            return -4;
          int &v = map[labels[t] * 4 + u];
          if (!v)
            v = ++next;
          labels[t] = v - 1;
        }
      }
    }
    int sizes[N]{}, first[N]{}, next[N]{};
    for (int t = 0; t < N; ++t) {
      int l = labels[t];
      if (l < 0 || l >= N)
        return -5;
      ++sizes[l];
      next[t] = first[l];
      first[l] = t + 1;
    }
    int major = std::max_element(sizes, sizes + N) - sizes;
    for (int t = 0; t < N; ++t)
      if (t != major && sizes[t] > 1) {
        Key key{};
        for (int q = first[t]; q; q = next[q - 1])
          key[(q - 1) >> 6] |= 1ull << ((q - 1) & 63);
        auto &b = base[key];
        for (int q = 0; q < N; ++q)
          if (labels[q] != t)
            b.link(q, first[labels[q]] - 1);
      }
    if (base.size() > 500000)
      return -6;
  }
  stats[0] = base.size();
  for (auto &[key, u] : base) {
    int r[N], n = 0;
    for (int i = 0; i < N; ++i)
      if (key[i >> 6] >> (i & 63) & 1) {
        for (int a = 0; a < n; ++a) {
          auto &b = graph[pairindex(r[a], i)];
          for (int j = 0; j < N; ++j)
            if (u.p[j] != j)
              b.link(j, u.p[j]);
        }
        r[n++] = i;
      }
  }
  for (int t = 0; t < rounds; ++t) {
    int added = 0;
    for (int a = 0; a < N; ++a)
      for (int b = 0; b < a; ++b) {
        auto &q = graph[pairindex(a, b)];
        int head[N]{}, list[N]{};
        for (int u = 0; u < N; ++u) {
          int h = q.root(u);
          for (int v = head[h]; v; v = list[v - 1])
            added += graph[pairindex(u, v - 1)].link(a, b);
          list[u] = head[h];
          head[h] = u + 1;
        }
      }
    stats[t + 1] = added;
    if (!added)
      break;
  }
  for (auto &q : graph)
    for (int v = 0; v < N; ++v)
      q.root(v);
  for (int j = 0; j < k; ++j) {
    int s = query[j];
    if (s < 0 || s >= 667 || caps[s] > N)
      return -7;
    Pack a;
    a.fuel = 1000;
    bool hit = a.solve(caps[s], graph, obs + s * N);
    out[j * 4] = a.nodes.size();
    out[j * 4 + 1] = a.depth;
    out[j * 4 + 2] = a.fuel;
    out[j * 4 + 3] = hit;
    if (hit) {
      int pos = 0;
      for (int v : a.stack) {
        witness[N * j + pos++] = a.nodes[v].a;
        witness[N * j + pos++] = a.nodes[v].b;
      }
    }
  }
  return 0;
}
