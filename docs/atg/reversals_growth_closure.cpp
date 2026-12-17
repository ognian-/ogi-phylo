// Iteratively refine the terminal partition forced by deleting one site.
// A putative tree contracts into labels represented by these refined words.
// The one-hidden search only needs pairs of different observed components.
#include "stitches_growth.cpp"
#include <cstring>

namespace {
struct Word {
  std::array<unsigned char, L> symbol{};
  bool operator<(const Word &b) const { return symbol < b.symbol; }
  bool operator==(const Word &b) const { return symbol == b.symbol; }
};
int distance(const Word &a, const Word &b, int w, int *diff) {
  int i = 0;
  for (int k = 0; k < w; k++)
    if (a.symbol[k] != b.symbol[k]) {
      if (i == 2)
        return 3;
      diff[i++] = k;
    }
  return i;
}
} // namespace
extern "C" int harden(int *group, const uint8_t *raw, const int *packed,
                      int nrows, const int *cost, int *out, int *criterion,
                      int enforce) {
  if (nrows < 1 || nrows > 100000)
    return 0;
  int states[S]{}, parent[S][T]{};
  for (int s = 0; s < S; ++s)
    for (int t = 0; t < T; ++t) {
      int g = group[s * T + t];
      if (g < 0 || g >= 256)
        return 0;
      parent[s][g] = raw[s * T + t];
      states[s] = std::max(states[s], g + 1);
    }
  try {
    for (int z = 0; z < nrows; ++z) {
      auto p = packed + 65 * z;
      int w = p[0], cap[L]{}, price = 0;
      if (w < 1 || w > L)
        return 0;
      Word names[T]{}, sorted[T]{};
      for (int j = 0; j < w; ++j) {
        int k = p[j + 1];
        if (k < 0 || k >= S)
          return 0;
        price += (cap[j] = cost[k]);
        for (int t = 0; t < T; ++t)
          names[t].symbol[j] = group[k * T + t];
      }
      std::copy(names, names + T, sorted);
      std::sort(sorted, sorted + T);
      int n = std::unique(sorted, sorted + T) - sorted;
      int h = price + 1 - n;
      if (h > 1)
        continue;
      if (h < 0) {
        criterion[z] = 1;
        continue;
      }
      int labels[T]{};
      for (int t = 0; t < T; ++t)
        labels[t] = std::lower_bound(sorted, sorted + n, names[t]) - sorted;
      std::vector<Edge> edges;
      UF uf(n);
      auto permitted = [&](const Word &x, const Word &y, int c) {
        auto r = parent[p[c + 1]];
        return !enforce || r[x.symbol[c]] != r[y.symbol[c]];
      };
      for (int i = 1; i < n; ++i)
        for (int j = 0; j < i; ++j) {
          int d[2]{};
          if (distance(sorted[i], sorted[j], w, d) == 1 &&
              permitted(sorted[i], sorted[j], d[0])) {
            edges.push_back({i, j, d[0]});
            uf.merge(i, j);
          }
        }
      if (h == 1 && uf.k == 1)
        continue;
      if (h == 0 && uf.k != 1) {
        criterion[z] = 2;
        continue;
      }
      std::vector<std::vector<Edge>> sets;
      std::vector<int> forest;
      if (h == 0) {
        if (common(n, edges, cap, forest)) {
          criterion[z] = 3;
          continue;
        }
        sets.push_back({});
      } else {
        // Any candidate must touch each component. Use the smallest pair.
        int sizes[T]{}, r[T]{}, k = 0;
        for (int i = 0; i < n; ++i)
          if (++sizes[uf.root(i)] == 1)
            r[k++] = uf.root(i);
        std::sort(r, r + k, [&](int a, int b) { return sizes[a] < sizes[b]; });
        std::vector<Word> cand;
        for (int i = 0; i < n; ++i)
          if (uf.root(i) == r[0])
            for (int j = 0; j < n; ++j)
              if (uf.root(j) == r[1]) {
                int d[2]{}, m = distance(sorted[i], sorted[j], w, d);
                if (m > 2)
                  continue;
                if (m == 2)
                  for (int b : {d[0], d[1]}) {
                    auto x = sorted[i];
                    x.symbol[b] = sorted[j].symbol[b];
                    cand.push_back(x);
                  }
                if (m == 1)
                  for (int b = 0; b < states[p[1 + d[0]]]; ++b) {
                    auto x = sorted[i];
                    x.symbol[d[0]] = b;
                    cand.push_back(x);
                  }
              }
        std::sort(cand.begin(), cand.end());
        cand.erase(std::unique(cand.begin(), cand.end()), cand.end());
        for (auto &x : cand) {
          if (std::binary_search(sorted, sorted + n, x))
            continue;
          auto e = edges;
          for (int i = 0; i < n; ++i) {
            int d[2]{};
            if (distance(sorted[i], x, w, d) == 1 &&
                permitted(sorted[i], x, d[0]))
              e.push_back({i, n, d[0]});
          }
          if (count(n + 1, e, 0) != 1 || common(n + 1, e, cap, forest))
            continue;
          sets.emplace_back(e.begin() + edges.size(), e.end());
        }
        if (sets.empty()) {
          criterion[z] = 4;
          continue;
        }
      }
      for (int j = 0; j < w; ++j) {
        int s = p[j + 1];
        if (states[s] > cost[s] + 1 || states[s] == 1)
          continue;
        UF kept(n);
        for (auto [u, v, c] : edges)
          if (c != j)
            kept.merge(u, v);
        for (auto &extra : sets) {
          int a = -1;
          for (auto [u, v, c] : extra)
            if (c != j) {
              if (a == -1)
                a = u;
              else
                kept.merge(u, a);
            }
        }
        if (kept.k <= 1)
          continue;
        int seen[T]{};
        for (int t = 0; t < T; ++t) {
          int v = group[s * T + t], g = kept.root(labels[t]) + 1;
          if (!seen[v])
            seen[v] = g;
          if (seen[v] != g) {
            out[z * L + j] = 1;
            if (enforce > 1) {
              int pairs[T]{}, next = 0;
              for (int y = 0; y < T; ++y) {
                int code = group[s * T + y] * T + kept.root(labels[y]);
                int j = 0;
                while (j < next && pairs[j] != code)
                  ++j;
                if (j == next)
                  pairs[next++] = code;
                if (j >= 255)
                  return 0;
                group[s * T + y] = j;
                parent[s][j] = raw[s * T + y];
              }
              states[s] = next;
              if (next > cost[s] + 1) {
                criterion[z] = 5;
                return 1;
              }
            }
            break;
          }
        }
      }
    }
  } catch (...) {
    return 0;
  }
  return 1;
}
