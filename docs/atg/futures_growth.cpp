// Pricing oracle only. A selected inequality is separately checked by
// minimum spanning trees in Python and by the native receipt verifier.
#include "stitches_growth.cpp"
#include <cmath>

namespace {
using levels = std::array<double, L>;
struct Graph {
  std::array<std::vector<std::pair<int, int>>, L> edges;
  int n;
  int price[L + 1]{};
  explicit Graph(int n, const std::vector<Edge> &e) : n(n) {
    for (auto [u, v, c] : e)
      edges[c].push_back({u, v});
  }
  double tree(int w, const int *order, const levels &y, levels &vertex) {
    UF uf(n);
    double value = 0;
    for (int j = 0; j < w; ++j) {
      int c = order[j];
      int before = uf.k;
      for (auto [u, v] : edges[c])
        uf.merge(u, v);
      vertex[c] = before - uf.k;
      value += y[c] * vertex[c];
      price[j] = int(vertex[c]);
    }
    if (uf.k != 1)
      throw 1;
    return value;
  }
};

struct Quote {
  double gain{};
  uint32_t first{}, second{};
  int bonus{};
};

Quote solve(std::vector<Graph> &graphs, int w, const int *sites,
            const int *base, const double *x, double slack, int iter,
            int levels_count) {
  const double premium = 1. - slack;
  levels budget{}, y{}, point{};
  int order[L]{};
  for (int j = 0; j < w; ++j) {
    const int s = sites[j];
    budget[j] = base[s] + std::max(0., x[s]) / premium;
    y[j] = 1. / budget[j];
    order[j] = j;
  }
  Quote result{};
  for (int step = 0; step < iter; ++step) {
    std::sort(order, order + w,
              [&](int a, int b) { return y[a] != y[b] ? y[a] < y[b] : a < b; });
    levels vertex{};
    double cheapest = 1.e300;
    for (auto &g : graphs) {
      levels tree{};
      const double p = g.tree(w, order, y, tree);
      if (p < cheapest) {
        cheapest = p;
        vertex = tree;
      }
    }
    double target = 0;
    for (int j = 0; j < w; ++j)
      target += budget[j] * y[j];
    // Every suffix is priced by this same Kruskal ordering, including
    // both suffix levels within each possible hidden completion.
    if (step == 0 || step == iter - 1 || cheapest > target + 1.e-9) {
      uint32_t mask[L + 1]{};
      double spent[L + 1]{};
      for (int k = w - 1; k >= 0; --k) {
        int c = order[k], s = sites[c];
        mask[k] = mask[k + 1] | (1u << c);
        spent[k] = spent[k + 1] + x[s];
        for (auto &g : graphs)
          g.price[k] += g.price[k + 1] - base[s];
      }
      for (int k = 0; k < w; ++k) {
        int minLevel = (levels_count == 1 || graphs.size() == 1) ? w : k + 1;
        for (int j = minLevel; j <= w; ++j) {
          int W = 10000;
          for (const auto &g : graphs)
            W = std::min(W, g.price[k] + g.price[j]);
          if (W <= 0)
            continue;
          double residual = premium * W - spent[k] - spent[j];
          if (residual < 1.e-7)
            continue;
          // Compare gain after normalizing the maximum site coefficient.
          double score = residual / (W + 1 + int(j < w));
          if (score > result.gain)
            result = {score, mask[k], mask[j], W};
        }
      }
      if (result.gain > 0)
        break;
    }
    // Frank-Wolfe projection toward the coordinatewise upper hull of
    // the reachable color-count vectors. Iterate even if the current
    // continuous direction fails to yield an integral two-level quote.
    if (!step)
      point = vertex;
    else {
      double gap = 0, norm = 0;
      for (int j = 0; j < w; ++j) {
        double delta = point[j] - vertex[j];
        gap += delta * y[j];
        norm += delta * delta;
      }
      if (gap <= 1.e-10 || norm == 0)
        break;
      double eta = std::min(1., gap / norm);
      for (int j = 0; j < w; ++j)
        point[j] += eta * (vertex[j] - point[j]);
    }
    double err = 0;
    for (int j = 0; j < w; ++j) {
      y[j] = std::max(0., point[j] - budget[j]);
      err += y[j] * y[j];
    }
    if (err < 1.e-14)
      break;
  }
  return result;
}
} // namespace

extern "C" int reprice(const uint8_t *raw, const int *packed, const int *rhs,
                       const int *base, int rows, const double *points, int np,
                       const int *panel, int ply, int iter, int levels_count,
                       uint32_t *output, int64_t *stats) {
  if (rows <= 0 || np <= 0 || ply <= 0 || iter <= 0 || levels_count < 1 ||
      levels_count > 2)
    return 0;
  for (int z = 0; z < rows; ++z) {
    auto p = packed + 65 * z;
    const int w = *p;
    if (w < 1 || w > L)
      return 0;
    uint64_t a[T]{};
    int lower = rhs[z];
    for (int j = 0; j < w; ++j) {
      int s = p[j + 1];
      if (s < 0 || s >= S || base[s] < 1 || base[s] > 3)
        return 0;
      lower += base[s];
      for (int t = 0; t < T; ++t)
        a[t] |= uint64_t(raw[s * T + t]) << (2 * j);
    }
    std::sort(a, a + T);
    int n = std::unique(a, a + T) - a;
    int h = lower + 1 - n;
    if (h < 0 || h > 1)
      return 0;
    std::vector<Graph> graphs;
    auto e = connect(a, n);
    if (h == 0)
      graphs.emplace_back(n, e);
    else {
      for (auto u : additions(a, n, e, w)) {
        auto ext = e;
        for (int t = 0; t < n; ++t) {
          int c = label(u, a[t]);
          if (c >= 0)
            ext.push_back({n, t, c});
        }
        graphs.emplace_back(n + 1, ext);
      }
    }
    if (graphs.empty()) {
      ++stats[0];
      continue;
    }
    stats[1] += graphs.size();
    for (int r = 0; r < ply; ++r) {
      int k = z * ply + r, idx = panel[k];
      if (idx < 0)
        continue;
      if (idx >= np)
        return 0;
      auto x = points + idx * S;
      double slack = -rhs[z];
      for (int j = 1; j <= w; ++j)
        slack += x[p[j]];
      if (slack > 1. - 1.e-9)
        continue;
      ++stats[2];
      Quote best;
      try {
        best = solve(graphs, w, p + 1, base, x, slack, iter, levels_count);
      } catch (...) {
        return 0;
      }
      if (best.gain > 0) {
        ++stats[3];
        output[3 * k] = best.first;
        output[3 * k + 1] = best.second;
        output[3 * k + 2] = best.bonus;
      }
    }
  }
  return 1;
}

// Classify newly generated supports before the expensive spanning search.
// Hidden counts above one have no h primitive and are left unquoted.
extern "C" int census(const uint8_t *raw, const int *packed, int n, int *out) {
  if (n <= 0 || n > 1000000)
    return 0;
  for (int i = 0; i < n; ++i) {
    auto p = packed + 65 * i;
    const int w = *p;
    if (w <= 0 || w > L)
      return 0;
    uint64_t lines[T]{};
    for (int j = 0; j < w; ++j) {
      int s = p[j + 1];
      if (s < 0 || s >= S)
        return 0;
      for (int t = 0; t < T; ++t)
        lines[t] |= uint64_t(raw[s * T + t]) << (2 * j);
    }
    std::sort(lines, lines + T);
    int m = std::unique(lines, lines + T) - lines;
    auto e = connect(lines, m);
    const int k = count(m, e, 0);
    out[3 * i] = m;
    out[3 * i + 1] = k;
    out[3 * i + 2] = k == 1 ? 0 : (additions(lines, m, e, w).empty() ? 2 : 1);
  }
  return 1;
}
