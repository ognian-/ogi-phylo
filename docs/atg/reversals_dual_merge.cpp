#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <numeric>
#include <set>
#include <vector>
namespace {
constexpr int N = 298, S = 667, L = 32;
using Matrix = std::vector<uint32_t>;
using Row = std::array<uint16_t, N>;
int root(int *p, int x) {
  while (p[x] != x)
    x = p[x];
  return x;
}
struct Instance {
  int count = 0, target = 0, s = 0, limit = 0, solutions = 0, visited = 0;
  int group[N]{}, origin[L]{}, symbol[L]{}, choice[L]{}, raw[L]{};
  uint32_t region[L]{};
  bool must[L][L]{};
  std::vector<Matrix> constraints;
  bool feasible(const Matrix &t, int values) const {
    int parent[L];
    std::iota(parent, parent + values, 0);
    for (auto row : t) {
      uint32_t touches = 0;
      for (; row; row &= row - 1)
        touches |= region[std::countr_zero(row)];
      int r = -1;
      for (; touches; touches &= touches - 1) {
        const int v = root(parent, std::countr_zero(touches));
        if (r == v)
          return false;
        if (r < 0)
          r = v;
        else
          parent[v] = r;
      }
    }
    return true;
  }
  bool solve(int depth, int values) {
    if (values + count - depth < target)
      return true;
    if (depth == count) {
      ++solutions;
      for (int a = 0; a < count; ++a)
        for (int b = 0; b < a; ++b)
          must[a][b] &= choice[a] == choice[b];
      return true;
    }
    if (++visited > limit || solutions >= 2500)
      return false;
    for (int id = 0; id <= values && id < target; ++id) {
      if (id == values)
        raw[id] = symbol[depth];
      if (raw[id] != symbol[depth])
        continue;
      region[depth] = 1u << id;
      choice[depth] = id;
      int size = std::max(values, id + 1);
      bool ok = true;
      for (auto &t : constraints)
        if (!feasible(t, size)) {
          ok = false;
          break;
        }
      if (ok && !solve(depth + 1, size))
        return false;
      region[depth] = 0;
    }
    return true;
  }
  int init(const int *component, const uint8_t *o, const std::vector<Row> &rows,
           int site, int cap, int budget) {
    s = site;
    target = cap;
    limit = budget;
    const int *p = component + site * N;
    std::vector<std::pair<int, int>> pairs;
    int weights[N]{}, sorted[N]{}, letters[4]{};
    for (int i = 0; i < N; ++i)
      ++weights[p[i]];
    for (int i = 0; i < N; ++i)
      if (weights[i])
        pairs.emplace_back(-weights[i], i);
    if (pairs.size() > L || cap > L || cap < 1)
      return -1;
    std::sort(pairs.begin(), pairs.end());
    for (auto [unused, i] : pairs) {
      origin[count] = i;
      symbol[count] = o[site * N + i];
      sorted[i] = count++;
    }
    for (int t = 0; t < N; ++t)
      group[t] = sorted[p[t]];
    uint32_t neighbor[N]{};
    std::set<Matrix> seen;
    for (const auto &row : rows) {
      int ids[N]{}, n = 0;
      for (int t = 0; t < N; ++t) {
        int u = row[t];
        if (!neighbor[u])
          ids[n++] = u;
        neighbor[u] |= 1u << group[t];
      }
      Matrix m;
      for (int j = 0; j < n; ++j) {
        uint32_t mask = neighbor[ids[j]];
        if (mask & (mask - 1))
          m.push_back(mask);
        neighbor[ids[j]] = 0;
      }
      if (m.size() < 2)
        continue;
      std::sort(m.begin(), m.end());
      if (seen.emplace(m).second)
        constraints.push_back(m);
    }
    std::sort(constraints.begin(), constraints.end(),
              [](auto &a, auto &b) { return a.size() > b.size(); });
    for (auto &r : must)
      std::fill_n(r, L, true);
    return 0;
  }
};
} // namespace
// Rows use 16-bit class identifiers. Class numbers have no significance.
extern "C" int merge(const uint8_t *obs, int m, const int *offset,
                     const uint16_t *sites, int k, const int *comp,
                     const int *query, int n, const int *ids, int *out,
                     const int *caps, int limit, int *merges) {
  std::vector<Row> rows(n);
  for (int z = 0; z < n; ++z) {
    int i = ids[z];
    int labels[N]{};
    if (i < 0) {
      if (-i > S)
        return -1;
      std::copy_n(comp + N * (-i - 1), N, labels);
    } else {
      if (i >= m)
        return -1;
      auto begin = offset[i], end = offset[i + 1];
      if (begin < 0 || end <= begin || end - begin > 32)
        return -2;
      for (int a = begin; a < end; ++a) {
        int map[4 * N]{}, next = 0;
        int s = sites[a];
        if (s >= S)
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
    for (int j = 0; j < N; ++j)
      rows[z][j] = uint16_t(labels[j]);
  }
  int written = 0;
  for (int j = 0; j < k; ++j) {
    int s = query[j];
    Instance a;
    if (a.init(comp, obs, rows, s, caps[s], limit))
      return -5;
    bool exact = a.solve(0, 0);
    int previous = written;
    if (exact && a.solutions > 0)
      for (int b = 0; b < a.count; ++b)
        for (int c = 0; c < b; ++c)
          if (a.must[b][c]) {
            int data[] = {s, a.origin[b], a.origin[c]};
            std::copy(data, data + 3, merges + 3 * written++);
            break;
          }
    int stats[] = {s,         a.count, a.target,    (int)a.constraints.size(),
                   a.visited, exact,   a.solutions, written - previous};
    std::copy_n(stats, 8, out + 8 * j);
  }
  return written;
}
