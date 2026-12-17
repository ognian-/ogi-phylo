// Proposal search on a low-slack support face. All resulting path lists are
// checked again.
#include "horizons_paths_core.cpp"
#include <bit>
namespace {
constexpr int N = T * (T - 1) / 2;
int pair_index(int a, int b) {
  if (a > b)
    std::swap(a, b);
  return b * (b - 1) / 2 + a;
}
struct Join {
  int a, b, id;
};
using Bits = std::vector<uint64_t>;
struct Clique {
  int work = 0;
  List selected;
  std::vector<Bits> edges;
  bool find(Bits avail, int need) {
    if (!need)
      return true;
    if (--work < 0)
      return false;
    int n = avail.size();
    List order, bound;
    Bits left = avail;
    for (int color = 1;; ++color) {
      bool any = false;
      auto current = left;
      for (int j = 0; j < n; ++j)
        while (current[j]) {
          any = true;
          int v = 64 * j + std::countr_zero(current[j]);
          left[j] &= ~(1ull << (v & 63));
          current[j] &= current[j] - 1;
          order.push_back(v);
          bound.push_back(color);
          for (int l = j; l < n; ++l)
            current[l] &= ~edges[v][l];
        }
      if (!any)
        break;
    }
    for (int j = int(order.size()) - 1; j >= 0; --j) {
      if (work < 0 || bound[j] < need)
        return false;
      int v = order[j];
      auto next = avail;
      for (int a = 0; a < n; ++a)
        next[a] &= edges[v][a];
      selected.push_back(v);
      if (find(std::move(next), need - 1))
        return true;
      selected.pop_back();
      avail[v >> 6] &= ~(1ull << (v & 63));
    }
    return false;
  }
};
struct Contacts {
  std::array<std::array<std::vector<std::pair<Point, Point>>, 4>, S> touch;
  std::vector<Partition> off;
  bool ready[N]{};
  int used[N]{}, visited = 0;
  Solver *solver;
  void build(Solver *d) {
    solver = d;
    off.resize(N);
    for (int j = 0; j < d->length; ++j) {
      int s = d->active[j];
      auto &row = d->parent[s];
      const auto *raw = d->c.raw.data() + T * s;
      for (int t = 0; t < T; ++t)
        if (row[t] != t) {
          for (int z = 0; z < 4; ++z)
            if (z != raw[t])
              touch[s][z].emplace_back(t, row[t]);
        }
    }
  }
  void add(Join &v) {
    int id = v.id;
    if (ready[id])
      return;
    ready[id] = true;
    ++visited;
    auto &p = off[id];
    std::iota(p.begin(), p.end(), 0);
    for (int j = 0; j < solver->length; ++j) {
      int s = solver->active[j];
      auto &row = solver->parent[s];
      if (root(row, v.a) != root(row, v.b))
        continue;
      for (auto [i, u] : touch[s][solver->c.raw[s * T + v.a]])
        if (p[i] != p[u]) {
          auto x = root(p, i), y = root(p, u);
          p[x] = y;
        }
    }
    for (int i = 0; i < T; ++i) {
      p[i] = root(p, i);
      used[id] += p[i] != i;
    }
  }
  bool separated(Join u, Join v) {
    return off[u.id][v.a] == off[u.id][v.b] || off[v.id][u.a] == off[v.id][u.b];
  }
  int solve(std::vector<Join> &v, int need, int fuel, int *result) {
    int n = v.size();
    std::stable_sort(v.begin(), v.end(),
                     [&](Join a, Join b) { return used[a.id] < used[b.id]; });
    int width = (n + 63) / 64;
    Bits all(width);
    Clique g;
    g.work = fuel;
    g.edges.resize(n, all);
    for (int i = 0; i < n; ++i) {
      all[i >> 6] |= 1ull << (i & 63);
      for (int j = 0; j < i; ++j)
        if (separated(v[i], v[j])) {
          g.edges[i][j >> 6] |= 1ull << (j & 63);
          g.edges[j][i >> 6] |= 1ull << (i & 63);
        }
    }
    if (!g.find(std::move(all), need))
      return g.work < 0 ? -1 : 0;
    for (int j : g.selected) {
      *result++ = v[j].a;
      *result++ = v[j].b;
    }
    return 1;
  }
};
} // namespace
extern "C" int packs(void *ptr, int count, const int *ids, int m,
                     const int *keys, const int *need, const int *offsets,
                     const int *pairs, int fuel, int *status, int *result) {
  if (!ptr || m < 1 || count < 1)
    return -1;
  auto &d = *static_cast<Context *>(ptr);
  auto s = std::make_unique<Solver>(Solver{d});
  int test[] = {0, 1};
  s->init(1, test);
  for (int i = 0; i < count; ++i) {
    if (ids[i] < 0 || size_t(ids[i]) >= d.bank.size())
      return -2;
    s->add(ids[i]);
  }
  auto graph = std::make_unique<Contacts>();
  graph->build(s.get());
  for (int h = 0; h < m; ++h) {
    int key = keys[h], n = need[h];
    if (key < 0 || key >= S || n <= 1 || n > L || offsets[h] < 0 ||
        offsets[h + 1] - offsets[h] > 12000)
      return -3;
    std::vector<Join> v;
    for (int j = offsets[h]; j < offsets[h + 1]; ++j) {
      int a = pairs[2 * j], b = pairs[2 * j + 1];
      if (a < 0 || a >= T || b < 0 || b >= T ||
          d.raw[key * T + a] == d.raw[key * T + b])
        return -4;
      Join t{a, b, pair_index(a, b)};
      graph->add(t);
      v.push_back(t);
    }
    status[h] = graph->solve(v, n, fuel, result + h * 2 * L);
  }
  return graph->visited;
}
