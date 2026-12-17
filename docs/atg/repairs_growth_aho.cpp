// Forced rooted triples from a collection of tight unit projection rows.
// Every recurring color must be connected at the conditioned minimum.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <map>
#include <numeric>
#include <vector>

namespace {
constexpr int T = 298;
struct B {
  std::array<uint64_t, 5> w{};
  auto operator<=>(const B &) const = default;
  bool has(int t) const { return (w[t / 64] >> (t % 64)) & 1; }
  void add(int t) { w[t / 64] |= 1ULL << (t % 64); }
  int count() const {
    int n = 0;
    for (auto v : w)
      n += std::popcount(v);
    return n;
  }
  template <class F> void visit(F f) const {
    for (int u = 0; u < 5; ++u)
      for (auto v = w[u]; v; v &= v - 1)
        f(u * 64 + std::countr_zero(v));
  }
  B operator&(const B &b) const {
    B c;
    for (int u = 0; u < 5; ++u)
      c.w[u] = w[u] & b.w[u];
    return c;
  }
};
struct Rule {
  B x, y;
};
struct Aho {
  B conflict{};
  bool compatible(B v, const std::vector<Rule> &rules) {
    if (v.count() <= 2 || rules.empty())
      return true;
    int parent[T];
    std::iota(parent, parent + T, 0);
    auto find = [&](int i) {
      while (i != parent[i]) {
        parent[i] = parent[parent[i]];
        i = parent[i];
      }
      return i;
    };
    std::vector<Rule> active;
    for (auto &rule : rules) {
      auto x = rule.x & v;
      if (x.count() < 2)
        continue;
      auto y = rule.y & v;
      if (y.count() == 0)
        continue;
      int h = -1;
      x.visit([&](int z) {
        int r = find(z);
        if (h < 0)
          h = r;
        else
          parent[r] = h;
      });
      active.push_back({x, y});
    }
    std::map<int, B> parts;
    v.visit([&](int i) { parts[find(i)].add(i); });
    if (parts.size() == 1) {
      conflict = v;
      return false;
    }
    for (auto [_, b] : parts)
      if (!compatible(b, active))
        return false;
    return true;
  }
};
} // namespace

// For repeated classes C,D of one projection and t in D the forced
// rooted triples are xy|z with x,y in C and z in D minus {t}.
extern "C" int check(const uint8_t *raw, const int *packed, int n, int *out,
                     int64_t *stats) {
  std::map<B, int> keys;
  std::vector<std::vector<int>> others;
  std::vector<B> masks;
  for (int j = 0; j < n; ++j) {
    auto p = packed + 65 * j;
    if (p[0] < 1 || p[0] > 32)
      return -1;
    int a[T]{};
    for (int i = 1; i <= p[0]; ++i) {
      if (p[i] < 0 || p[i] >= 667)
        return -1;
      int tag[4 * T]{}, sz = 0;
      for (int k = 0; k < T; ++k) {
        auto x = raw[p[i] * T + k];
        if (x > 3)
          return -1;
        auto &z = tag[a[k] * 4 + x];
        if (!z)
          z = ++sz;
        a[k] = z - 1;
      }
    }
    B classes[T]{};
    int m = 0;
    for (int t = 0; t < T; ++t) {
      classes[a[t]].add(t);
      m = std::max(m, a[t] + 1);
    }
    int len = 0;
    for (int i = 0; i < m; ++i)
      if (classes[i].count() > 1)
        classes[len++] = classes[i];
    int ids[T];
    for (int i = 0; i < len; ++i) {
      auto [it, inserted] = keys.try_emplace(classes[i], int(others.size()));
      if (inserted) {
        masks.push_back(classes[i]);
        others.emplace_back();
      }
      ids[i] = it->second;
    }
    for (int i = 0; i < len; ++i) {
      auto &c = others[ids[i]];
      for (int k = 0; k < len; ++k)
        if (k != i)
          c.push_back(ids[k]);
    }
  }
  std::vector<Rule> lookup[T];
  stats[0] = others.size();
  for (auto &[x, id] : keys) {
    auto &ys = others[id];
    std::sort(ys.begin(), ys.end());
    ys.erase(std::unique(ys.begin(), ys.end()), ys.end());
    stats[1] += ys.size();
    B match[T]{};
    for (int k : ys)
      masks[k].visit([&](int t) {
        for (int w = 0; w < 5; ++w)
          match[t].w[w] |= masks[k].w[w];
      });
    for (int t = 0; t < T; ++t)
      if (match[t].has(t)) {
        match[t].w[t / 64] ^= 1ULL << (t % 64);
        lookup[t].push_back({x, match[t]});
      }
  }
  int bad = 0;
  for (int t = 0; t < T; ++t) {
    B v;
    for (int k = 0; k < T; ++k)
      if (k != t)
        v.add(k);
    Aho test;
    if (!test.compatible(v, lookup[t])) {
      test.conflict.visit([&](int j) { out[t * T + j] = 1; });
      ++bad;
    }
  }
  return bad;
}
