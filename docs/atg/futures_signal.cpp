#define BEAM_LIBRARY
#include "stitches_signal.cpp"
#undef BEAM_LIBRARY
#include <fstream>
#include <functional>
#include <stdexcept>
#include <unordered_set>

using Key = std::vector<uint16_t>;
struct KeyHash {
  size_t operator()(const Key &key) const {
    uint64_t a = 180781043;
    for (auto x : key)
      a = a * 3202034522624059733ULL + x;
    return a;
  }
};
using Keys = std::unordered_set<Key, KeyHash>;
struct Record {
  Move m;
  int p, delta;
};
struct Charges {
  uint64_t full = 0, priced = 0, passed = 0, profiles = 0, opened = 0;
};
struct Frontier : Search {
  using Search::Search;
  // Fixed upper threshold. All prices are exact if attained; the masks are
  // lower screens only.
  template <bool shift, class F> void visit(int upper, Charges &charge, F fn) {
    reset();
    std::vector<Option> left, right;
    for (int u = 0; u <= ua; u++)
      for (int v : adj[u])
        if (u < v) {
          auto &a = direction(u, v), &b = direction(v, u);
          charge.full += uint64_t(slots(a.size)) * slots(b.size) - 1;
          int cap = upper - a.cost - b.cost;
          if (cap < 0 || gap(a.observed, b.observed, cap) > cap)
            continue;
          ++charge.opened;
          insert[u] = a.profile;
          insert[v] = b.profile;
          menu(u, v, cap, left);
          if (left.empty())
            continue;
          menu(v, u, cap, right);
          for (const auto &x : left)
            for (const auto &y : right) {
              if (!x.walk && !y.walk)
                continue;
              ++charge.priced;
              int p = gap(insert[x.index], insert[y.index], cap);
              if (p > cap)
                continue;
              int d = 0;
              if constexpr (shift) {
                for (int i = 0; i < words; ++i) {
                  auto old = clash(a.profile[i], b.profile[i]),
                       now = clash(insert[x.index][i], insert[y.index][i]);
                  d += std::popcount(now ^ old);
                }
              }
              ++charge.passed;
              fn(Record{Move{u, v, x.e, y.e}, upper - cap + p, d});
            }
        }
    charge.profiles += profiled;
  }
  void perform(Move x) {
    replace(x.u, x.v, x.l);
    replace(x.v, x.u, x.r);
  }
  Key canonical() {
    auto raw = ordered();
    Key key;
    key.reserve(raw.size());
    assert(n < 65535);
    for (int i : raw)
      key.push_back(uint16_t(i + 1));
    return key;
  }
  void run(int first, int gate, int style, int skip, int stride, int capacity,
           int cutoff = 0, int offset = 0) {
    if (stride <= 0 || skip < 0 || skip >= stride || capacity <= 0 ||
        cutoff < 0 || offset < 0 || first > ceiling || gate > ceiling)
      throw std::invalid_argument("Invalid range, capacity or price threshold");
    int start = price();
    Graph base = adj;
    std::vector<Record> top;
    Keys known, selected, terminal;
    known.insert(canonical());
    Charges a, b, c;
    visit<true>(ceiling, a, [&](Record q) { top.push_back(q); });
    int possible = 0;
    for (const auto &x : top) {
      if (x.p > gate)
        continue;
      adj = base;
      perform(x.m);
      known.insert(canonical());
    }
    Graph best = base;
    int winner = start;
    uint64_t dynamic = 0, eligible = 0, reused = 0, prior = 0, studied = 0,
             nclear = 0, covered = 0, neutral = 0, paid = 0, roots = 0;
    std::vector<Record> passes, hits;
    std::cout << "initial " << start << " " << a.full << " " << a.priced << " "
              << a.passed << " " << known.size() << std::endl;
    for (const auto &x : top) {
      if (x.p != first)
        continue;
      ++possible;
      adj = base;
      perform(x.m);
      if (!selected.insert(canonical()).second)
        continue;
      ++roots;
      if (roots <= uint64_t(offset))
        continue;
      if ((roots - 1) % stride != uint64_t(skip))
        continue;
      if (cutoff > 0 && paid >= uint64_t(cutoff))
        break;
      if (style == 1 && x.delta == 0)
        continue;
      ++paid;
      assert(price() == x.p);
      Graph parent = adj;
      passes.clear();
      visit<true>(gate, b, [&](Record y) { passes.push_back(y); });
      for (auto y : passes) {
        if (!y.delta)
          ++neutral;
        if ((style == 1 || style == 2) && !y.delta)
          continue;
        ++eligible;
        adj = parent;
        perform(y.m);
        auto key = canonical();
        if (known.contains(key)) {
          ++prior;
          continue;
        }
        if (!terminal.insert(std::move(key)).second) {
          ++reused;
          continue;
        }
        ++studied;
        if (terminal.size() >= size_t(capacity)) {
          terminal.clear();
          ++nclear;
        }
        assert(price() == y.p);
        hits.clear();
        visit<false>(start - 1, c, [&](Record z) { hits.push_back(z); });
        if (!hits.empty()) {
          ++covered;
          for (auto z : hits)
            if (z.p < winner) {
              auto here = adj;
              perform(z.m);
              assert(price() == z.p);
              winner = z.p;
              best = adj;
              std::cout << "record " << winner << " " << x.p << " " << y.p
                        << std::endl;
              dump(1, winner);
              std::cout.flush();
              adj = here;
            }
        }
      }
      if (x.delta)
        ++dynamic;
      if (paid % 1000 == 0)
        std::cerr << paid << " " << b.passed << " " << prior << " " << reused
                  << " " << studied << " " << c.passed << std::endl;
    }
    std::cout << "initials " << possible << " " << roots << " " << paid << " "
              << dynamic << " " << winner << std::endl;
    std::cout << "second " << b.full << " " << b.priced << " " << b.passed
              << " " << neutral << " " << eligible << " " << prior << " "
              << reused << " " << studied << " " << nclear << std::endl;
    std::cout << "third " << c.full << " " << c.priced << " " << c.passed << " "
              << covered << " " << c.profiles << std::endl;
    adj = best;
    assert(price() == winner);
    dump(0, winner);
  }
};
#ifndef FUTURES_LIBRARY
int main(int argc, char **argv) {
  int n, m, w, h, cap, mode, reps, k;
  uint64_t seed;
  if ((argc < 7 || argc > 9) ||
      !(std::cin >> n >> m >> w >> h >> seed >> cap >> mode >> reps >> k))
    return 1;
  Frontier t(n, m, cap, mode, reps, k, seed);
  t.run(std::stoi(argv[1]), std::stoi(argv[2]), std::stoi(argv[3]),
        std::stoi(argv[4]), std::stoi(argv[5]), std::stoi(argv[6]),
        argc >= 8 ? std::stoi(argv[7]) : 0, argc >= 9 ? std::stoi(argv[8]) : 0);
}
#endif
