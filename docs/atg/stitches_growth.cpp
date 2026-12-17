#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <numeric>
#include <vector>
namespace {
constexpr int T = 298, S = 667, L = 32;
constexpr uint64_t bits = 0x5555555555555555ULL;
int label(uint64_t u, uint64_t v) {
  auto w = u ^ v;
  w = (w | (w >> 1)) & bits;
  return std::has_single_bit(w) ? std::countr_zero(w) / 2 : -1;
}
struct UF {
  int p[T + 4];
  int k;
  explicit UF(int n) : k(n) { std::iota(p, p + n, 0); }
  int root(int i) {
    while (i != p[i]) {
      p[i] = p[p[i]];
      i = p[i];
    }
    return i;
  }
  bool merge(int i, int j) {
    i = root(i);
    j = root(j);
    if (i == j)
      return false;
    p[i] = j;
    --k;
    return true;
  }
};
struct Edge {
  int u, v, c;
};
std::vector<Edge> connect(uint64_t *a, int n) {
  std::vector<Edge> e;
  for (int i = 1; i < n; ++i)
    for (int j = 0; j < i; ++j) {
      int s = label(a[i], a[j]);
      if (s >= 0)
        e.push_back({i, j, s});
    }
  return e;
}
int count(int n, const std::vector<Edge> &e, uint32_t skip) {
  UF ds(n);
  for (auto [i, j, c] : e)
    if (!(skip & (1u << c)))
      ds.merge(i, j);
  return ds.k;
}
} // namespace
namespace {
// Find a common independent set of the graph and edge-color matroids.
// An alternating path begins at an edge crossing forest components and
// ends at an edge with spare color capacity. On failure the reachable
// saturated colors certify the obstruction, checked by deleting them.
uint32_t common(int n, const std::vector<Edge> &e, const int *cap,
                std::vector<int> &forest) {
  int m = int(e.size());
  std::vector<int> chosen(m);
  int paid[L]{};
  UF base(n);
  // Fast greedy graphic and partition independent set.
  for (int i = 0; i < m; ++i) {
    auto [u, v, c] = e[i];
    if (paid[c] < cap[c] && base.merge(u, v)) {
      chosen[i] = 1;
      ++paid[c];
    }
  }
  while (true) {
    forest.clear();
    for (int i = 0; i < m; ++i)
      if (chosen[i])
        forest.push_back(i);
    if (int(forest.size()) == n - 1)
      return 0;
    UF active(n);
    for (int j : forest)
      active.merge(e[j].u, e[j].v);
    std::vector<int> queue, pred(m, -2);
    for (int i = 0; i < m; ++i)
      if (!chosen[i] && active.root(e[i].u) != active.root(e[i].v)) {
        pred[i] = -1;
        queue.push_back(i);
      }
    uint32_t mask = 0;
    int end = -1;
    for (size_t h = 0; h < queue.size(); ++h) {
      int i = queue[h];
      if (!chosen[i]) {
        int c = e[i].c;
        if (paid[c] < cap[c]) {
          end = i;
          break;
        }
        if (mask & (1u << c))
          continue;
        mask |= 1u << c;
        for (int j : forest)
          if (e[j].c == c && pred[j] == -2) {
            pred[j] = i;
            queue.push_back(j);
          }
      } else {
        UF shortened(n);
        for (int j : forest)
          if (i != j)
            shortened.merge(e[j].u, e[j].v);
        for (int j = 0; j < m; ++j)
          if (!chosen[j] && pred[j] == -2 &&
              shortened.root(e[j].u) != shortened.root(e[j].v)) {
            pred[j] = i;
            queue.push_back(j);
          }
      }
    }
    if (end < 0) {
      int sum = 0;
      for (int c = 0; c < L; ++c)
        if (mask & (1u << c))
          sum += cap[c];
      if (mask == 0 || count(n, e, mask) - 1 <= sum)
        throw 1;
      return mask;
    }
    for (int i = end; i >= 0; i = pred[i]) {
      paid[e[i].c] += chosen[i] ? -1 : 1;
      chosen[i] ^= 1;
    }
  }
}

std::vector<uint64_t> additions(const uint64_t *a, int n,
                                const std::vector<Edge> &e, int w) {
  UF current(n);
  for (auto t : e)
    current.merge(t.u, t.v);
  if (current.k < 2)
    return {};
  int size[T + 4]{};
  for (int i = 0; i < n; ++i)
    ++size[current.root(i)];
  int few = current.root(0);
  for (int i = 0; i < n; ++i)
    if (size[current.root(i)] < size[few])
      few = current.root(i);
  std::vector<uint64_t> candidates;
  for (int i = 0; i < n; ++i)
    if (current.root(i) == few)
      for (int c = 0; c < w; ++c)
        for (uint64_t letter = 1; letter < 4; ++letter) {
          uint64_t u = a[i] ^ (letter << (2 * c));
          UF test = current;
          for (int z = 0; z < n; ++z)
            if (label(u, a[z]) >= 0)
              test.merge(i, z);
          if (test.k == 1)
            candidates.push_back(u);
        }
  std::sort(candidates.begin(), candidates.end());
  candidates.erase(std::unique(candidates.begin(), candidates.end()),
                   candidates.end());
  return candidates;
}
// In a minimum two-hidden completion, leave a smallest observed
// component along a shortest path to another. The first hidden vertex
// is adjacent to the starting component and at distance <=2 from a
// different one. The second single-hidden search completes the census.
std::vector<std::vector<Edge>> pairs(const uint64_t *a, int n,
                                     const std::vector<Edge> &e, int w) {
  UF current(n);
  for (auto t : e)
    current.merge(t.u, t.v);
  if (current.k < 2)
    return {};
  int size[T + 4]{};
  for (int i = 0; i < n; ++i)
    ++size[current.root(i)];
  int few = current.root(0);
  for (int i = 0; i < n; ++i)
    if (size[current.root(i)] < size[few])
      few = current.root(i);
  std::vector<uint64_t> candidates;
  for (int i = 0; i < n; ++i)
    if (current.root(i) == few)
      for (int c = 0; c < w; ++c)
        for (uint64_t letter = 1; letter < 4; ++letter) {
          uint64_t u = a[i] ^ (letter << (2 * c));
          if (std::binary_search(a, a + n, u))
            continue;
          for (int z = 0; z < n; ++z)
            if (current.root(z) != few) {
              uint64_t d = u ^ a[z];
              if (std::popcount((d | (d >> 1)) & bits) <= 2) {
                candidates.push_back(u);
                break;
              }
            }
        }
  std::sort(candidates.begin(), candidates.end());
  candidates.erase(std::unique(candidates.begin(), candidates.end()),
                   candidates.end());
  std::vector<std::vector<Edge>> graphs;
  std::vector<std::pair<uint64_t, uint64_t>> done;
  uint64_t b[T + 4]{};
  std::copy(a, a + n, b);
  for (auto u : candidates) {
    auto ext = e;
    b[n] = u;
    for (int j = 0; j < n; ++j) {
      int c = label(u, a[j]);
      if (c >= 0)
        ext.push_back({n, j, c});
    }
    if (count(n + 1, ext, 0) == 1)
      return {};
    for (auto v : additions(b, n + 1, ext, w)) {
      std::pair<uint64_t, uint64_t> key = std::minmax(u, v);
      if (std::find(done.begin(), done.end(), key) != done.end())
        continue;
      done.push_back(key);
      auto graph = ext;
      for (int j = 0; j <= n; ++j) {
        int c = label(v, b[j]);
        if (c >= 0)
          graph.push_back({n + 1, j, c});
      }
      graphs.push_back(std::move(graph));
    }
  }
  return graphs;
}
} // namespace

extern "C" int check_graph(int n, const int *edges, int m, const int *cap,
                           int *selected, uint32_t *fail) {
  if (n <= 0 || n > T + 4 || m < 0 || m > 100000)
    return 0;
  std::vector<Edge> e;
  for (int i = 0; i < m; ++i) {
    auto p = edges + 3 * i;
    if (p[0] < 0 || p[0] >= n || p[1] < 0 || p[1] >= n || p[2] < 0 || p[2] >= L)
      return 0;
    e.push_back({p[0], p[1], p[2]});
  }
  std::vector<int> forest;
  try {
    *fail = common(n, e, cap, forest);
  } catch (...) {
    return 0;
  }
  for (int j : forest)
    selected[j] = 1;
  return 1;
}

extern "C" int check_all(const uint8_t *raw, const int *packed,
                         const int *bound, int rows, const int *prices,
                         int people, int *output, uint32_t *failures,
                         int mode) {
  if (rows <= 0 || people <= 0 || people > 256 || mode < 0 || mode > 2)
    return 0;
  for (int z = 0; z < rows; ++z) {
    auto sites = packed + 65 * z;
    int w = *sites;
    if (w < 1 || w > L)
      return 0;
    auto dst = output + z * 6;
    uint64_t a[T + 2]{};
    for (int j = 0; j < w; ++j) {
      int s = sites[j + 1];
      if (s < 0 || s >= S)
        return 0;
      for (int t = 0; t < T; ++t)
        a[t] |= uint64_t(raw[s * T + t]) << (2 * j);
    }
    std::sort(a, a + T);
    int n = std::unique(a, a + T) - a;
    int h = bound[z] + 1 - n;
    dst[0] = n;
    dst[1] = h;
    if (h != mode)
      continue;
    auto e = connect(a, n);
    int k = count(n, e, 0);
    dst[2] = k;
    if (!mode && k != 1)
      continue;
    std::vector<std::vector<Edge>> sets;
    if (mode == 2) {
      sets = pairs(a, n, e, w);
      dst[3] = int(sets.size());
      if (!dst[3])
        continue;
    } else {
      std::vector<uint64_t> candidates =
          mode ? additions(a, n, e, w) : std::vector<uint64_t>{0};
      dst[3] = int(candidates.size());
      if (!dst[3])
        continue;
      for (auto u : candidates) {
        auto ext = e;
        if (mode)
          for (int j = 0; j < n; ++j) {
            int c = label(u, a[j]);
            if (c >= 0)
              ext.push_back({n, j, c});
          }
        sets.push_back(std::move(ext));
      }
    }
    using Costs = std::array<int, L>;
    std::vector<std::pair<Costs, uint32_t>> memo;
    for (int p = 0; p < people; ++p) {
      Costs costs{};
      int sum = 0;
      for (int i = 0; i < w; ++i)
        sum += (costs[i] = prices[p * S + sites[i + 1]]);
      if (sum != bound[z])
        continue;
      ++dst[4];
      auto found = std::find_if(memo.begin(), memo.end(), [&](const auto &t) {
        return t.first == costs;
      });
      auto &f = failures[z * people + p];
      if (found != memo.end()) {
        f = found->second;
        continue;
      }
      ++dst[5];
      std::vector<int> forest;
      try {
        for (auto &ed : sets)
          if (!(f = common(n + mode, ed, costs.data(), forest)))
            break;
      } catch (...) {
        return 0;
      }
      memo.emplace_back(costs, f);
    }
  }
  return 1;
}
