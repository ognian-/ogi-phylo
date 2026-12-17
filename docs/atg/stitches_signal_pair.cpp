#define BEAM_LIBRARY
#include "stitches_signal.cpp"

// Exact lookahead. Distinct physical topologies may share the same cost label.
// Root the canonical postorder at the reference leaf before deduplicating.
struct Pair : Search {
  using Search::Search;
  uint64_t loops = 0, priced = 0, profiles = 0;
  int nfirst = 0;
  template <class F> void visit(int upper, F fn) {
    reset();
    std::vector<Option> left, right;
    for (int u = 0; u <= ua; u++)
      for (int v : adj[u])
        if (u < v) {
          auto &a = direction(u, v), &b = direction(v, u);
          loops += uint64_t(slots(a.size)) * slots(b.size) - 1;
          int cap = upper - a.cost - b.cost;
          if (cap < 0 || gap(a.observed, b.observed, cap) > cap)
            continue;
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
              ++priced;
              int p = gap(insert[x.index], insert[y.index], cap);
              if (p <= cap)
                fn(Move{u, v, x.e, y.e}, upper - cap + p);
            }
        }
    profiles += profiled;
  }
  void perform(Move x) {
    replace(x.u, x.v, x.l);
    replace(x.v, x.u, x.r);
  }
  void solve(int floor) {
    Graph base = adj;
    int start = price();
    std::map<int, std::vector<Move>> first;
    visit(ceiling, [&](Move z, int p) {
      first[p].push_back(z);
      ++nfirst;
    });
    std::cout << "stage " << start << " " << nfirst << " " << loops << " "
              << priced << " " << profiles << std::endl;
    int winner = start;
    Graph best = base;
    for (auto &[p, options] : first) {
      if (p < floor)
        continue;
      uint64_t runs = 0, success = 0;
      int next = 0;
      loops = 0;
      priced = 0;
      profiles = 0;
      seen.clear();
      for (auto z : options) {
        ++next;
        adj = base;
        perform(z);
        if (!seen.insert(ordered()).second)
          continue;
        ++runs;
        assert(price() == p);
        if (p < winner) {
          winner = p;
          best = adj;
        }
        visit(start - 1, [&](Move m, int total) {
          ++success;
          if (total < winner) {
            auto saved = adj;
            perform(m);
            assert(price() == total);
            best = adj;
            winner = total;
            std::cout << "record " << p << " " << next << " " << total
                      << std::endl;
            dump(0, winner);
            std::cout.flush();
            adj = saved;
          }
        });
        if (runs % 1000 == 0)
          std::cerr << p << " " << next << " " << runs << " " << success << " "
                    << winner << std::endl;
      }
      std::cout << "paid " << p << " " << options.size() << " " << runs << " "
                << loops << " " << priced << " " << profiles << " " << success
                << " " << winner << std::endl;
    }
    adj = best;
    assert(price() == winner);
    dump(0, winner);
  }
};
int main(int argc, char **argv) {
  int n, m, w, h, cap, mode, reps, k;
  uint64_t seed;
  if (!(std::cin >> n >> m >> w >> h >> seed >> cap >> mode >> reps >> k))
    return 1;
  Pair s(n, m, cap, mode, reps, k, seed);
  s.solve(argc == 2 ? std::stoi(argv[1]) : 0);
}
