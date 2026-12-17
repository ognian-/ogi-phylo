#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <numeric>
#include <vector>
namespace {
constexpr int T = 298, S = 667;
using Label = std::array<uint16_t, T>;
using Forest = std::array<Label, S>;
int root(Label &p, int t) {
  while (p[t] != t)
    t = p[t] = p[p[t]];
  return t;
}
void link(Label &p, int a, int b) {
  int x = root(p, a);
  p[x] = root(p, b);
}
struct Sweep {
  const uint8_t *obs;
  const uint8_t *active;
  const int *offsets;
  const uint16_t *sites;
  const int *pairs;
  const int *caps;
  int n, m, k;
  uint64_t *out;
  int *witnesses;
  int *charge;
  std::vector<std::vector<std::pair<int, int>>> links;
  std::vector<int> used;
  bool clique(uint64_t *graph, uint64_t choices, int need, int *solution) {
    if (!need)
      return true;
    for (; std::popcount(choices) >= need;) {
      int i = std::countr_zero(choices);
      choices &= choices - 1;
      solution[need - 1] = i;
      if (clique(graph, choices & graph[i], need - 1, solution))
        return true;
    }
    return false;
  }
  void leaf(int id, Forest &p) {
    Label avoid[64];
    for (int j = 0; j < k; ++j)
      std::iota(avoid[j].begin(), avoid[j].end(), 0);
    for (int s : used) {
      Label &r = p[s];
      const uint8_t *raw = obs + s * T;
      uint64_t demand[4]{};
      for (int j = 0; j < k; ++j) {
        int u = pairs[2 * j], v = pairs[2 * j + 1];
        if (root(r, u) == root(r, v))
          demand[raw[u]] |= 1ull << j;
      }
      if ((demand[0] | demand[1] | demand[2] | demand[3]) == 0)
        continue;
      for (int t = 0; t < T; ++t) {
        int u = r[t];
        if (u == t)
          continue;
        int a = raw[t];
        for (uint64_t need = demand[a ^ 1] | demand[a ^ 2] | demand[a ^ 3];
             need; need &= need - 1)
          link(avoid[std::countr_zero(need)], t, u);
      }
    }
    auto g = out + k * id;
    for (int i = 0; i < k; ++i)
      for (int j = 0; j < k; ++j)
        if (i != j) {
          if (root(avoid[i], pairs[2 * j]) ==
              root(avoid[i], pairs[2 * j + 1])) {
            g[i] |= 1ull << j;
            g[j] |= 1ull << i;
          }
        }
    int need = caps[id] + 1;
    if (need <= k && clique(g, ~0ull >> (64 - k), need, witnesses + id * k))
      charge[id] = need;
  }
  void sweep(int begin, int end, const Forest &parent,
             const std::vector<int> &rows) {
    auto child = new Forest(parent);
    std::vector<int> later;
    for (int j : rows) {
      auto p = active + j * n;
      auto f = std::find(p + begin, p + end, 1);
      if (f == p + end)
        continue;
      if (f != p + begin || std::find(f, p + end, 0) != p + end) {
        later.push_back(j);
        continue;
      }
      for (int h = offsets[j]; h < offsets[j + 1]; ++h) {
        auto &r = (*child)[sites[h]];
        for (auto [a, b] : links[j])
          if (r[a] != r[b])
            link(r, a, b);
      }
    }
    if (begin + 1 == end)
      leaf(begin, *child);
    else {
      int mid = (begin + end) / 2;
      sweep(begin, mid, *child, later);
      sweep(mid, end, *child, later);
    }
    delete child;
  }
};
} // namespace
extern "C" int transfer(const uint8_t *obs, int m, const int *offsets,
                        const uint16_t *sites, int n, const uint8_t *active,
                        int k, const int *pairs, const int *caps,
                        uint64_t *graph, int *witnesses, int *charge) {
  if (n < 1 || m < 1 || k < 1 || k > 63)
    return -1;
  Sweep s{obs, active, offsets, sites, pairs,     caps,
          n,   m,      k,       graph, witnesses, charge};
  s.links.resize(m);
  auto p = new Forest;
  for (int i = 0; i < S; ++i) {
    auto &r = (*p)[i];
    std::iota(r.begin(), r.end(), 0);
    if (*std::max_element(obs + T * i, obs + T * (i + 1)))
      s.used.push_back(i);
  }
  for (int j = 0; j < m; ++j) {
    int word[T]{}, first[T]{};
    for (int h = offsets[j]; h < offsets[j + 1]; ++h) {
      int remap[T * 4]{}, count = 0;
      for (int t = 0; t < T; ++t) {
        int &v = remap[word[t] * 4 + obs[sites[h] * T + t]];
        if (!v)
          v = ++count;
        word[t] = v - 1;
      }
    }
    for (int t = 0; t < T; ++t) {
      int &u = first[word[t]];
      if (!u)
        u = t + 1;
      else
        s.links[j].emplace_back(u - 1, t);
    }
  }
  std::vector<int> rows(m);
  std::iota(rows.begin(), rows.end(), 0);
  s.sweep(0, n, *p, rows);
  delete p;
  return 0;
}
