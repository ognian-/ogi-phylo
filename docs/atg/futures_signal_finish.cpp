#define SCREEN_LIBRARY
#include "futures_signal_screen.cpp"
#undef SCREEN_LIBRARY
#include <sstream>

struct Demand {
  uint32_t plus, minus;
};
struct EdgeHit {
  int u, v;
  uint32_t landing;
};
struct ShortHash {
  size_t operator()(const Short &x) const {
    uint64_t h = 0;
    for (auto z : x.state)
      h = (h * 0x9e3779b97f4a7c15ULL) ^ z;
    return h;
  }
};
struct Proof : Query {
  using Query::Query;
  uint64_t screens = 0, raw = 0, projected = 0, priced = 0, answers = 0,
           offered = 0, through = 0;
  std::vector<std::array<Short, 3>> oriented;
  std::vector<Demand> demands;
  std::vector<EdgeHit> hits;
  std::vector<Short> one, two;
  uint32_t keymiss(const Short &a, const Short &b) const {
    return apart(a, b) & low;
  }
  int ix(int u, int v) const {
    const auto &q = adj[u];
    if (q[0] == v)
      return 0;
    return 1 + int(q[1] != v);
  }
  const Short &msg(int u, int v) const { return oriented[u][ix(u, v)]; }
  Short descend(int v, int par) {
    Short root = fixed[v];
    if (!leaf(v)) {
      auto [a, b] = branches(v, par);
      root = unite(descend(a, v), descend(b, v));
    }
    return oriented[v][ix(v, par)] = root;
  }
  void ascend(int v, int par, const Short &incoming) {
    oriented[par][ix(par, v)] = incoming;
    uint32_t clash = keymiss(msg(v, par), incoming);
    for (auto d : demands) {
      if ((clash & d.minus) == d.minus && !(clash & d.plus)) {
        hits.push_back({v, par, (clash & ~d.minus) | d.plus});
      }
    }
    if (!leaf(v)) {
      auto [a, b] = branches(v, par);
      ascend(a, v, unite(msg(b, v), incoming));
      ascend(b, v, unite(msg(a, v), incoming));
    }
  }
  void expand(int x, int par, const Short &exterior, std::vector<Short> &out) {
    if (leaf(x))
      return;
    auto [a, b] = branches(x, par);
    auto l = unite(exterior, msg(b, x)), r = unite(exterior, msg(a, x));
    out.push_back(unite(msg(a, x), l));
    out.push_back(unite(msg(b, x), r));
    expand(a, x, l, out);
    expand(b, x, r, out);
  }
  void options(int u, int v, std::vector<Short> &out) {
    out.clear();
    out.push_back(msg(u, v));
    if (leaf(u))
      return;
    auto [a, b] = branches(u, v);
    expand(a, u, msg(b, u), out);
    expand(b, u, msg(a, u), out);
  }
  bool feasible(int u, int v, uint32_t goal) {
    options(u, v, one);
    options(v, u, two);
    if (one.size() > two.size())
      one.swap(two);
    std::sort(one.begin(), one.end(),
              [](const auto &l, const auto &r) { return l.state < r.state; });
    one.erase(std::unique(one.begin(), one.end()), one.end());
    for (const auto &q : one)
      for (const auto &r : two) {
        ++projected;
        if (keymiss(q, r) == goal)
          return true;
      }
    return false;
  }
  void exact(int u, int v, int threshold) {
    ++offered;
    reset();
    auto &a = direction(u, v), &b = direction(v, u);
    int cap = threshold - a.cost - b.cost;
    if (cap < 0 || gap(a.observed, b.observed, cap) > cap)
      return;
    std::vector<Option> l, r;
    insert[u] = a.profile;
    insert[v] = b.profile;
    menu(u, v, cap, l);
    menu(v, u, cap, r);
    for (const auto &x : l)
      for (const auto &y : r) {
        if (!x.walk && !y.walk)
          continue;
        ++priced;
        int h = gap(insert[x.index], insert[y.index], cap);
        if (h > cap)
          continue;
        ++answers;
        auto save = adj;
        perform(Move{u, v, x.e, y.e});
        int p = price();
        assert(p == threshold - cap + h);
        std::cout << "record " << p << std::endl;
        dump(0, p);
        std::cout.flush();
        adj = save;
      }
  }
  struct Receipt {
    int i;
    uint64_t matches;
  };
  struct Follow {
    Move m;
    uint64_t matches;
    uint32_t remove, add;
  };
  void solve(int f, int cost, int gate, const char *log, int from, int end) {
    prepare(f);
    std::ifstream input(log);
    std::map<int, std::vector<Receipt>> cert;
    std::string line, tag;
    int total = 0, all = 0;
    while (std::getline(input, line)) {
      std::istringstream labels(line);
      labels >> tag;
      if (tag == "hit") {
        int pos, id;
        uint64_t mask;
        labels >> pos >> id >> mask;
        assert(labels);
        if (pos >= from && (end <= 0 || pos < end))
          cert[pos].push_back({id, mask});
        ++all;
      } else if (tag == "tested") {
        uint64_t n, k, a, b, c;
        labels >> n >> k >> a >> b >> c >> total;
      }
    }
    if (all != total || !total)
      std::abort();
    oriented.resize(ua + 1);
    one.reserve(ua);
    two.reserve(ua);
    int start = price();
    Graph original = adj;
    Charges a, b;
    std::vector<Record> top;
    visit<true>(cost, a, [&](Record r) {
      if (r.p == cost)
        top.push_back(r);
    });
    Keys visited;
    int ordinal = 0, parents = 0;
    for (auto &x : top) {
      adj = original;
      perform(x.m);
      if (!visited.insert(canonical()).second)
        continue;
      auto it = cert.find(ordinal++);
      if (it == cert.end())
        continue;
      ++parents;
      auto save = adj;
      assert(vectorize() == cost);
      const auto &read = it->second;
      std::vector<Follow> moves;
      int k = 0;
      visit<true>(gate, b, [&](Record y) {
        int seq = k++;
        if (moves.size() == read.size() || read[moves.size()].i != seq)
          return;
        auto z = y.m;
        auto p = clash(insert[z.u][0], insert[z.v][0]) & low;
        int i = z.l.second < 0 ? z.u : z.l.second,
            j = z.r.second < 0 ? z.v : z.r.second;
        auto q = clash(insert[i][0], insert[j][0]) & low;
        moves.push_back({z, read[moves.size()].matches, uint32_t(p & ~q),
                         uint32_t(q & ~p)});
      });
      assert(moves.size() == read.size());
      for (auto y : moves) {
        ++screens;
        auto z = y.m;
        perform(z);
        demands.clear();
        for (auto set = y.matches; set; set &= set - 1) {
          auto &q = goals[std::countr_zero(set)];
          Demand d{};
          for (int j = 0; j < f; j++) {
            int change = actual[j] - q[j] + int((y.add >> j) & 1) -
                         int((y.remove >> j) & 1);
            assert(std::abs(change) <= 1);
            if (change < 0)
              d.plus |= uint32_t(1) << j;
            if (change > 0)
              d.minus |= uint32_t(1) << j;
          }
          demands.push_back(d);
        }
        hits.clear();
        descend(adj[ua][0], ua);
        ascend(adj[ua][0], ua, fixed[ua]);
        assert(!hits.empty());
        raw += hits.size();
        bool open = false;
        for (auto h : hits)
          if (feasible(h.u, h.v, h.landing)) {
            open = true;
            exact(h.u, h.v, start - 1);
          }
        through += open;
        for (int x : {z.u, z.v})
          for (int v : save[x])
            adj[v] = save[v];
        for (int x : {z.l.first, z.l.second, z.r.first, z.r.second})
          if (x >= 0)
            adj[x] = save[x];
      }
      if (parents % 100 == 0)
        std::cerr << parents << " " << screens << " " << raw << " " << through
                  << " " << offered << " " << answers << std::endl;
    }
    std::cout << "audit " << parents << " " << screens << " " << raw << " "
              << projected << " " << through << " " << offered << " " << priced
              << " " << answers << std::endl;
  }
};
int main(int argc, char **argv) {
  int n, m, w, h, cap, mode, reps, k;
  uint64_t seed;
  if (argc != 7 ||
      !(std::cin >> n >> m >> w >> h >> seed >> cap >> mode >> reps >> k))
    return 1;
  Proof t(n, m, cap, mode, reps, k, seed);
  t.solve(std::stoi(argv[1]), std::stoi(argv[2]), std::stoi(argv[3]), argv[4],
          std::stoi(argv[5]), std::stoi(argv[6]));
}
