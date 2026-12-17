#define FUTURES_LIBRARY
#include "futures_signal.cpp"
#undef FUTURES_LIBRARY

struct Table {
  std::array<std::array<uint64_t, 256>, 4> permitted{}, need{};
  int n;
  uint64_t active;
  Table(const Vector &c, const std::vector<Vector> &goals, int changes,
        uint32_t remove, uint32_t add)
      : n(changes) {
    assert(changes <= 32 && goals.size() <= 64);
    active = ~uint64_t(0) >> (64 - goals.size());
    uint64_t required[32] = {}, forbidden[32] = {};
    for (unsigned k = 0; k < goals.size(); k++) {
      uint64_t label = uint64_t(1) << k;
      for (int i = 0; i < changes; ++i) {
        int d =
            c[i] - goals[k][i] + int((add >> i) & 1) - int((remove >> i) & 1);
        if (std::abs(d) > 1)
          active &= ~label;
        if (d > 0)
          required[i] |= label;
        if (d < 0)
          forbidden[i] |= label;
      }
    }
    for (int a = 0; a < 4; a++)
      for (int b = 0; b < 256; b++) {
        uint64_t match = active, can = active;
        for (int k = 0; k < 8; k++) {
          int pos = 8 * a + k;
          if (b & (1 << k))
            match &= ~forbidden[pos];
          else
            match &= can &= ~required[pos];
        }
        permitted[a][b] = match;
        need[a][b] = can;
      }
  }
  uint64_t at(uint32_t bits) const {
    return permitted[0][uint8_t(bits)] & permitted[1][uint8_t(bits >> 8)] &
           permitted[2][uint8_t(bits >> 16)] &
           permitted[3][uint8_t(bits >> 24)];
  }
  uint64_t possible(uint32_t bits) const {
    return need[0][uint8_t(bits)] & need[1][uint8_t(bits >> 8)] &
           need[2][uint8_t(bits >> 16)] & need[3][uint8_t(bits >> 24)];
  }
};
struct Short {
  std::array<uint32_t, 4> state;
  uint32_t variable;
  bool operator==(const Short &other) const { return state == other.state; }
};
static inline uint32_t apart(const Short &a, const Short &b) {
  uint32_t h = 0;
  for (int k = 0; k < 4; k++)
    h |= a.state[k] & b.state[k];
  return ~h;
}
static inline Short unite(const Short &a, const Short &b) {
  Short c;
  uint32_t miss = apart(a, b);
  for (int i = 0; i < 4; i++)
    c.state[i] = (a.state[i] & b.state[i]) | ((a.state[i] | b.state[i]) & miss);
  c.variable = a.variable | b.variable | miss;
  return c;
}
struct Query : Frontier {
  using Frontier::Frontier;
  std::vector<Short> fixed, variable, exterior;
  std::vector<uint64_t> cached;
  Vector parent, stamp;
  int token = 0, focus = 0;
  bool can_reuse = true;
  uint64_t reused = 0, stopped = 0, compared = 0, changed = 0;
  uint32_t low;
  void root(int x, int p) {
    parent[x] = p;
    if (leaf(x))
      return;
    auto [a, b] = branches(x, p);
    root(a, x);
    root(b, x);
    fixed[x] = unite(fixed[a], fixed[b]);
  }
  void dirty(int x) {
    while (x >= 0 && stamp[x] != token) {
      stamp[x] = token;
      x = parent[x];
    }
  }
  inline bool same(int x, int p) const {
    return stamp[x] != token && parent[x] == p;
  }
  Short update(int x, int p) {
    if (leaf(x) || same(x, p))
      return fixed[x];
    auto [a, b] = branches(x, p);
    return variable[x] = unite(update(a, x), update(b, x));
  }
  Short get(int x, int p) const {
    return (leaf(x) || same(x, p)) ? fixed[x] : variable[x];
  }
  template <bool build>
  uint64_t probe(int x, int p, Short outside, const Table &tab) {
    if constexpr (!build) {
      if (can_reuse && same(x, p) && outside == exterior[x]) {
        ++reused;
        return cached[x];
      }
    }
    auto inside = build ? fixed[x] : get(x, p);
    uint64_t hits = tab.at(apart(inside, outside));
    ++compared;
    if (!leaf(x)) {
      if (build || tab.possible(inside.variable)) {
        auto [a, b] = branches(x, p);
        auto left = build ? fixed[a] : get(a, x);
        auto right = build ? fixed[b] : get(b, x);
        hits |= probe<build>(a, x, unite(outside, right), tab);
        hits |= probe<build>(b, x, unite(outside, left), tab);
      } else
        ++stopped;
    }
    if constexpr (build) {
      exterior[x] = outside;
      cached[x] = hits;
    }
    return hits;
  }
  void prepare(int f) {
    if (f < 1 || f > std::min(32, m) || goals.empty() || goals.size() > 64)
      throw std::invalid_argument("Expected 1..32 sites and 1..64 targets");
    focus = f;
    low = ~uint32_t(0) >> (32 - f);
    fixed.resize(ua + 1);
    variable.resize(ua + 1);
    exterior.resize(ua + 1);
    cached.resize(ua + 1);
    stamp.assign(ua + 1, -1);
    parent.assign(ua + 1, -1);
    for (int i = 0; i <= ua; i++)
      if (leaf(i)) {
        for (int k = 0; k < 4; k++)
          fixed[i].state[k] = down[i][0][k] & low;
        fixed[i].variable = 0;
      }
  }
  uint64_t apply(const Record &child, const Graph &save, const Table &filter,
                 bool cold) {
    auto z = child.m;
    ++token;
    dirty(z.u);
    dirty(z.v);
    dirty(z.l.first);
    dirty(z.l.second);
    dirty(z.r.first);
    dirty(z.r.second);
    perform(z);
    can_reuse = !cold;
    update(adj[ua][0], ua);
    uint64_t support = probe<false>(adj[ua][0], ua, fixed[ua], filter);
    if (cold && token <= 2) {
      reset();
      uint64_t exact = 0;
      for (int i = 0; i <= ua; i++)
        for (int j : adj[i])
          if (i < j) {
            exact |= filter.at(
                clash(direction(i, j).profile[0], direction(j, i).profile[0]));
          }
      assert(exact == support);
    }
    for (int x : {z.u, z.v})
      for (int y : save[x])
        adj[y] = save[y];
    for (int x : {z.l.first, z.l.second, z.r.first, z.r.second})
      if (x >= 0)
        adj[x] = save[x];
    return support;
  }
  void scan(int f, int first_level, int gate, int take, int from, bool cold) {
    prepare(f);
    int baseline = price();
    Graph original = adj;
    Charges a, b;
    std::vector<Record> top;
    visit<true>(first_level, a, [&](Record r) {
      if (r.p == first_level)
        top.push_back(r);
    });
    Keys seen;
    uint64_t current = 0, qualifying = 0, first_ok = 0;
    std::array<std::array<uint64_t, 2>, 4> cohorts{};
    std::vector<uint64_t> candidates(goals.size());
    std::cout << "stage " << baseline << " " << top.size() << " "
              << goals.size() << " " << f << std::endl;
    int ordinal = 0;
    for (auto &x : top) {
      adj = original;
      perform(x.m);
      if (!seen.insert(canonical()).second)
        continue;
      if (ordinal++ < from)
        continue;
      if (take > 0 && current >= uint64_t(take))
        break;
      ++current;
      auto save = adj;
      assert(vectorize() == first_level);
      root(adj[ua][0], ua);
      std::map<uint64_t, Table> classes;
      auto tab = [&](uint32_t r, uint32_t s) -> const Table & {
        uint64_t key = uint64_t(r) << 32 | s;
        return classes.try_emplace(key, actual, goals, focus, r, s)
            .first->second;
      };
      auto &basis = tab(0, 0);
      if (probe<true>(adj[ua][0], ua, fixed[ua], basis))
        ++first_ok;
      struct C {
        Record r;
        const Table *t;
      };
      std::vector<C> moves;
      visit<true>(gate, b, [&](Record y) {
        auto z = y.m;
        auto p = clash(insert[z.u][0], insert[z.v][0]) & low;
        int i = z.l.second < 0 ? z.u : z.l.second,
            j = z.r.second < 0 ? z.v : z.r.second;
        auto q = clash(insert[i][0], insert[j][0]) & low;
        moves.push_back({y, &tab(p & ~q, q & ~p)});
      });
      for (size_t k = 0; k < moves.size(); ++k) {
        auto &y = moves[k];
        int level = 2 * int(x.delta > 0) + int(y.r.delta > 0);
        ++cohorts[level][0];
        if (!y.t->active)
          continue;
        uint64_t matches = apply(y.r, save, *y.t, cold || y.t != &basis);
        if (matches) {
          ++cohorts[level][1];
          ++qualifying;
          for (auto z = matches; z; z &= z - 1)
            ++candidates[std::countr_zero(z)];
          std::cout << "hit " << ordinal - 1 << " " << k << " " << matches
                    << "\n";
        }
      }
      if (current % 100 == 0)
        std::cerr << current << " " << b.passed << " " << qualifying << " "
                  << first_ok << " " << compared << " " << reused << std::endl;
    }
    std::cout << "tested " << current << " " << first_ok << " " << b.full << " "
              << b.priced << " " << b.passed << " " << qualifying << " "
              << compared << " " << reused << " " << stopped << std::endl;
    for (int i = 0; i < 4; ++i)
      std::cout << "class " << i << " " << cohorts[i][0] << " " << cohorts[i][1]
                << "\n";
    for (size_t i = 0; i < candidates.size(); i++)
      std::cout << "goal " << i << " " << candidates[i] << "\n";
  }
};
#ifndef SCREEN_LIBRARY
int main(int argc, char **argv) {
  int n, m, w, h, cap, mode, reps, k;
  uint64_t seed;
  if (argc != 7 ||
      !(std::cin >> n >> m >> w >> h >> seed >> cap >> mode >> reps >> k))
    return 1;
  Query t(n, m, cap, mode, reps, k, seed);
  t.scan(std::stoi(argv[1]), std::stoi(argv[2]), std::stoi(argv[3]),
         std::stoi(argv[4]), std::stoi(argv[5]), std::stoi(argv[6]));
}
#endif
