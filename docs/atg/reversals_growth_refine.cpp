#include "stitches_growth.cpp"
namespace {
struct Partition {
  std::array<int, T> groups{};
  int parts = 1;
  bool intersect(const int *labels) {
    int ids[T]{}, names[T]{};
    bool split = false;
    for (int i = 0; i < T; ++i) {
      int q = groups[i];
      if (ids[q] && names[q] != labels[i]) {
        split = true;
        break;
      }
      ids[q] = 1;
      names[q] = labels[i];
    }
    if (!split)
      return false;
    int rr[T]{}, value[T]{}, count = 0;
    // Compress the exact pair, no hashing of terminal coordinates.
    for (int i = 0; i < T; ++i) {
      int q = groups[i] * T + labels[i], j = 0;
      while (j < count && rr[j] != q)
        ++j;
      if (j == count)
        rr[count++] = q;
      value[i] = j;
    }
    std::copy(value, value + T, groups.begin());
    parts = count;
    return true;
  }
};
} // namespace
extern "C" int join_graphs(const uint8_t *raw, const int *packed,
                           const int *height, int rows, const int *prices,
                           int people, int *output, int *final) {
  if (people < 1 || people > 128 || rows <= 0)
    return 0;
  std::vector<Partition> states(S * people);
  for (int j = 0; j < S; ++j) {
    int value[T]{};
    for (int t = 0; t < T; ++t)
      value[t] = raw[j * T + t];
    for (int k = 0; k < people; ++k)
      states[j * people + k].intersect(value);
  }
  for (int z = 0; z < rows; ++z) {
    auto p = packed + 65 * z;
    int w = p[0], h = height[z];
    if (w < 1 || w > L || h < 0 || h > 1)
      return 0;
    uint64_t v[T]{}, a[T]{};
    for (int j = 0; j < w; ++j) {
      int k = p[j + 1];
      if (k < 0 || k >= S)
        return 0;
      for (int t = 0; t < T; ++t)
        v[t] |= uint64_t(raw[k * T + t]) << (2 * j);
    }
    std::copy(v, v + T, a);
    std::sort(a, a + T);
    int n = std::unique(a, a + T) - a;
    bool tight[128]{}, any = false;
    for (int k = 0; k < people; ++k) {
      int sum = 0;
      for (int i = 0; i < w; ++i)
        sum += prices[k * S + p[i + 1]];
      if (sum == n - 1 + h)
        any = tight[k] = true;
    }
    if (!any)
      continue;
    int labels[T]{};
    for (int t = 0; t < T; ++t)
      labels[t] = std::lower_bound(a, a + n, v[t]) - a;
    auto edges = connect(a, n);
    if (h == 0 && count(n, edges, 0) != 1)
      return 0;
    auto graph = h ? additions(a, n, edges, w) : std::vector<uint64_t>{};
    if (h && graph.empty())
      return 0;
    for (int j = 0; j < w; ++j) {
      int site = p[1 + j];
      UF uf(n);
      for (auto [u, v, c] : edges)
        if (c != j)
          uf.merge(u, v);
      for (auto z : graph) {
        int anchor = -1;
        for (int i = 0; i < n; ++i) {
          int c = label(z, a[i]);
          if (c < 0 || c == j)
            continue;
          if (anchor >= 0)
            uf.merge(anchor, i);
          anchor = i;
        }
      }
      int projected[T];
      for (int t = 0; t < T; ++t)
        projected[t] = uf.root(labels[t]);
      for (int k = 0; k < people; ++k)
        if (tight[k]) {
          auto &r = states[site * people + k];
          if (r.intersect(projected))
            output[(z * people + k) * L + j] = r.parts;
        }
    }
  }
  for (int j = 0; j < S; ++j)
    for (int k = 0; k < people; ++k)
      std::copy(states[j * people + k].groups.begin(),
                states[j * people + k].groups.end(), final + (k * S + j) * T);
  return 1;
}
