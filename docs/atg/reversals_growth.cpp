// Fast discovery only. Python rebuilds terminal blocks, bounds and edge sets.
#include "stitches_growth.cpp"

namespace {
using vector = std::vector<int>;
using Missing = std::array<uint8_t, T + 1>;
struct Zone {
  int site;
  Missing states{};
  int changes{};
};
struct View {
  int n, w, hidden;
  std::vector<std::vector<Edge>> sets;
  std::vector<Zone> zones;
  View(const uint8_t *raw, const int *sites, int h, const int *maxima)
      : w(sites[0]), hidden(h) {
    uint64_t v[T]{}, a[T]{};
    bool inside[S]{};
    for (int j = 0; j < w; ++j) {
      int k = sites[j + 1];
      inside[k] = true;
      for (int t = 0; t < T; ++t)
        v[t] |= uint64_t(raw[k * T + t]) << (2 * j);
    }
    std::copy(v, v + T, a);
    std::sort(a, a + T);
    n = std::unique(a, a + T) - a;
    int labels[T]{};
    for (int t = 0; t < T; ++t)
      labels[t] = std::lower_bound(a, a + n, v[t]) - a;
    auto edges = connect(a, n);
    if (h == 0 && count(n, edges, 0) == 1)
      sets.push_back(edges);
    if (h == 1)
      for (auto z : additions(a, n, edges, w)) {
        auto e = edges;
        for (int i = 0; i < n; ++i) {
          int c = label(a[i], z);
          if (c >= 0)
            e.push_back({i, n, c});
        }
        sets.push_back(e);
      }
    if (sets.empty())
      return;
    for (int j = 0; j < S; ++j)
      if (!inside[j] && maxima[j]) {
        Zone f{j};
        bool ok = true;
        for (int t = 0; t < T; ++t) {
          auto &set = f.states[labels[t]];
          uint8_t b = 1u << raw[j * T + t];
          if (set && !(set & b) && ++f.changes > maxima[j]) {
            ok = false;
            break;
          }
          set |= b;
        }
        if (ok)
          zones.push_back(f);
      }
  }
  int failure(const int *prices, const int *cap, int stronger) const {
    std::vector<const Zone *> saturated, units;
    for (auto &f : zones) {
      int slack = prices[f.site] - f.changes;
      if (slack < 0)
        return 1;
      if (!slack)
        saturated.push_back(&f);
      if (slack == 1)
        units.push_back(&f);
    }
    for (auto &graph : sets) {
      auto e = graph;
      for (auto f : saturated) {
        std::erase_if(e, [&](const Edge &a) {
          return a.v < n && !(f->states[a.u] & f->states[a.v]);
        });
        if (e.size() < size_t(n + hidden - 1))
          break;
      }
      if (e.size() < size_t(n + hidden - 1))
        continue;
      if (hidden && !saturated.empty()) {
        int size;
        do {
          size = e.size();
          UF base(n);
          for (auto [i, j, c] : e)
            if (j < n)
              base.merge(i, j);
          for (auto f : saturated) {
            uint8_t labels[T]{}, possible = 15;
            for (auto [i, j, c] : e)
              if (j == n)
                labels[base.root(i)] |= f->states[i];
            for (int i = 0; i < n; ++i)
              if (base.root(i) == i)
                possible &= labels[i];
            std::erase_if(e, [&](const Edge &a) {
              return a.v == n && !(f->states[a.u] & possible);
            });
          }
        } while ((int)e.size() != size && e.size() >= size_t(n));
      }
      std::vector<int> forest;
      if (e.size() < size_t(n + hidden - 1) || count(n + hidden, e, 0) != 1 ||
          common(n + hidden, e, cap, forest))
        continue;
      if (!stronger || units.empty() || hidden)
        return 0;
      // A site with one available extra mutation can add at most one
      // new state in a single fiber. Try all candidate new states.
      bool live = true;
      for (auto f : units) {
        std::vector<Edge> ok, bad;
        for (auto a : e)
          ((f->states[a.u] & f->states[a.v]) ? ok : bad).push_back(a);
        if (bad.empty() ||
            (ok.size() >= size_t(n - 1) && count(n, ok, 0) == 1 &&
             !common(n, ok, cap, forest)))
          continue;
        auto fix = [&]() {
          for (auto [i, j, c] : bad)
            for (int u : {i, j})
              for (int b = 1; b < 16; b *= 2) {
                if (!(f->states[u == i ? j : i] & b))
                  continue;
                auto t = ok;
                for (auto a : bad) {
                  if (a.u == u && f->states[a.v] & b)
                    t.push_back(a);
                  if (a.v == u && f->states[a.u] & b)
                    t.push_back(a);
                }
                if (t.size() >= size_t(n - 1) && count(n, t, 0) == 1 &&
                    !common(n, t, cap, forest))
                  return true;
              }
          return false;
        };
        if (!fix()) {
          live = false;
          break;
        }
      }
      if (live)
        return 0;
    }
    return 2;
  }
};
} // namespace
extern "C" int screen(const uint8_t *raw, const int *packed, const int *height,
                      int rows, const int *prices, int people, int strength,
                      uint8_t *output, int64_t *stats) {
  if (people <= 0 || people > 512 || rows <= 0)
    return 0;
  int maxima[S]{};
  for (int s = 0; s < S; ++s)
    for (int k = 0; k < people; ++k)
      maxima[s] = std::max(maxima[s], prices[k * S + s]);
  try {
    for (int z = 0; z < rows; ++z) {
      auto p = packed + 65 * z;
      if (*p <= 0 || *p > 32 || height[z] < 0 || height[z] > 1)
        return 0;
      for (int i = 1; i <= *p; ++i)
        if (p[i] < 0 || p[i] >= S)
          return 0;
      View g(raw, p, height[z], maxima);
      if (g.sets.empty())
        return 0;
      for (int k = 0; k < people; ++k) {
        int cap[L]{}, sum = 0;
        auto x = prices + k * S;
        for (int i = 0; i < *p; ++i)
          sum += (cap[i] = x[p[1 + i]]);
        if (sum != g.n + height[z] - 1)
          continue;
        int f = g.failure(x, cap, strength);
        output[z * people + k] = f;
        ++stats[f];
      }
    }
  } catch (...) {
    return 0;
  }
  return 1;
}
